#pragma once

#include "core/types.hpp"
#include "tremu/core.hpp"
#include <array>
#include <span>
#include <functional>
#include <algorithm>
#include <string>

namespace tremu::core {

class Ppu {
public:
    using InterruptRequestFn = std::function<void(u8 bit)>;

    explicit Ppu(InterruptRequestFn interrupt_fn);

    void reset() noexcept;
    void tick(u32 t_cycles, std::span<const u8> vram, std::span<const u8> oam) noexcept;

    // registres I/O de la PPU (0xFF40 - 0xFF4B)
    [[nodiscard]] u8 read_byte(u16 address) const noexcept;
    void write_byte(u16 address, u8 value) noexcept;

    // Framebuffer RGBA (160x144)
    [[nodiscard]] std::span<const u32, 160 * 144> get_framebuffer() const noexcept {
        return m_framebuffer;
    }

    [[nodiscard]] bool has_new_frame() const noexcept { return m_frame_ready; }
    void clear_frame_ready() noexcept { m_frame_ready = false; }

    void set_palette_theme(PaletteTheme theme) noexcept;
    [[nodiscard]] PaletteTheme get_palette_theme() const noexcept { return m_theme; }
    void set_custom_palette(u32 c0, u32 c1, u32 c2, u32 c3) noexcept {
        m_current_colors = { c0, c1, c2, c3 };
    }
    [[nodiscard]] std::array<u32, 4> get_current_colors() const noexcept {
        return m_current_colors;
    }

    void set_layer_visible(const std::string& layer, bool visible) noexcept {
        std::string s = layer;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        if (s == "bg") m_layer_bg_enabled = visible;
        else if (s == "window" || s == "win") m_layer_win_enabled = visible;
        else if (s == "sprites" || s == "obj") m_layer_obj_enabled = visible;
    }
    [[nodiscard]] bool is_layer_visible(const std::string& layer) const noexcept {
        std::string s = layer;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        if (s == "bg") return m_layer_bg_enabled;
        if (s == "window" || s == "win") return m_layer_win_enabled;
        if (s == "sprites" || s == "obj") return m_layer_obj_enabled;
        return true;
    }

    void set_scanline_palette(int scanline, u32 c0, u32 c1, u32 c2, u32 c3) noexcept {
        if (scanline >= 0 && scanline < 144) {
            m_scanline_palettes[scanline] = { c0, c1, c2, c3 };
            m_scanline_palettes_active[scanline] = true;
            m_has_scanline_palette = true;
        }
    }
    void clear_scanline_palettes() noexcept {
        m_scanline_palettes_active.fill(false);
        m_has_scanline_palette = false;
    }

    void set_scanline_scroll_x(int scanline, int8_t offset) noexcept {
        if (scanline >= 0 && scanline < 144) {
            m_scanline_scroll_x[scanline] = offset;
            m_has_scanline_scroll = true;
        }
    }
    void clear_scanline_scroll() noexcept {
        m_scanline_scroll_x.fill(0);
        m_has_scanline_scroll = false;
    }

    using ScanlineHook = std::function<void(u8 line)>;
    void set_scanline_hook(ScanlineHook hook) noexcept {
        m_scanline_hook = std::move(hook);
    }

private:
    friend class System;
    void render_scanline(std::span<const u8> vram, std::span<const u8> oam) noexcept;
    void render_background(std::span<const u8> vram, std::array<u8, 160>& bg_color_ids) noexcept;
    void render_window(std::span<const u8> vram, std::array<u8, 160>& bg_color_ids) noexcept;
    void render_sprites(std::span<const u8> vram, std::span<const u8> oam, const std::array<u8, 160>& bg_color_ids) noexcept;

    [[nodiscard]] u32 get_color_from_palette(u8 palette_reg, u8 color_id) const noexcept;
    void update_stat_interrupt() noexcept;

    InterruptRequestFn m_request_interrupt;
    ScanlineHook       m_scanline_hook;

    // registres de la pantalla LCD
    u8 m_lcdc = 0x91; // $FF40
    u8 m_stat = 0x85; // $FF41
    u8 m_scy  = 0x00; // $FF42
    u8 m_scx  = 0x00; // $FF43
    u8 m_ly   = 0x00; // $FF44
    u8 m_lyc  = 0x00; // $FF45
    u8 m_bgp  = 0xFC; // $FF47
    u8 m_obp0 = 0xFF; // $FF48
    u8 m_obp1 = 0xFF; // $FF49
    u8 m_wy   = 0x00; // $FF4A
    u8 m_wx   = 0x00; // $FF4B

    u32 m_dot_clock = 0;
    u8  m_window_line = 0;
    bool m_frame_ready = false;

    PaletteTheme m_theme = PaletteTheme::OriginalGreen;
    std::array<u32, 4> m_current_colors{};

    bool m_layer_bg_enabled = true;
    bool m_layer_win_enabled = true;
    bool m_layer_obj_enabled = true;

    bool m_has_scanline_palette = false;
    std::array<std::array<u32, 4>, 144> m_scanline_palettes{};
    std::array<bool, 144> m_scanline_palettes_active{};

    bool m_has_scanline_scroll = false;
    std::array<int8_t, 144> m_scanline_scroll_x{};

    // 160x144 píxels en format 0xAABBGGRR / RGBA8888
    std::array<u32, 160 * 144> m_framebuffer{};
};

} // namespace tremu::core
