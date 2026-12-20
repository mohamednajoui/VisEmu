#include <array>
#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_video(nb::module_ m) {
    m.def("get_framebuffer", []() {
        auto buffer = std::make_unique_for_overwrite<uint8_t[]>(160 * 144 * 4);
        visemu::plugins::PluginManager::instance().get_framebuffer_snapshot(buffer.get());

        size_t shape[3] = { 144, 160, 4 };
        int64_t strides[3] = { 160 * 4, 4, 1 };

        nb::capsule owner(buffer.get(), [](void* p) noexcept {
            delete[] static_cast<uint8_t*>(p);
        });

        return nb::ndarray<nb::numpy, uint8_t>(
            buffer.release(),
            3,
            shape,
            owner,
            strides
        );
    }, "Obtiene una captura (snapshot seguro e independiente) del framebuffer de 160x144 RGBA como un array de NumPy con propiedad de memoria");

    m.def("set_palette", [](const std::string& theme_name) -> bool {
        std::string s = theme_name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });

        auto& mgr = tremu::settings::SettingsManager::instance();
        if (s == "green" || s == "verde" || s == "dmg" || s == "classic") {
            mgr.graphics.palette_theme = 0;
        } else if (s == "pocket" || s == "grey" || s == "gray" || s == "gris") {
            mgr.graphics.palette_theme = 1;
        } else if (s == "contrast" || s == "alto contraste") {
            mgr.graphics.palette_theme = 2;
        } else if (s == "night" || s == "noche" || s == "invertido") {
            mgr.graphics.palette_theme = 3;
        } else {
            uint32_t c0 = 0, c1 = 0, c2 = 0, c3 = 0;
            if (s == "light" || s == "teal") {
                c0 = 0xFF00FFDE; c1 = 0xFF00A896; c2 = 0xFF028090; c3 = 0xFF05668D;
            } else if (s == "cyberpunk" || s == "neon") {
                c0 = 0xFF00F0FF; c1 = 0xFFFF0055; c2 = 0xFF7209B7; c3 = 0xFF1A002C;
            } else if (s == "sunset" || s == "atardecer") {
                c0 = 0xFFFEE440; c1 = 0xFFF72585; c2 = 0xFF7209B7; c3 = 0xFF3A0CA3;
            } else if (s == "matrix") {
                c0 = 0xFF00FF66; c1 = 0xFF00CC44; c2 = 0xFF006622; c3 = 0xFF001A08;
            } else if (s == "gbc" || s == "retro_color" || s == "gameboy_color") {
                c0 = 0xFFFFFFB5; c1 = 0xFF7BCEB5; c2 = 0xFF429484; c3 = 0xFF214242;
            } else if (s == "synthwave") {
                c0 = 0xFFFF71CE; c1 = 0xFF01CDFE; c2 = 0xFF05FFA1; c3 = 0xFF2B1055;
            } else {
                throw std::invalid_argument("Tema o preset de paleta desconocido: '" + theme_name + "'");
            }
            visemu::plugins::PluginManager::instance().enqueue_custom_palette(c0, c1, c2, c3);
            return true;
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            core->set_palette_theme(static_cast<tremu::core::PaletteTheme>(mgr.graphics.palette_theme));
        }
        return true;
    }, nb::arg("theme_name"), "Establece la paleta o preset visual ('green', 'pocket', 'contrast', 'night', 'light', 'cyberpunk', 'sunset', 'matrix', 'gbc', 'synthwave')");

    m.def("set_custom_palette", [](uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) {
        visemu::plugins::PluginManager::instance().enqueue_custom_palette(c0, c1, c2, c3);
    }, nb::arg("c0"), nb::arg("c1"), nb::arg("c2"), nb::arg("c3"),
       "Establece una paleta con 4 colores RGBA totalmente personalizados");

    m.def("set_lcd_ghosting", [](bool enabled, float factor) {
        auto& g = tremu::settings::SettingsManager::instance().graphics;
        g.lcd_ghosting_enabled = enabled;
        g.lcd_ghosting_factor = std::clamp(factor, 0.0f, 0.9f);
    }, nb::arg("enabled"), nb::arg("factor") = 0.35f, "Configura la persistencia física (ghosting) del LCD DMG");

    m.def("set_lcd_grid", [](bool enabled, float intensity) {
        auto& g = tremu::settings::SettingsManager::instance().graphics;
        g.lcd_grid_enabled = enabled;
        g.lcd_grid_intensity = std::clamp(intensity, 0.0f, 0.5f);
    }, nb::arg("enabled"), nb::arg("intensity") = 0.15f, "Configura la rejilla de subpíxeles / scanlines DMG");

    m.def("save_screenshot", [](const std::string& filepath) -> bool {
        return visemu::plugins::PluginManager::instance().save_screenshot_bmp(filepath);
    }, nb::arg("filepath") = "screenshot.bmp", "Guarda una captura de pantalla del framebuffer en formato BMP");

    m.def("get_palettes", []() -> nb::dict {
        nb::dict d;
        d["dmg"] = nb::make_tuple(0xFFE0F8D0, 0xFF88C070, 0xFF346856, 0xFF081820);
        d["pocket"] = nb::make_tuple(0xFFFFFFFF, 0xFFAAAAAA, 0xFF555555, 0xFF000000);
        d["light"] = nb::make_tuple(0xFF00FFDE, 0xFF00A896, 0xFF028090, 0xFF05668D);
        d["cyberpunk"] = nb::make_tuple(0xFF00F0FF, 0xFFFF0055, 0xFF7209B7, 0xFF1A002C);
        d["sunset"] = nb::make_tuple(0xFFFEE440, 0xFFF72585, 0xFF7209B7, 0xFF3A0CA3);
        d["matrix"] = nb::make_tuple(0xFF00FF66, 0xFF00CC44, 0xFF006622, 0xFF001A08);
        d["retro_color"] = nb::make_tuple(0xFFFFFFB5, 0xFF7BCEB5, 0xFF429484, 0xFF214242);
        d["synthwave"] = nb::make_tuple(0xFFFF71CE, 0xFF01CDFE, 0xFF05FFA1, 0xFF2B1055);
        return d;
    }, "Devuelve un diccionario con todas las paletas prediseñadas disponibles");

    m.def("set_scaling_mode", [](const std::string& mode) -> bool {
        std::string s = mode;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        auto& gfx = tremu::settings::SettingsManager::instance().graphics;
        if (s == "aspect" || s == "10:9") gfx.scaling_mode = tremu::settings::ScalingMode::Aspect10_9;
        else if (s == "1x" || s == "integer1x") gfx.scaling_mode = tremu::settings::ScalingMode::Integer1x;
        else if (s == "2x" || s == "integer2x") gfx.scaling_mode = tremu::settings::ScalingMode::Integer2x;
        else if (s == "3x" || s == "integer3x") gfx.scaling_mode = tremu::settings::ScalingMode::Integer3x;
        else if (s == "4x" || s == "integer4x") gfx.scaling_mode = tremu::settings::ScalingMode::Integer4x;
        else if (s == "stretch") gfx.scaling_mode = tremu::settings::ScalingMode::Stretch;
        else throw std::invalid_argument("Modo de escalado desconocido: '" + mode + "' (se esperaba 'aspect', '1x', '2x', '3x', '4x' o 'stretch')");
        return true;
    }, nb::arg("mode"), "Configura el modo de escalado ('aspect', '1x', '2x', '3x', '4x', 'stretch')");

    m.def("get_scaling_mode", []() -> std::string {
        switch (tremu::settings::SettingsManager::instance().graphics.scaling_mode) {
            case tremu::settings::ScalingMode::Aspect10_9: return "aspect";
            case tremu::settings::ScalingMode::Integer1x:  return "1x";
            case tremu::settings::ScalingMode::Integer2x:  return "2x";
            case tremu::settings::ScalingMode::Integer3x:  return "3x";
            case tremu::settings::ScalingMode::Integer4x:  return "4x";
            case tremu::settings::ScalingMode::Stretch:    return "stretch";
            default: return "aspect";
        }
    }, "Devuelve el modo de escalado de video actual");

    m.def("set_screen_shake", [](float intensity, float duration) {
        visemu::plugins::PluginManager::instance().screen_shake(intensity, static_cast<int>(duration * 60.0f));
    }, nb::arg("intensity") = 5.0f, nb::arg("duration") = 0.3f, "Aplica un efecto de temblor de pantalla (Screen Shake)");

    m.def("set_crt_scanlines", [](bool enabled, float intensity) {
        auto& g = tremu::settings::SettingsManager::instance().graphics;
        g.crt_scanlines = enabled;
        g.crt_scanlines_intensity = std::clamp(intensity, 0.0f, 1.0f);
    }, nb::arg("enabled"), nb::arg("intensity") = 0.25f, "Activa o desactiva lineas de escaneo CRT simuladas");

    m.def("set_camera_offset", [](float dx, float dy) {
        auto& g = tremu::settings::SettingsManager::instance().graphics;
        g.camera_offset_x = dx;
        g.camera_offset_y = dy;
    }, nb::arg("dx"), nb::arg("dy"), "Desplaza la posicion del viewport de la pantalla de juego");

    m.def("set_camera_zoom", [](float zoom) {
        auto& g = tremu::settings::SettingsManager::instance().graphics;
        g.camera_zoom = std::clamp(zoom, 0.25f, 5.0f);
    }, nb::arg("zoom") = 1.0f, "Ajusta el zoom de la pantalla de juego");

    m.def("override_framebuffer", [](nb::ndarray<nb::numpy, const uint8_t, nb::c_contig> array) -> bool {
        if (array.ndim() != 3 || array.shape(0) != 144 || array.shape(1) != 160 || array.shape(2) != 4) {
            throw std::invalid_argument("override_framebuffer requiere un array NumPy con forma (144, 160, 4) y tipo uint8");
        }
        const uint8_t* ptr = static_cast<const uint8_t*>(array.data());
        visemu::plugins::PluginManager::instance().set_framebuffer_override(ptr, 160 * 144 * 4);
        return true;
    }, nb::arg("array"), "Sobrescribe la pantalla directamente con un array NumPy (144, 160, 4) uint8");

    m.def("clear_framebuffer_override", []() {
        visemu::plugins::PluginManager::instance().clear_framebuffer_override();
    }, "Restaura la salida de video nativa del nucleo emulador");

    m.def("has_framebuffer_override", []() -> bool {
        return visemu::plugins::PluginManager::instance().has_framebuffer_override();
    }, "Indica si la pantalla esta actualmente modificada por un script Python");

    m.def("get_pixel", [](int x, int y) -> nb::tuple {
        if (x < 0 || x >= 160 || y < 0 || y >= 144) {
            throw std::out_of_range("Coordenadas fuera de rango LCD 160x144: x=" + std::to_string(x) + ", y=" + std::to_string(y));
        }
        uint8_t px[4] = { 0, 0, 0, 0 };
        visemu::plugins::PluginManager::instance().get_pixel_rgba(x, y, px);
        return nb::make_tuple(px[0], px[1], px[2], px[3]);
    }, nb::arg("x"), nb::arg("y"), "Obtiene el color (R, G, B, A) de un pixel especifico");

    m.def("set_pixel", [](int x, int y, int r, int g, int b, int a) {
        if (x < 0 || x >= 160 || y < 0 || y >= 144) {
            throw std::out_of_range("Coordenadas fuera de rango LCD 160x144: x=" + std::to_string(x) + ", y=" + std::to_string(y));
        }
        visemu::plugins::PluginManager::instance().set_pixel_rgba(
            x, y,
            static_cast<uint8_t>(std::clamp(r, 0, 255)),
            static_cast<uint8_t>(std::clamp(g, 0, 255)),
            static_cast<uint8_t>(std::clamp(b, 0, 255)),
            static_cast<uint8_t>(std::clamp(a, 0, 255))
        );
    }, nb::arg("x"), nb::arg("y"), nb::arg("r"), nb::arg("g"), nb::arg("b"), nb::arg("a") = 255, "Modifica el color de un pixel");

    m.def("apply_fx", [](const std::string& fx_name) {
        std::string s = fx_name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        auto& pm = visemu::plugins::PluginManager::instance();
        if (s == "clear" || s == "normal" || s == "reset" || s == "none") {
            pm.clear_framebuffer_override();
            return;
        }

        if (s != "invert" && s != "grayscale" && s != "sepia" && s != "crt" && s != "nightvision" && s != "cyberpunk") {
            throw std::invalid_argument("Filtro visual desconocido: '" + fx_name + "' (se esperaba 'crt', 'sepia', 'grayscale', 'invert', 'nightvision', 'cyberpunk' o 'clear')");
        }

        auto core = pm.lock_core();
        if (!core) return;
        auto fb = core->get_framebuffer();
        std::vector<uint8_t> out(160 * 144 * 4);

        for (int y = 0; y < 144; ++y) {
            for (int x = 0; x < 160; ++x) {
                size_t idx = (y * 160 + x);
                size_t byte_idx = idx * 4;
                uint32_t p = fb[idx];
                uint8_t r = p & 0xFF;
                uint8_t g = (p >> 8) & 0xFF;
                uint8_t b = (p >> 16) & 0xFF;

                if (s == "invert") {
                    out[byte_idx + 0] = 255 - r;
                    out[byte_idx + 1] = 255 - g;
                    out[byte_idx + 2] = 255 - b;
                    out[byte_idx + 3] = 255;
                } else if (s == "grayscale") {
                    uint8_t lum = static_cast<uint8_t>(0.299f * r + 0.587f * g + 0.114f * b);
                    out[byte_idx + 0] = lum;
                    out[byte_idx + 1] = lum;
                    out[byte_idx + 2] = lum;
                    out[byte_idx + 3] = 255;
                } else if (s == "sepia") {
                    float tr = 0.393f * r + 0.769f * g + 0.189f * b;
                    float tg = 0.349f * r + 0.686f * g + 0.168f * b;
                    float tb = 0.272f * r + 0.534f * g + 0.131f * b;
                    out[byte_idx + 0] = static_cast<uint8_t>(std::min(255.0f, tr));
                    out[byte_idx + 1] = static_cast<uint8_t>(std::min(255.0f, tg));
                    out[byte_idx + 2] = static_cast<uint8_t>(std::min(255.0f, tb));
                    out[byte_idx + 3] = 255;
                } else if (s == "crt") {
                    float scan = (y % 2 == 1) ? 0.75f : 1.05f;
                    out[byte_idx + 0] = static_cast<uint8_t>(std::clamp(r * scan, 0.0f, 255.0f));
                    out[byte_idx + 1] = static_cast<uint8_t>(std::clamp(g * scan * 1.05f, 0.0f, 255.0f));
                    out[byte_idx + 2] = static_cast<uint8_t>(std::clamp(b * scan, 0.0f, 255.0f));
                    out[byte_idx + 3] = 255;
                } else if (s == "nightvision") {
                    uint8_t lum = static_cast<uint8_t>(0.299f * r + 0.587f * g + 0.114f * b);
                    out[byte_idx + 0] = static_cast<uint8_t>(lum * 0.1f);
                    out[byte_idx + 1] = static_cast<uint8_t>(std::min(255.0f, lum * 1.4f));
                    out[byte_idx + 2] = static_cast<uint8_t>(lum * 0.2f);
                    out[byte_idx + 3] = 255;
                } else if (s == "cyberpunk") {
                    out[byte_idx + 0] = static_cast<uint8_t>(std::min(255.0f, r * 1.3f));
                    out[byte_idx + 1] = static_cast<uint8_t>(g * 0.3f);
                    out[byte_idx + 2] = static_cast<uint8_t>(std::min(255.0f, b * 1.5f));
                    out[byte_idx + 3] = 255;
                }
            }
        }
        pm.set_framebuffer_override(out.data(), out.size());
    }, nb::arg("filter_name"), "Aplica un filtro preconfigurado ('crt', 'sepia', 'grayscale', 'invert', 'nightvision', 'cyberpunk', 'clear')");

    m.def("get_palette_colors", []() -> nb::list {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        nb::list colors;
        if (core) {
            auto cols = core->get_current_palette_colors();
            for (uint32_t c : cols) {
                nb::dict rgb;
                rgb["r"] = static_cast<int>(c & 0xFF);
                rgb["g"] = static_cast<int>((c >> 8) & 0xFF);
                rgb["b"] = static_cast<int>((c >> 16) & 0xFF);
                rgb["hex"] = c;
                colors.append(rgb);
            }
        }
        return colors;
    }, "Devuelve una lista con los 4 colores RGB activos en la paleta");

    m.def("create_palette", [](const std::string& name, uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_custom_palette(c0, c1, c2, c3);
        visemu::plugins::PluginManager::instance().enqueue_toast("Paleta '" + name + "' creada y aplicada", "Paleta Custom", "[Paleta]", 3.0f, 0xFF00FF7F);
    }, nb::arg("name"), nb::arg("c0"), nb::arg("c1"), nb::arg("c2"), nb::arg("c3"), "Crea y aplica una nueva paleta personalizada de 4 colores");

    m.def("set_scanline_palette", [](int scanline, uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_scanline_palette(scanline, c0, c1, c2, c3);
    }, nb::arg("scanline"), nb::arg("c0"), nb::arg("c1"), nb::arg("c2"), nb::arg("c3"),
       "Configura una paleta de 4 colores ARGB exclusiva para una linea de escaneo (0..143)");

    m.def("set_scanline_gradient", [](int start_y, int end_y, uint8_t r0, uint8_t g0, uint8_t b0, uint8_t r1, uint8_t g1, uint8_t b1) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        start_y = std::clamp(start_y, 0, 143);
        end_y = std::clamp(end_y, 0, 143);
        if (start_y > end_y) std::swap(start_y, end_y);
        int total = std::max(1, end_y - start_y);
        for (int y = start_y; y <= end_y; ++y) {
            float t = static_cast<float>(y - start_y) / static_cast<float>(total);
            uint8_t r = static_cast<uint8_t>(r0 + (r1 - r0) * t);
            uint8_t g = static_cast<uint8_t>(g0 + (g1 - g0) * t);
            uint8_t b = static_cast<uint8_t>(b0 + (b1 - b0) * t);
            uint32_t bg_col = 0xFF000000 | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
            core->set_scanline_palette(y, bg_col, 0xFF888888, 0xFF444444, 0xFF000000);
        }
    }, nb::arg("start_y"), nb::arg("end_y"), nb::arg("r0"), nb::arg("g0"), nb::arg("b0"), nb::arg("r1"), nb::arg("g1"), nb::arg("b1"),
       "Genera un degradado de color vertical raster a lo largo de un rango de scanlines");

    m.def("clear_scanline_palettes", []() {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->clear_scanline_palettes();
    }, "Restaura la paleta uniforme eliminando efectos copper por scanline");

    m.def("set_scanline_scroll_x", [](int scanline, int offset) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_scanline_scroll_x(scanline, static_cast<int8_t>(std::clamp(offset, -128, 127)));
    }, nb::arg("scanline"), nb::arg("offset"), "Desplaza horizontalmente una scanline (efecto de ondas de agua / calor)");

    m.def("clear_scanline_scroll", []() {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->clear_scanline_scroll();
    }, "Elimina la distorsion de scroll horizontal por scanlines");

    m.def("screen_flash", [](uint8_t r, uint8_t g, uint8_t b, uint8_t a, int frames) {
        uint32_t col = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
        visemu::plugins::PluginManager::instance().screen_flash(col, frames);
    }, nb::arg("r") = 255, nb::arg("g") = 255, nb::arg("b") = 255, nb::arg("a") = 180, nb::arg("frames") = 10,
       "Produce un destello de color con desvanecimiento sobre la pantalla");

    m.def("set_color_tint", [](uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        auto& gfx = tremu::settings::SettingsManager::instance().graphics;
        gfx.color_tint_enabled = (a > 0);
        gfx.color_tint = (static_cast<uint32_t>(a) << 24) |
                         (static_cast<uint32_t>(b) << 16) |
                         (static_cast<uint32_t>(g) << 8)  |
                         static_cast<uint32_t>(r);
    }, nb::arg("r"), nb::arg("g"), nb::arg("b"), nb::arg("a") = 128,
       "Aplica un tinte de color translúcido de post-procesado a la pantalla (RGBA)");

    m.def("get_color_tint", []() -> nb::dict {
        const auto& gfx = tremu::settings::SettingsManager::instance().graphics;
        nb::dict d;
        d["enabled"] = gfx.color_tint_enabled;
        d["r"] = static_cast<int>(gfx.color_tint & 0xFF);
        d["g"] = static_cast<int>((gfx.color_tint >> 8) & 0xFF);
        d["b"] = static_cast<int>((gfx.color_tint >> 16) & 0xFF);
        d["a"] = static_cast<int>((gfx.color_tint >> 24) & 0xFF);
        return d;
    }, "Devuelve los parámetros del tinte de color de post-procesado actual");

    m.def("clear_color_tint", []() {
        auto& gfx = tremu::settings::SettingsManager::instance().graphics;
        gfx.color_tint_enabled = false;
        gfx.color_tint = 0;
    }, "Elimina el tinte de color de post-procesado");

    m.def("get_crt_scanlines", []() -> nb::dict {
        const auto& gfx = tremu::settings::SettingsManager::instance().graphics;
        nb::dict d;
        d["enabled"] = gfx.crt_scanlines;
        d["intensity"] = gfx.crt_scanlines_intensity;
        return d;
    }, "Devuelve el estado e intensidad de las líneas de escaneo CRT");

    m.def("get_lcd_ghosting", []() -> nb::dict {
        const auto& gfx = tremu::settings::SettingsManager::instance().graphics;
        nb::dict d;
        d["enabled"] = gfx.lcd_ghosting_enabled;
        d["factor"] = gfx.lcd_ghosting_factor;
        return d;
    }, "Devuelve el estado de simulación de persistencia LCD DMG");

    m.def("get_lcd_grid", []() -> nb::dict {
        const auto& gfx = tremu::settings::SettingsManager::instance().graphics;
        nb::dict d;
        d["enabled"] = gfx.lcd_grid_enabled;
        d["intensity"] = gfx.lcd_grid_intensity;
        return d;
    }, "Devuelve el estado de la rejilla de píxeles DMG");

    m.def("get_camera", []() -> nb::dict {
        const auto& gfx = tremu::settings::SettingsManager::instance().graphics;
        nb::dict d;
        d["zoom"] = gfx.camera_zoom;
        d["offset_x"] = gfx.camera_offset_x;
        d["offset_y"] = gfx.camera_offset_y;
        return d;
    }, "Devuelve el zoom y desplazamiento actuales de la cámara");

    m.def("set_ambient_glow", [](bool enabled) {
        tremu::settings::SettingsManager::instance().graphics.ambient_glow_enabled = enabled;
    }, nb::arg("enabled"), "Activa o desactiva el resplandor ambiental suave Ambilight alrededor de la pantalla");

    m.def("get_ambient_glow", []() -> bool {
        return tremu::settings::SettingsManager::instance().graphics.ambient_glow_enabled;
    }, "Comprueba si el resplandor Ambilight esta activo");

    m.def("get_frame_luminance", []() -> float {
        std::array<uint8_t, 160 * 144 * 4> buf;
        visemu::plugins::PluginManager::instance().get_framebuffer_snapshot(buf.data());
        double total = 0.0;
        constexpr size_t pixels = 160 * 144;
        for (size_t i = 0; i < pixels; ++i) {
            uint8_t r = buf[i * 4 + 0];
            uint8_t g = buf[i * 4 + 1];
            uint8_t b = buf[i * 4 + 2];
            total += 0.299 * r + 0.587 * g + 0.114 * b;
        }
        return static_cast<float>(total / static_cast<double>(pixels));
    }, "Calcula la luminancia perceptual media (0.0 a 255.0) del framebuffer actual de 160x144");

    m.def("reset_camera", []() {
        auto& g = tremu::settings::SettingsManager::instance().graphics;
        g.camera_zoom = 1.0f;
        g.camera_offset_x = 0.0f;
        g.camera_offset_y = 0.0f;
    }, "Restablece el zoom (1.0x) y desplazamiento (0, 0) de la camara de juego");
}

} // namespace visemu::plugins
