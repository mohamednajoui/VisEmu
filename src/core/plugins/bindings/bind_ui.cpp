#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_ui(nb::module_ m) {
    m.def("set_status_message", [](const std::string& message) {
        visemu::plugins::PluginManager::instance().set_status_message(message);
    }, nb::arg("message"), "Establece un mensaje temporal en la barra de estado de la ventana principal");

    m.def("get_status_message", []() -> std::string {
        return visemu::plugins::PluginManager::instance().get_status_message();
    }, "Obtiene el mensaje actual de la barra de estado de la ventana principal");

    m.def("toast", [](const std::string& message, const std::string& title, const std::string& icon, float duration, int r, int g, int b) {
        uint32_t col = (0xFF << 24) | (std::clamp(b, 0, 255) << 16) | (std::clamp(g, 0, 255) << 8) | std::clamp(r, 0, 255);
        visemu::plugins::PluginManager::instance().enqueue_toast(message, title, icon, duration, col);
    }, nb::arg("message"), nb::arg("title") = "VisEmu", nb::arg("icon") = "[Py]", nb::arg("duration") = 3.5f,
       nb::arg("r") = 0, nb::arg("g") = 230, nb::arg("b") = 120,
       "Muestra una notificacion flotante animada (Toast) en la interfaz");

    m.def("notify", [](const std::string& title, const std::string& message) {
        visemu::plugins::PluginManager::instance().enqueue_toast(message, title, "[Info]", 3.0f, 0xFF40D040);
    }, nb::arg("title"), nb::arg("message"), "Muestra un aviso rapido en pantalla");

    m.def("set_theme", [](const std::string& theme_name) -> bool {
        std::string s = theme_name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        int th = -1;
        if (s == "dmg" || s == "classic" || s == "clasico") th = 0;
        else if (s == "dark" || s == "oscuro" || s == "tactico") th = 1;
        else if (s == "pocket" || s == "silver" || s == "plata") th = 2;
        else if (s == "atomic" || s == "purple" || s == "purpura" || s == "color") th = 3;
        else {
            throw std::invalid_argument("Tema de interfaz desconocido: '" + theme_name + "'. Opciones validas: 'classic', 'dark', 'pocket', 'atomic'");
        }
        visemu::plugins::PluginManager::instance().req_change_ui_theme = th;
        return true;
    }, nb::arg("theme_name"), "Cambia el tema estetico de la interfaz ('classic', 'dark', 'pocket', 'atomic')");

    m.def("set_window_title", [](const std::string& title) {
        visemu::plugins::PluginManager::instance().set_window_title(title);
    }, nb::arg("title"), "Personaliza el titulo de la ventana del emulador");

    m.def("set_show_fps", [](bool enabled) {
        tremu::settings::SettingsManager::instance().graphics.show_fps = enabled;
    }, nb::arg("enabled"), "Muestra u oculta el indicador de fotogramas por segundo (FPS) en pantalla");

    m.def("get_show_fps", []() -> bool {
        return tremu::settings::SettingsManager::instance().graphics.show_fps;
    }, "Indica si el contador de FPS en pantalla esta activo");

    m.def("set_vision_overlay_visible", [](bool visible) {
        tremu::settings::SettingsManager::instance().plugins.show_vision_overlay = visible;
    }, nb::arg("visible"), "Activa o desactiva la visibilidad global de la capa de superposicion visual (HUD / IA)");

    m.def("is_vision_overlay_visible", []() -> bool {
        return tremu::settings::SettingsManager::instance().plugins.show_vision_overlay;
    }, "Indica si la capa de superposicion visual (HUD / IA) esta visible");

    m.def("clear_status_message", []() {
        visemu::plugins::PluginManager::instance().set_status_message("");
    }, "Limpia el mensaje actual de la barra de estado de la ventana principal");

    m.def("toast_success", [](const std::string& message, const std::string& title, float duration) {
        uint32_t col = (0xFFu << 24) | (100u << 16) | (220u << 8) | 40u;
        visemu::plugins::PluginManager::instance().enqueue_toast(message, title, "[OK]", duration, col);
    }, nb::arg("message"), nb::arg("title") = "Exito", nb::arg("duration") = 3.5f,
       "Muestra una notificacion Toast de exito con estilo verde");

    m.def("toast_warning", [](const std::string& message, const std::string& title, float duration) {
        uint32_t col = (0xFFu << 24) | (40u << 16) | (190u << 8) | 255u;
        visemu::plugins::PluginManager::instance().enqueue_toast(message, title, "[!]", duration, col);
    }, nb::arg("message"), nb::arg("title") = "Aviso", nb::arg("duration") = 4.0f,
       "Muestra una notificacion Toast de advertencia con estilo ambar");

    m.def("toast_error", [](const std::string& message, const std::string& title, float duration) {
        uint32_t col = (0xFFu << 24) | (70u << 16) | (70u << 8) | 255u;
        visemu::plugins::PluginManager::instance().enqueue_toast(message, title, "[X]", duration, col);
    }, nb::arg("message"), nb::arg("title") = "Error", nb::arg("duration") = 5.0f,
       "Muestra una notificacion Toast de error critico con estilo rojo");
}

} // namespace visemu::plugins
