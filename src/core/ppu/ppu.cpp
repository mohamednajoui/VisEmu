#include "core/ppu/ppu.hpp"
#include <algorithm>
#include <array>

namespace tremu::core {

Ppu::Ppu(InterruptRequestFn interrupt_fn)
    : m_request_interrupt(std::move(interrupt_fn)) {
    set_palette_theme(PaletteTheme::OriginalGreen);
    reset();
}

void Ppu::set_palette_theme(PaletteTheme theme) noexcept {
    m_theme = theme;
    switch (theme) {
        case PaletteTheme::OriginalGreen:
            // RGBA8888 (Little Endian: R, G, B, A)
            m_current_colors[0] = 0xFF0FBC9B; // Verde claro clásico
            m_current_colors[1] = 0xFF0FAC8B;
            m_current_colors[2] = 0xFF306230;
            m_current_colors[3] = 0xFF0F380F; // Verde oscuro
            break;
        case PaletteTheme::PocketGrey:
            m_current_colors[0] = 0xFFFFFFFF;
            m_current_colors[1] = 0xFFAAAAAA;
            m_current_colors[2] = 0xFF555555;
            m_current_colors[3] = 0xFF000000;
            break;
        case PaletteTheme::HighContrast:
            m_current_colors[0] = 0xFFFFFFFF; // Blanco puro
            m_current_colors[1] = 0xFF00E5FF; // Amarillo accesible
            m_current_colors[2] = 0xFFE65100; // Azul profundo de alto contraste
            m_current_colors[3] = 0xFF000000; // Negro absoluto
            break;
        case PaletteTheme::InvertedNight:
            m_current_colors[0] = 0xFF000000;
            m_current_colors[1] = 0xFF333333;
            m_current_colors[2] = 0xFF888888;
            m_current_colors[3] = 0xFFFFFFFF;
            break;
    }
}

void Ppu::reset() noexcept {
    m_lcdc = 0x91;
    m_stat = 0x85;
    m_scy  = 0x00;
    m_scx  = 0x00;
    m_ly   = 0x00;
    m_lyc  = 0x00;
    m_bgp  = 0xFC;
    m_obp0 = 0xFF;
    m_obp1 = 0xFF;
    m_wy   = 0x00;
    m_wx   = 0x00;

    m_dot_clock = 0;
    m_window_line = 0;
    m_frame_ready = false;
    m_framebuffer.fill(m_current_colors[0]);
}

u32 Ppu::get_color_from_palette(u8 palette_reg, u8 color_id) const noexcept {
    u8 shade = (palette_reg >> (color_id * 2)) & 0x03;
    if (m_has_scanline_palette && m_ly < 144 && m_scanline_palettes_active[m_ly]) {
        return m_scanline_palettes[m_ly][shade];
    }
    return m_current_colors[shade];
}

void Ppu::render_background(std::span<const u8> vram, std::array<u8, 160>& bg_color_ids) noexcept {
    if (!test_bit(m_lcdc, 0)) {
        // si el bit 0 de LCDC és 0 el fons queda tot del color 0
        u32 clear_col = get_color_from_palette(m_bgp, 0);
        for (int x = 0; x < 160; ++x) {
            m_framebuffer[m_ly * 160 + x] = clear_col;
            bg_color_ids[x] = 0;
        }
        return;
    }

    u16 tile_map_base = test_bit(m_lcdc, 3) ? 0x9C00 : 0x9800;
    bool signed_tiles = !test_bit(m_lcdc, 4);

    u8 scx_eff = m_scx;
    if (m_has_scanline_scroll && m_ly < 144) {
        scx_eff = static_cast<u8>(scx_eff + m_scanline_scroll_x[m_ly]);
    }

    u8 y_pos = static_cast<u8>(m_ly + m_scy);
    u16 tile_row_in_map = (y_pos / 8) * 32;
    u8 row_in_tile = y_pos % 8;

    for (int x = 0; x < 160; ++x) {
        u8 x_pos = static_cast<u8>(x + scx_eff);
        u16 tile_col_in_map = x_pos / 8;
        u8 col_in_tile = x_pos % 8;

        u16 tile_index_addr = tile_map_base + tile_row_in_map + tile_col_in_map;
        u8 tile_id = vram[tile_index_addr - 0x8000];

        u16 tile_data_addr = 0;
        if (signed_tiles) {
            tile_data_addr = static_cast<u16>(0x9000 + static_cast<i8>(tile_id) * 16 + row_in_tile * 2);
        } else {
            tile_data_addr = static_cast<u16>(0x8000 + tile_id * 16 + row_in_tile * 2);
        }

        u8 low_byte  = vram[tile_data_addr - 0x8000];
        u8 high_byte = vram[tile_data_addr + 1 - 0x8000];

        u8 bit_pos = 7 - col_in_tile;
        u8 color_id = static_cast<u8>(((high_byte >> bit_pos) & 1) << 1 | ((low_byte >> bit_pos) & 1));

        bg_color_ids[x] = color_id;
        m_framebuffer[m_ly * 160 + x] = get_color_from_palette(m_bgp, color_id);
    }
}

void Ppu::render_window(std::span<const u8> vram, std::array<u8, 160>& bg_color_ids) noexcept {
    if (!test_bit(m_lcdc, 5) || !test_bit(m_lcdc, 0)) {
        return;
    }

    if (m_ly < m_wy || m_wx > 166) {
        return;
    }

    int window_x_start = static_cast<int>(m_wx) - 7;
    u16 tile_map_base = test_bit(m_lcdc, 6) ? 0x9C00 : 0x9800;
    bool signed_tiles = !test_bit(m_lcdc, 4);

    u16 tile_row_in_map = (m_window_line / 8) * 32;
    u8 row_in_tile = m_window_line % 8;
    bool drawn_on_this_scanline = false;

    for (int x = std::max(0, window_x_start); x < 160; ++x) {
        u8 x_in_window = static_cast<u8>(x - window_x_start);
        u16 tile_col_in_map = x_in_window / 8;
        u8 col_in_tile = x_in_window % 8;

        u16 tile_index_addr = tile_map_base + tile_row_in_map + tile_col_in_map;
        u8 tile_id = vram[tile_index_addr - 0x8000];

        u16 tile_data_addr = 0;
        if (signed_tiles) {
            tile_data_addr = static_cast<u16>(0x9000 + static_cast<i8>(tile_id) * 16 + row_in_tile * 2);
        } else {
            tile_data_addr = static_cast<u16>(0x8000 + tile_id * 16 + row_in_tile * 2);
        }

        u8 low_byte  = vram[tile_data_addr - 0x8000];
        u8 high_byte = vram[tile_data_addr + 1 - 0x8000];

        u8 bit_pos = 7 - col_in_tile;
        u8 color_id = static_cast<u8>(((high_byte >> bit_pos) & 1) << 1 | ((low_byte >> bit_pos) & 1));

        bg_color_ids[x] = color_id;
        m_framebuffer[m_ly * 160 + x] = get_color_from_palette(m_bgp, color_id);
        drawn_on_this_scanline = true;
    }

    if (drawn_on_this_scanline) {
        m_window_line++;
    }
}

struct SpriteEntry {
    u8 y;
    u8 x;
    u8 tile_id;
    u8 attr;
    u8 oam_index;
};

void Ppu::render_sprites(std::span<const u8> vram, std::span<const u8> oam, const std::array<u8, 160>& bg_color_ids) noexcept {
    if (!test_bit(m_lcdc, 1)) {
        return; // Sprites deshabilitados
    }

    u8 sprite_height = test_bit(m_lcdc, 2) ? 16 : 8;
    std::array<SpriteEntry, 10> line_sprites{};
    size_t sprite_count = 0;

    // màxim 10 sprites per línia com a la Game Boy real
    for (u8 i = 0; i < 40; ++i) {
        u8 sprite_y = oam[i * 4 + 0];
        u8 sprite_x = oam[i * 4 + 1];
        u8 tile_id  = oam[i * 4 + 2];
        u8 attr     = oam[i * 4 + 3];

        int current_y = static_cast<int>(m_ly) + 16;
        if (current_y >= sprite_y && current_y < (sprite_y + sprite_height)) {
            line_sprites[sprite_count++] = {sprite_y, sprite_x, tile_id, attr, i};
            if (sprite_count >= 10) {
                break;
            }
        }
    }

    // a la DMG guanya el sprite amb X més petita, i si empaten el primer a la taula OAM
    std::stable_sort(line_sprites.begin(), line_sprites.begin() + sprite_count, [](const SpriteEntry& a, const SpriteEntry& b) {
        return a.x < b.x;
    });

    // pintem del menys prioritari al més prioritari així el de davant tapa el de darrere
    for (size_t idx = sprite_count; idx > 0; --idx) {
        const auto& sprite = line_sprites[idx - 1];
        int sprite_screen_x = static_cast<int>(sprite.x) - 8;
        int sprite_screen_y = static_cast<int>(sprite.y) - 16;

        u8 row_in_sprite = static_cast<u8>(m_ly - sprite_screen_y);
        if (test_bit(sprite.attr, 6)) { // Flip Y
            row_in_sprite = (sprite_height - 1) - row_in_sprite;
        }

        u8 tile_id = sprite.tile_id;
        if (sprite_height == 16) {
            tile_id &= 0xFE; // en sprites 8x16 el bit 0 sempre s'ignora
        }

        u16 tile_addr = 0x8000 + (tile_id * 16) + (row_in_sprite * 2);
        u8 low_byte  = vram[tile_addr - 0x8000];
        u8 high_byte = vram[tile_addr + 1 - 0x8000];

        u8 palette = test_bit(sprite.attr, 4) ? m_obp1 : m_obp0;
        bool priority_bg = test_bit(sprite.attr, 7);
        bool flip_x = test_bit(sprite.attr, 5);

        for (int col = 0; col < 8; ++col) {
            int pixel_x = sprite_screen_x + col;
            if (pixel_x < 0 || pixel_x >= 160) {
                continue;
            }

            u8 bit_pos = static_cast<u8>(flip_x ? col : (7 - col));
            u8 color_id = static_cast<u8>(((high_byte >> bit_pos) & 1) << 1 | ((low_byte >> bit_pos) & 1));

            // als sprites el color 0 és transparent
            if (color_id == 0) {
                continue;
            }

            // si el bit 7 està actiu el sprite va darrere dels colors 1 a 3 del fons
            if (priority_bg && bg_color_ids[pixel_x] != 0) {
                continue;
            }

            m_framebuffer[m_ly * 160 + pixel_x] = get_color_from_palette(palette, color_id);
        }
    }
}

void Ppu::render_scanline(std::span<const u8> vram, std::span<const u8> oam) noexcept {
    std::array<u8, 160> bg_color_ids{};
    if (m_layer_bg_enabled) {
        render_background(vram, bg_color_ids);
    } else {
        u32 clear_col = get_color_from_palette(m_bgp, 0);
        for (int x = 0; x < 160; ++x) {
            m_framebuffer[m_ly * 160 + x] = clear_col;
            bg_color_ids[x] = 0;
        }
    }
    if (m_layer_win_enabled) {
        render_window(vram, bg_color_ids);
    }
    if (m_layer_obj_enabled) {
        render_sprites(vram, oam, bg_color_ids);
    }
}

void Ppu::tick(u32 t_cycles, std::span<const u8> vram, std::span<const u8> oam) noexcept {
    if (!test_bit(m_lcdc, 7)) {
        // amb el LCD apagat es reseteja LY i el mode torna a 0
        m_dot_clock = 0;
        m_ly = 0;
        m_stat = (m_stat & ~0x03); // Modo 0
        return;
    }

    m_dot_clock += t_cycles;

    // cada línia dura 456 cicles T
    while (m_dot_clock >= 456) {
        m_dot_clock -= 456;
        m_ly++;

        if (m_scanline_hook) {
            m_scanline_hook(m_ly < 154 ? m_ly : 0);
        }

        // salt de línia i final del frame a la 153
        if (m_ly == 144) {
            // entrem a VBlank i avisem que ja tenim frame nou
            m_stat = (m_stat & ~0x03) | 0x01; // Modo 1
            if (m_request_interrupt) {
                m_request_interrupt(0); // Interrupción VBlank (bit 0)
            }
            if (test_bit(m_stat, 4) && m_request_interrupt) {
                m_request_interrupt(1); // STAT VBlank
            }
            m_frame_ready = true;
        } 
        else if (m_ly > 153) {
            // Fin del frame, volver a la línea 0
            m_ly = 0;
            m_window_line = 0;
        }

        // Comprobación de coincidencia LY == LYC
        if (m_ly == m_lyc) {
            set_bit(m_stat, 2);
            if (test_bit(m_stat, 6) && m_request_interrupt) {
                m_request_interrupt(1); // STAT LYC
            }
        } else {
            reset_bit(m_stat, 2);
        }

        // Si estamos en scanline visible (0-143), renderizarla
        if (m_ly < 144) {
            render_scanline(vram, oam);
        }
    }

    // Actualizar modos dentro de la scanline visible (0 - 143)
    if (m_ly < 144) {
        if (m_dot_clock < 80) {
            // Modo 2: OAM Search
            if ((m_stat & 0x03) != 0x02) {
                m_stat = (m_stat & ~0x03) | 0x02;
                if (test_bit(m_stat, 5) && m_request_interrupt) {
                    m_request_interrupt(1); // STAT OAM
                }
            }
        } 
        else if (m_dot_clock < (80 + 172)) {
            // Modo 3: Pixel Transfer
            m_stat = (m_stat & ~0x03) | 0x03;
        } 
        else {
            // Modo 0: HBlank
            if ((m_stat & 0x03) != 0x00) {
                m_stat = (m_stat & ~0x03) | 0x00;
                if (test_bit(m_stat, 3) && m_request_interrupt) {
                    m_request_interrupt(1); // STAT HBlank
                }
            }
        }
    }
}

u8 Ppu::read_byte(u16 address) const noexcept {
    switch (address) {
        case 0xFF40: return m_lcdc;
        case 0xFF41: return 0x80 | (m_stat & 0x7F);
        case 0xFF42: return m_scy;
        case 0xFF43: return m_scx;
        case 0xFF44: return m_ly;
        case 0xFF45: return m_lyc;
        case 0xFF47: return m_bgp;
        case 0xFF48: return m_obp0;
        case 0xFF49: return m_obp1;
        case 0xFF4A: return m_wy;
        case 0xFF4B: return m_wx;
        default: return 0xFF;
    }
}

void Ppu::write_byte(u16 address, u8 value) noexcept {
    switch (address) {
        case 0xFF40: m_lcdc = value; break;
        case 0xFF41: m_stat = (m_stat & 0x07) | (value & 0x78); break;
        case 0xFF42: m_scy  = value; break;
        case 0xFF43: m_scx  = value; break;
        case 0xFF45: m_lyc  = value; break;
        case 0xFF47: m_bgp  = value; break;
        case 0xFF48: m_obp0 = value; break;
        case 0xFF49: m_obp1 = value; break;
        case 0xFF4A: m_wy   = value; break;
        case 0xFF4B: m_wx   = value; break;
        default: break;
    }
}

} // namespace tremu::core
