#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_ppu(nb::module_ m) {
m.def("get_oam", []() -> nb::bytes {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        auto oam = core->get_oam();
        return nb::bytes(reinterpret_cast<const char*>(oam.data()), oam.size());
    }, "Obtiene los 160 bytes de OAM (atributos de sprites)");

    m.def("get_sprites", []() -> nb::list {
        nb::list sprite_list;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return sprite_list;
        auto oam = core->get_oam();
        if (oam.size() < 160) return sprite_list;

        for (int i = 0; i < 40; ++i) {
            nb::dict s;
            int y = static_cast<int>(oam[i * 4 + 0]) - 16;
            int x = static_cast<int>(oam[i * 4 + 1]) - 8;
            uint8_t tile = oam[i * 4 + 2];
            uint8_t flags = oam[i * 4 + 3];

            s["id"] = i;
            s["index"] = i;
            s["x"] = x;
            s["y"] = y;
            s["tile"] = tile;
            s["flags"] = flags;
            s["priority"] = (flags & 0x80) != 0;
            s["y_flip"] = (flags & 0x40) != 0;
            s["x_flip"] = (flags & 0x20) != 0;
            s["palette"] = (flags & 0x10) ? 1 : 0;
            sprite_list.append(s);
        }
        return sprite_list;
    }, "Devuelve una lista con los 40 sprites de OAM con sus coordenadas, patron y atributos");

    m.def("get_tile", [](int tile_id) {
        if (tile_id < 0 || tile_id >= 384) {
            throw std::out_of_range("Indice de mosaico VRAM fuera de rango [0..383]: " + std::to_string(tile_id));
        }
        auto pixels = visemu::plugins::PluginManager::instance().get_tile_pixels(tile_id);
        constexpr size_t total = 8 * 8;
        auto* tile_buf = new uint8_t[total];
        if (pixels.size() >= total) {
            std::memcpy(tile_buf, pixels.data(), total);
        } else {
            std::memset(tile_buf, 0, total);
        }

        size_t shape[2] = { 8, 8 };
        int64_t strides[2] = { 8, 1 };
        nb::capsule owner(tile_buf, [](void* p) noexcept {
            delete[] static_cast<uint8_t*>(p);
        });

        return nb::ndarray<nb::numpy, uint8_t>(
            tile_buf,
            2,
            shape,
            owner,
            strides
        );
    }, nb::arg("tile_id"), "Devuelve una matriz NumPy 8x8 con los indices de color (0..3) del mosaico indicado (0..383)");

    m.def("get_tile_data", [](int tile_id) -> nb::bytes {
        if (tile_id < 0 || tile_id >= 384) {
            throw std::out_of_range("Indice de mosaico VRAM fuera de rango [0..383]: " + std::to_string(tile_id));
        }
        auto data = visemu::plugins::PluginManager::instance().get_tile_data(tile_id);
        return nb::bytes(reinterpret_cast<const char*>(data.data()), data.size());
    }, nb::arg("tile_id"), "Devuelve los 16 bytes de datos crudos (2bpp) del mosaico en VRAM (0..383)");

    m.def("get_background_map", [](int map_index) {
        if (map_index != 0 && map_index != 1) {
            throw std::out_of_range("Indice de mapa BG fuera de rango (0 para $9800, 1 para $9C00)");
        }
        auto map = visemu::plugins::PluginManager::instance().get_bg_map(map_index);
        constexpr size_t total = 32 * 32;
        auto* map_buf = new uint8_t[total];
        if (map.size() >= total) {
            std::memcpy(map_buf, map.data(), total);
        } else {
            std::memset(map_buf, 0, total);
        }

        size_t shape[2] = { 32, 32 };
        int64_t strides[2] = { 32, 1 };
        nb::capsule owner(map_buf, [](void* p) noexcept {
            delete[] static_cast<uint8_t*>(p);
        });

        return nb::ndarray<nb::numpy, uint8_t>(
            map_buf,
            2,
            shape,
            owner,
            strides
        );
    }, nb::arg("map_index") = 0, "Devuelve una matriz NumPy 32x32 con los indices de mosaico del fondo");

    m.def("get_ppu_registers", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        uint8_t lcdc = core->read_byte(0xFF40);
        uint8_t stat = core->read_byte(0xFF41);
        uint8_t scy  = core->read_byte(0xFF42);
        uint8_t scx  = core->read_byte(0xFF43);
        uint8_t ly   = core->read_byte(0xFF44);
        uint8_t lyc  = core->read_byte(0xFF45);
        uint8_t bgp  = core->read_byte(0xFF47);
        uint8_t obp0 = core->read_byte(0xFF48);
        uint8_t obp1 = core->read_byte(0xFF49);
        uint8_t wy   = core->read_byte(0xFF4A);
        uint8_t wx   = core->read_byte(0xFF4B);

        d["LCDC"] = lcdc;
        d["STAT"] = stat;
        d["SCY"] = scy;
        d["SCX"] = scx;
        d["LY"] = ly;
        d["LYC"] = lyc;
        d["BGP"] = bgp;
        d["OBP0"] = obp0;
        d["OBP1"] = obp1;
        d["WY"] = wy;
        d["WX"] = wx;
        d["lcd_enabled"] = (lcdc & 0x80) != 0;
        d["window_tile_map"] = (lcdc & 0x40) ? 0x9C00 : 0x9800;
        d["window_enabled"] = (lcdc & 0x20) != 0;
        d["tile_data_area"] = (lcdc & 0x10) ? 0x8000 : 0x8800;
        d["bg_tile_map"] = (lcdc & 0x08) ? 0x9C00 : 0x9800;
        d["sprite_size_16"] = (lcdc & 0x04) != 0;
        d["sprites_enabled"] = (lcdc & 0x02) != 0;
        d["bg_enabled"] = (lcdc & 0x01) != 0;
        d["ppu_mode"] = stat & 0x03;
        return d;
    }, "Devuelve un diccionario completo con todos los registros de hardware PPU ($FF40-$FF4B)");

    m.def("get_scroll", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        d["scx"] = core->read_byte(0xFF43);
        d["scy"] = core->read_byte(0xFF42);
        d["wx"] = core->read_byte(0xFF4B);
        d["wy"] = core->read_byte(0xFF4A);
        return d;
    }, "Devuelve las posiciones de scroll y ventana: scx, scy, wx, wy");

    m.def("set_scroll", [](std::optional<uint8_t> scx, std::optional<uint8_t> scy, std::optional<uint8_t> wx, std::optional<uint8_t> wy) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            if (scx.has_value()) core->write_byte(0xFF43, scx.value());
            if (scy.has_value()) core->write_byte(0xFF42, scy.value());
            if (wx.has_value())  core->write_byte(0xFF4B, wx.value());
            if (wy.has_value())  core->write_byte(0xFF4A, wy.value());
        }
    }, nb::arg("scx") = nb::none(), nb::arg("scy") = nb::none(), nb::arg("wx") = nb::none(), nb::arg("wy") = nb::none(),
       "Modifica las coordenadas de desplazamiento (scroll) o ventana");

    m.def("get_window_map", []() {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        int map_idx = 0;
        if (core) {
            uint8_t lcdc = core->read_byte(0xFF40);
            map_idx = (lcdc & 0x40) ? 1 : 0;
        }
        auto map = visemu::plugins::PluginManager::instance().get_bg_map(map_idx);
        constexpr size_t total = 32 * 32;
        auto* win_buf = new uint8_t[total];
        if (map.size() >= total) {
            std::memcpy(win_buf, map.data(), total);
        } else {
            std::memset(win_buf, 0, total);
        }

        size_t shape[2] = { 32, 32 };
        int64_t strides[2] = { 32, 1 };
        nb::capsule owner(win_buf, [](void* p) noexcept {
            delete[] static_cast<uint8_t*>(p);
        });

        return nb::ndarray<nb::numpy, uint8_t>(
            win_buf,
            2,
            shape,
            owner,
            strides
        );
    }, "Devuelve una matriz NumPy 32x32 con los mosaicos de la ventana (Window)");

    m.def("set_sprite", [](size_t index, uint8_t x, uint8_t y, uint8_t tile, uint8_t flags) {
        if (index >= 40) {
            throw std::out_of_range("Indice de sprite fuera de rango [0..39]: " + std::to_string(index));
        }
        visemu::plugins::PluginManager::instance().set_oam_sprite(index, y, x, tile, flags);
    }, nb::arg("index"), nb::arg("x"), nb::arg("y"), nb::arg("tile"), nb::arg("flags") = 0,
       "Modifica directamente las propiedades de un sprite en la memoria OAM");

    m.def("set_tile", [](int map_index, int x, int y, uint8_t tile_id) {
        if (map_index != 0 && map_index != 1) {
            throw std::out_of_range("Indice de mapa fuera de rango (0 para $9800, 1 para $9C00)");
        }
        if (x < 0 || x >= 32 || y < 0 || y >= 32) {
            throw std::out_of_range("Coordenadas de baldosa fuera de rango [0..31]: x=" + std::to_string(x) + ", y=" + std::to_string(y));
        }
        visemu::plugins::PluginManager::instance().set_bg_tile(map_index, x, y, tile_id);
    }, nb::arg("map_index"), nb::arg("x"), nb::arg("y"), nb::arg("tile_id"),
       "Modifica una baldosa en el mapa de fondo o ventana (0: $9800, 1: $9C00)");

    m.def("set_tile_data", [](int tile_id, nb::bytes tile_bytes) {
        if (tile_id < 0 || tile_id >= 384) {
            throw std::out_of_range("Indice de mosaico VRAM fuera de rango [0..383]: " + std::to_string(tile_id));
        }
        if (tile_bytes.size() != 16) {
            throw std::invalid_argument("El diseno de un mosaico VRAM 2bpp debe tener exactamente 16 bytes (recibidos " + std::to_string(tile_bytes.size()) + ")");
        }
        std::vector<uint8_t> v(16);
        std::memcpy(v.data(), tile_bytes.c_str(), 16);
        visemu::plugins::PluginManager::instance().set_vram_tile(tile_id, v);
    }, nb::arg("tile_id"), nb::arg("tile_bytes"),
       "Escribe directamente los 16 bytes de un mosaico (tile 8x8 2bpp) en VRAM ($8000-$97FF, indice 0..383)");

    m.def("get_scanline", []() -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->read_byte(0xFF44) : 0;
    }, "Devuelve la linea de escaneo actual de la PPU (LY, $FF44)");

    m.def("set_ppu_register", [](uint16_t addr, uint8_t val) {
        if (addr < 0xFF40 || addr > 0xFF4B) {
            char hex[16];
            snprintf(hex, sizeof(hex), "$%04X", addr);
            throw std::out_of_range("Direccion de registro PPU fuera de rango ($FF40-$FF4B): " + std::string(hex));
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            core->write_byte(addr, val);
        }
    }, nb::arg("address"), nb::arg("value"), "Modifica directamente un registro de hardware del PPU");

    m.def("set_layer_visible", [](const std::string& layer, bool visible) {
        std::string s = layer;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        if (s != "bg" && s != "window" && s != "sprites") {
            throw std::invalid_argument("Capa grafica desconocida: '" + layer + "' (se esperaba 'bg', 'window' o 'sprites')");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_layer_visible(s, visible);
    }, nb::arg("layer"), nb::arg("visible"), "Muestra u oculta capas graficas ('bg', 'window', 'sprites')");

    m.def("is_layer_visible", [](const std::string& layer) -> bool {
        std::string s = layer;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        if (s != "bg" && s != "window" && s != "sprites") {
            throw std::invalid_argument("Capa grafica desconocida: '" + layer + "' (se esperaba 'bg', 'window' o 'sprites')");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) return core->is_layer_visible(s);
        return true;
    }, nb::arg("layer"), "Indica si una capa ('bg', 'window', 'sprites') esta visible");

    m.def("get_layer_visibility", []() -> nb::dict {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        nb::dict d;
        if (core) {
            d["bg"] = core->is_layer_visible("bg");
            d["window"] = core->is_layer_visible("window");
            d["sprites"] = core->is_layer_visible("sprites");
        }
        return d;
    }, "Obtiene la visibilidad de todas las capas PPU (bg, window, sprites)");

    m.def("get_all_tiles", []() {
        auto all_tiles_pixels = visemu::plugins::PluginManager::instance().get_all_tiles_pixels();
        constexpr size_t total = 384 * 8 * 8;
        auto* buf = new uint8_t[total];
        if (all_tiles_pixels.size() >= total) {
            std::memcpy(buf, all_tiles_pixels.data(), total);
        } else {
            std::memset(buf, 0, total);
        }

        size_t shape[3] = { 384, 8, 8 };
        int64_t strides[3] = { 64, 8, 1 };
        nb::capsule owner(buf, [](void* p) noexcept {
            delete[] static_cast<uint8_t*>(p);
        });

        return nb::ndarray<nb::numpy, uint8_t>(
            buf,
            3,
            shape,
            owner,
            strides
        );
    }, "Devuelve una matriz NumPy 3D (384, 8, 8) con todos los mosaicos en VRAM");

    m.def("get_sprite", [](int index) -> nb::dict {
        if (index < 0 || index >= 40) {
            throw std::out_of_range("Indice de sprite fuera de rango [0..39]: " + std::to_string(index));
        }
        nb::dict s;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return s;
        auto oam = core->get_oam();
        if (oam.size() < 160) return s;

        uint8_t raw_y = oam[static_cast<size_t>(index) * 4 + 0];
        uint8_t raw_x = oam[static_cast<size_t>(index) * 4 + 1];
        uint8_t tile  = oam[static_cast<size_t>(index) * 4 + 2];
        uint8_t flags = oam[static_cast<size_t>(index) * 4 + 3];
        int y = static_cast<int>(raw_y) - 16;
        int x = static_cast<int>(raw_x) - 8;

        s["id"] = index;
        s["index"] = index;
        s["x"] = x;
        s["y"] = y;
        s["raw_x"] = raw_x;
        s["raw_y"] = raw_y;
        s["tile"] = tile;
        s["flags"] = flags;
        s["priority"] = (flags & 0x80) != 0;
        s["y_flip"] = (flags & 0x40) != 0;
        s["x_flip"] = (flags & 0x20) != 0;
        s["palette"] = (flags & 0x10) ? 1 : 0;
        s["visible"] = (x > -8 && x < 160 && y > -16 && y < 144);
        return s;
    }, nb::arg("index"), "Obtiene los atributos completos de un unico sprite en OAM (0..39)");

    m.def("get_tile_at", [](int map_index, int x, int y) -> uint8_t {
        if (map_index != 0 && map_index != 1) {
            throw std::out_of_range("Indice de mapa fuera de rango (0 para $9800, 1 para $9C00)");
        }
        if (x < 0 || x >= 32 || y < 0 || y >= 32) {
            throw std::out_of_range("Coordenadas de baldosa fuera de rango [0..31]: x=" + std::to_string(x) + ", y=" + std::to_string(y));
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        uint16_t base = (map_index == 1) ? 0x9C00 : 0x9800;
        return core->read_byte(static_cast<uint16_t>(base + y * 32 + x));
    }, nb::arg("map_index"), nb::arg("x"), nb::arg("y"),
       "Lee el indice de baldosa en las coordenadas (x, y) [0..31] del mapa de fondo o ventana (0: $9800, 1: $9C00)");

    m.def("get_lyc", []() -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->read_byte(0xFF45) : 0;
    }, "Devuelve el valor actual del registro de comparacion de scanline LYC ($FF45)");

    m.def("set_lyc", [](uint8_t lyc) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->write_byte(0xFF45, lyc);
    }, nb::arg("lyc"), "Configura el registro de comparacion de scanline LYC ($FF45)");

    m.def("get_palette_registers", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        uint8_t bgp  = core->read_byte(0xFF47);
        uint8_t obp0 = core->read_byte(0xFF48);
        uint8_t obp1 = core->read_byte(0xFF49);
        auto decode_shades = [](uint8_t reg) -> nb::list {
            nb::list l;
            for (int i = 0; i < 4; ++i) {
                l.append(static_cast<int>((reg >> (i * 2)) & 0x03));
            }
            return l;
        };
        d["bgp"] = bgp;
        d["obp0"] = obp0;
        d["obp1"] = obp1;
        d["bgp_shades"] = decode_shades(bgp);
        d["obp0_shades"] = decode_shades(obp0);
        d["obp1_shades"] = decode_shades(obp1);
        return d;
    }, "Devuelve los registros de paleta DMG (BGP, OBP0, OBP1) y sus indices de sombreado decodificados [0..3]");

    m.def("set_palette_registers", [](std::optional<uint8_t> bgp, std::optional<uint8_t> obp0, std::optional<uint8_t> obp1) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            if (bgp.has_value())  core->write_byte(0xFF47, bgp.value());
            if (obp0.has_value()) core->write_byte(0xFF48, obp0.value());
            if (obp1.has_value()) core->write_byte(0xFF49, obp1.value());
        }
    }, nb::arg("bgp") = nb::none(), nb::arg("obp0") = nb::none(), nb::arg("obp1") = nb::none(),
       "Configura los registros de paleta de hardware DMG BGP ($FF47), OBP0 ($FF48) y OBP1 ($FF49)");
}

} // namespace visemu::plugins
