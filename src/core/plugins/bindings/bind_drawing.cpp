#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_drawing(nb::module_ m) {
m.def("draw_detection_box", [](float x, float y, float w, float h, const std::string& label,
                                   uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        // En Dear ImGui el formato de color es IM_COL32(R, G, B, A) = (A<<24) | (B<<16) | (G<<8) | R
        uint32_t col = (static_cast<uint32_t>(a) << 24) |
                       (static_cast<uint32_t>(b) << 16) |
                       (static_cast<uint32_t>(g) << 8)  |
                       static_cast<uint32_t>(r);
        tremu::settings::SettingsManager::instance().add_vision_overlay(x, y, w, h, label, col);
    }, nb::arg("x"), nb::arg("y"), nb::arg("w"), nb::arg("h"), nb::arg("label") = "",
       nb::arg("r") = 0, nb::arg("g") = 255, nb::arg("b") = 128, nb::arg("a") = 255,
       "Dibuja un rectangulo de deteccion asistiva sobre la pantalla de juego (para OCR o IA)");

    m.def("draw_text", [](float x, float y, const std::string& text, int r, int g, int b, int a, float scale) {
        uint32_t col = (std::clamp(a, 0, 255) << 24) | (std::clamp(b, 0, 255) << 16) | (std::clamp(g, 0, 255) << 8) | std::clamp(r, 0, 255);
        tremu::settings::SettingsManager::instance().add_text_overlay(x, y, text, col, scale);
    }, nb::arg("x"), nb::arg("y"), nb::arg("text"), nb::arg("r") = 255, nb::arg("g") = 255, nb::arg("b") = 255, nb::arg("a") = 255, nb::arg("scale") = 1.0f,
       "Dibuja texto sobre la pantalla de juego");

    m.def("draw_line", [](float x1, float y1, float x2, float y2, int r, int g, int b, int a, float thickness) {
        uint32_t col = (std::clamp(a, 0, 255) << 24) | (std::clamp(b, 0, 255) << 16) | (std::clamp(g, 0, 255) << 8) | std::clamp(r, 0, 255);
        tremu::settings::SettingsManager::instance().add_line_overlay(x1, y1, x2, y2, col, thickness);
    }, nb::arg("x1"), nb::arg("y1"), nb::arg("x2"), nb::arg("y2"), nb::arg("r") = 0, nb::arg("g") = 255, nb::arg("b") = 0, nb::arg("a") = 255, nb::arg("thickness") = 1.5f,
       "Dibuja una linea vectorial sobre la pantalla");

    m.def("draw_circle", [](float cx, float cy, float radius, int r, int g, int b, int a, bool filled, float thickness) {
        uint32_t col = (std::clamp(a, 0, 255) << 24) | (std::clamp(b, 0, 255) << 16) | (std::clamp(g, 0, 255) << 8) | std::clamp(r, 0, 255);
        tremu::settings::SettingsManager::instance().add_circle_overlay(cx, cy, radius, col, filled, thickness);
    }, nb::arg("cx"), nb::arg("cy"), nb::arg("radius"), nb::arg("r") = 255, nb::arg("g") = 0, nb::arg("b") = 0, nb::arg("a") = 255, nb::arg("filled") = false, nb::arg("thickness") = 1.5f,
       "Dibuja un circulo vectorial sobre la pantalla");

    m.def("clear_drawings", []() {
        tremu::settings::SettingsManager::instance().clear_vision_overlays();
    }, "Elimina todas las figuras, textos y cajas HUD dibujadas");

    m.def("draw_rect", [](float x, float y, float w, float h, int r, int g, int b, int a, bool filled, float thickness, float radius) {
        uint32_t col = (std::clamp(a, 0, 255) << 24) | (std::clamp(b, 0, 255) << 16) | (std::clamp(g, 0, 255) << 8) | std::clamp(r, 0, 255);
        tremu::settings::SettingsManager::instance().add_rect_overlay(x, y, w, h, col, filled, thickness, radius);
    }, nb::arg("x"), nb::arg("y"), nb::arg("w"), nb::arg("h"), nb::arg("r") = 0, nb::arg("g") = 255, nb::arg("b") = 0, nb::arg("a") = 255, nb::arg("filled") = false, nb::arg("thickness") = 1.5f, nb::arg("radius") = 0.0f,
       "Dibuja un rectangulo vectorial sobre la pantalla");

    m.def("draw_health_bar", [](float x, float y, float w, float h, float current, float max_val, uint32_t fill_color, uint32_t bg_color) {
        auto& sm = tremu::settings::SettingsManager::instance();
        sm.add_rect_overlay(x, y, w, h, bg_color, true, 1.0f);
        float pct = std::clamp(max_val > 0.0f ? (current / max_val) : 0.0f, 0.0f, 1.0f);
        if (pct > 0.0f) {
            sm.add_rect_overlay(x, y, w * pct, h, fill_color, true, 1.0f);
        }
        sm.add_rect_overlay(x, y, w, h, 0xFFFFFFFF, false, 1.0f);
    }, nb::arg("x"), nb::arg("y"), nb::arg("w"), nb::arg("h"), nb::arg("current"), nb::arg("max_val"),
       nb::arg("fill_color") = 0x00FF00FF, nb::arg("bg_color") = 0x333333FF,
       "Dibuja una barra de salud o progreso visual sobre la pantalla");

    m.def("draw_triangle", [](float x1, float y1, float x2, float y2, float x3, float y3,
                              int r, int g, int b, int a, bool filled, float thickness) {
        uint32_t col = (std::clamp(a, 0, 255) << 24) | (std::clamp(b, 0, 255) << 16) | (std::clamp(g, 0, 255) << 8) | std::clamp(r, 0, 255);
        tremu::settings::SettingsManager::instance().add_triangle_overlay(x1, y1, x2, y2, x3, y3, col, filled, thickness);
    }, nb::arg("x1"), nb::arg("y1"), nb::arg("x2"), nb::arg("y2"), nb::arg("x3"), nb::arg("y3"),
       nb::arg("r") = 0, nb::arg("g") = 255, nb::arg("b") = 255, nb::arg("a") = 255, nb::arg("filled") = false, nb::arg("thickness") = 1.5f,
       "Dibuja un triangulo sobre la pantalla");

    m.def("draw_pixel", [](float x, float y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        uint32_t col = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
        tremu::settings::SettingsManager::instance().add_rect_overlay(x, y, 1.0f, 1.0f, col, true, 1.0f);
    }, nb::arg("x"), nb::arg("y"), nb::arg("r") = 255, nb::arg("g") = 255, nb::arg("b") = 255, nb::arg("a") = 255,
       "Dibuja un pixel en la capa superpuesta");


    m.def("draw_rect_filled", [](float x, float y, float w, float h, uint32_t color, float radius) {
        tremu::settings::SettingsManager::instance().add_rect_overlay(x, y, w, h, color, true, 1.0f, radius);
    }, nb::arg("x"), nb::arg("y"), nb::arg("w"), nb::arg("h"), nb::arg("color") = 0x00FF00FF, nb::arg("radius") = 0.0f,
       "Dibuja un rectangulo relleno con esquinas redondeadas sobre la pantalla");

    m.def("draw_circle_filled", [](float cx, float cy, float radius, uint32_t color) {
        tremu::settings::SettingsManager::instance().add_circle_overlay(cx, cy, radius, color, true, 1.0f);
    }, nb::arg("center_x"), nb::arg("center_y"), nb::arg("radius"), nb::arg("color") = 0x00FF00FF,
       "Dibuja un circulo relleno sobre la pantalla");

    m.def("draw_vision_box", [](float x, float y, float w, float h, const std::string& label, float confidence, uint32_t color) {
        std::string full_label = label;
        if (confidence < 0.999f && !label.empty()) {
            char buf[32];
            snprintf(buf, sizeof(buf), " (%.0f%%)", confidence * 100.0f);
            full_label += buf;
        }
        tremu::settings::SettingsManager::instance().add_vision_overlay(x, y, w, h, full_label, color);
    }, nb::arg("x"), nb::arg("y"), nb::arg("w"), nb::arg("h"), nb::arg("label") = "", nb::arg("confidence") = 1.0f, nb::arg("color") = 0x00FF00FF,
       "Dibuja un cuadro de deteccion con etiqueta y porcentaje de confianza en la pantalla");

    m.def("draw_grid", [](float cell_w, float cell_h, int r, int g, int b, int a, float thickness) {
        if (cell_w <= 0.0f || cell_h <= 0.0f || std::isnan(cell_w) || std::isnan(cell_h)) {
            throw std::invalid_argument("Las dimensiones de celda de la cuadricula deben ser mayores a 0");
        }
        uint32_t col = (std::clamp(a, 0, 255) << 24) | (std::clamp(b, 0, 255) << 16) |
                       (std::clamp(g, 0, 255) << 8) | std::clamp(r, 0, 255);
        auto& sm = tremu::settings::SettingsManager::instance();
        for (float x = cell_w; x < 160.0f; x += cell_w) {
            sm.add_line_overlay(x, 0.0f, x, 144.0f, col, thickness);
        }
        for (float y = cell_h; y < 144.0f; y += cell_h) {
            sm.add_line_overlay(0.0f, y, 160.0f, y, col, thickness);
        }
    }, nb::arg("cell_w") = 8.0f, nb::arg("cell_h") = 8.0f,
       nb::arg("r") = 255, nb::arg("g") = 255, nb::arg("b") = 255, nb::arg("a") = 60, nb::arg("thickness") = 1.0f,
       "Dibuja una cuadricula de mosaicos o coordenadas sobre el LCD de 160x144");

    m.def("draw_crosshair", [](float x, float y, float size, int r, int g, int b, int a, float thickness) {
        if (size <= 0.0f || std::isnan(size)) {
            throw std::invalid_argument("El tamaño de la mira (crosshair) debe ser mayor a 0");
        }
        uint32_t col = (std::clamp(a, 0, 255) << 24) | (std::clamp(b, 0, 255) << 16) |
                       (std::clamp(g, 0, 255) << 8) | std::clamp(r, 0, 255);
        auto& sm = tremu::settings::SettingsManager::instance();
        sm.add_line_overlay(x - size, y, x + size, y, col, thickness);
        sm.add_line_overlay(x, y - size, x, y + size, col, thickness);
    }, nb::arg("x"), nb::arg("y"), nb::arg("size") = 4.0f,
       nb::arg("r") = 255, nb::arg("g") = 50, nb::arg("b") = 50, nb::arg("a") = 255, nb::arg("thickness") = 1.0f,
       "Dibuja un marcador de mira (crosshair) en las coordenadas (x, y) de la pantalla");

    m.def("get_overlay_counts", []() -> nb::dict {
        auto& sm = tremu::settings::SettingsManager::instance();
        nb::dict d;
        size_t v = sm.vision_overlays.size();
        size_t t = sm.text_overlays.size();
        size_t l = sm.line_overlays.size();
        size_t c = sm.circle_overlays.size();
        size_t r = sm.rect_overlays.size();
        size_t tr = sm.triangle_overlays.size();
        d["vision_boxes"] = v;
        d["texts"] = t;
        d["lines"] = l;
        d["circles"] = c;
        d["rects"] = r;
        d["triangles"] = tr;
        d["total"] = v + t + l + c + r + tr;
        return d;
    }, "Devuelve el recuento actual de primitivas graficas activas en la capa superpuesta");

    m.def("draw_polygon", [](nb::sequence points, int r, int g, int b, int a, bool closed, float thickness) {
        size_t n = nb::len(points);
        if (n < 2) {
            throw std::invalid_argument("draw_polygon requiere al menos 2 puntos (x, y)");
        }
        uint32_t col = (static_cast<uint32_t>(std::clamp(a, 0, 255)) << 24) |
                       (static_cast<uint32_t>(std::clamp(b, 0, 255)) << 16) |
                       (static_cast<uint32_t>(std::clamp(g, 0, 255)) << 8)  |
                       static_cast<uint32_t>(std::clamp(r, 0, 255));
        std::vector<std::pair<float, float>> pts;
        pts.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            nb::sequence pt = nb::cast<nb::sequence>(points[i]);
            if (nb::len(pt) < 2) {
                throw std::invalid_argument("Cada punto de draw_polygon debe contener dos coordenadas (x, y)");
            }
            pts.emplace_back(nb::cast<float>(pt[0]), nb::cast<float>(pt[1]));
        }
        auto& sm = tremu::settings::SettingsManager::instance();
        for (size_t i = 0; i + 1 < n; ++i) {
            sm.add_line_overlay(pts[i].first, pts[i].second, pts[i + 1].first, pts[i + 1].second, col, thickness);
        }
        if (closed && n >= 3) {
            sm.add_line_overlay(pts.back().first, pts.back().second, pts.front().first, pts.front().second, col, thickness);
        }
    }, nb::arg("points"), nb::arg("r") = 0, nb::arg("g") = 255, nb::arg("b") = 255, nb::arg("a") = 255,
       nb::arg("closed") = true, nb::arg("thickness") = 1.5f,
       "Dibuja una polilinea o poligono cerrado conectando una secuencia de puntos (x, y)");

    m.def("draw_arrow", [](float x1, float y1, float x2, float y2, int r, int g, int b, int a, float thickness, float head_size) {
        if (head_size <= 0.0f || std::isnan(head_size)) {
            throw std::invalid_argument("head_size en draw_arrow debe ser mayor a 0");
        }
        uint32_t col = (static_cast<uint32_t>(std::clamp(a, 0, 255)) << 24) |
                       (static_cast<uint32_t>(std::clamp(b, 0, 255)) << 16) |
                       (static_cast<uint32_t>(std::clamp(g, 0, 255)) << 8)  |
                       static_cast<uint32_t>(std::clamp(r, 0, 255));
        auto& sm = tremu::settings::SettingsManager::instance();
        sm.add_line_overlay(x1, y1, x2, y2, col, thickness);
        float dx = x2 - x1;
        float dy = y2 - y1;
        float len = std::hypot(dx, dy);
        if (len > 0.001f) {
            float angle = std::atan2(dy, dx);
            constexpr float wing_angle = 2.6179938f;
            float hx1 = x2 + head_size * std::cos(angle + wing_angle);
            float hy1 = y2 + head_size * std::sin(angle + wing_angle);
            float hx2 = x2 + head_size * std::cos(angle - wing_angle);
            float hy2 = y2 + head_size * std::sin(angle - wing_angle);
            sm.add_line_overlay(x2, y2, hx1, hy1, col, thickness);
            sm.add_line_overlay(x2, y2, hx2, hy2, col, thickness);
        }
    }, nb::arg("x1"), nb::arg("y1"), nb::arg("x2"), nb::arg("y2"),
       nb::arg("r") = 0, nb::arg("g") = 255, nb::arg("b") = 128, nb::arg("a") = 255,
       nb::arg("thickness") = 1.5f, nb::arg("head_size") = 4.0f,
       "Dibuja una flecha direccional desde (x1, y1) hasta (x2, y2) sobre la pantalla");

    m.def("draw_progress_ring", [](float cx, float cy, float radius, float progress, int r, int g, int b, int a, float thickness, int segments) {
        if (radius <= 0.0f || std::isnan(radius)) {
            throw std::invalid_argument("El radio del anillo de progreso debe ser mayor a 0");
        }
        if (segments < 3 || segments > 128) {
            throw std::invalid_argument("El numero de segmentos del anillo debe estar entre 3 y 128");
        }
        float clamped = std::clamp(progress, 0.0f, 1.0f);
        if (clamped <= 0.0f) return;
        uint32_t col = (static_cast<uint32_t>(std::clamp(a, 0, 255)) << 24) |
                       (static_cast<uint32_t>(std::clamp(b, 0, 255)) << 16) |
                       (static_cast<uint32_t>(std::clamp(g, 0, 255)) << 8)  |
                       static_cast<uint32_t>(std::clamp(r, 0, 255));
        auto& sm = tremu::settings::SettingsManager::instance();
        constexpr float start_angle = -1.5707963f;
        float total_angle = clamped * 6.2831853f;
        int active_segs = std::max(1, static_cast<int>(std::ceil(clamped * static_cast<float>(segments))));
        for (int i = 0; i < active_segs; ++i) {
            float a0 = start_angle + total_angle * (static_cast<float>(i) / static_cast<float>(active_segs));
            float a1 = start_angle + total_angle * (static_cast<float>(i + 1) / static_cast<float>(active_segs));
            sm.add_line_overlay(
                cx + radius * std::cos(a0), cy + radius * std::sin(a0),
                cx + radius * std::cos(a1), cy + radius * std::sin(a1),
                col, thickness
            );
        }
    }, nb::arg("center_x"), nb::arg("center_y"), nb::arg("radius"), nb::arg("progress"),
       nb::arg("r") = 0, nb::arg("g") = 255, nb::arg("b") = 128, nb::arg("a") = 255,
       nb::arg("thickness") = 2.0f, nb::arg("segments") = 16,
       "Dibuja un arco circular de progreso (0.0 a 1.0) alrededor de (center_x, center_y)");
}

} // namespace visemu::plugins
