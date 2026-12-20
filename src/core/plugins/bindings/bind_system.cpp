#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_system(nb::module_ m) {
    m.def("version", []() {
        return "VisEmu 2.0.0";
    }, "Devuelve la versión actual del motor VisEmu");

    m.def("pause", []() {
        auto& pm = visemu::plugins::PluginManager::instance();
        pm.req_pause = true;
        pm.req_resume = false;
        pm.set_paused(true);
    }, "Pausa la emulacion");

    m.def("resume", []() {
        auto& pm = visemu::plugins::PluginManager::instance();
        pm.req_resume = true;
        pm.req_pause = false;
        pm.set_paused(false);
    }, "Reanuda la emulacion");

    m.def("toggle_pause", []() {
        auto& pm = visemu::plugins::PluginManager::instance();
        if (pm.is_paused()) {
            pm.req_resume = true;
            pm.req_pause = false;
            pm.set_paused(false);
        } else {
            pm.req_pause = true;
            pm.req_resume = false;
            pm.set_paused(true);
        }
    }, "Alterna el estado de pausa de la emulacion");

    m.def("reset", []() {
        visemu::plugins::PluginManager::instance().req_reset = true;
    }, "Reinicia el emulador y el juego actual");

    m.def("load_rom", [](const std::string& filepath) {
        std::lock_guard<std::mutex> lock(visemu::plugins::PluginManager::instance().req_rom_mutex);
        visemu::plugins::PluginManager::instance().req_load_rom_path = filepath;
    }, nb::arg("filepath"), "Solicita cargar una ROM desde la ruta de archivo especificada");

    m.def("get_speed", []() -> float {
        auto guard = visemu::plugins::PluginManager::instance().lock_core();
        return tremu::settings::SettingsManager::instance().emulation.speed_multiplier;
    }, "Obtiene el multiplicador de velocidad de emulacion actual");

    m.def("set_speed", [](float speed) {
        if (std::isnan(speed) || speed <= 0.0f) {
            throw std::invalid_argument("Velocidad de emulacion invalida: " + std::to_string(speed) + ". Debe ser un numero positivo.");
        }
        auto guard = visemu::plugins::PluginManager::instance().lock_core();
        tremu::settings::SettingsManager::instance().emulation.speed_multiplier = std::clamp(speed, 0.1f, 10.0f);
    }, nb::arg("speed"), "Modifica la velocidad de emulacion (0.25x a 4.0x)");

    m.def("on_frame", [](nb::callable callback) -> uint32_t {
        return visemu::plugins::PluginManager::instance().register_frame_callback([callback]() {
            callback();
        });
    }, nb::arg("callback"), "Registra una funcion Python para ser ejecutada por imagen recibida en el hilo de plugins (30 Hz por defecto, devuelve un token)");

    m.def("log", [](const std::string& message, const std::string& level) {
        if (level.empty() || level == "INFO") {
            visemu::plugins::PluginManager::instance().log(message);
        } else {
            visemu::plugins::PluginManager::instance().log("[" + level + "] " + message);
        }
    }, nb::arg("message"), nb::arg("level") = "INFO", "Envia un mensaje a la consola de plugins de la interfaz de VisEmu");

    m.def("clear_logs", []() {
        visemu::plugins::PluginManager::instance().clear_logs();
    }, "Limpia los mensajes de la consola de la interfaz");

    m.def("get_logs", []() -> nb::list {
        auto logs = visemu::plugins::PluginManager::instance().get_logs();
        nb::list res;
        for (const auto& entry : logs) {
            res.append(entry);
        }
        return res;
    }, "Devuelve la lista de mensajes registrados en la consola de plugins");

    m.def("is_script_running", []() -> bool {
        return visemu::plugins::PluginManager::instance().is_script_running();
    }, "Indica si hay un script de Python en ejecucion en el hilo worker");

    m.def("get_current_script", []() -> std::string {
        return visemu::plugins::PluginManager::instance().get_current_script();
    }, "Devuelve el nombre o ruta del script de Python activo");

    m.def("save_state", [](int slot) -> bool {
        if (slot < 0 || slot > 9) {
            throw std::out_of_range("Slot de guardado fuera de rango [0, 9]: " + std::to_string(slot));
        }
        return visemu::plugins::PluginManager::instance().save_state_slot(slot);
    }, nb::arg("slot") = 0, "Guarda un estado en disco en la ranura del juego (0 a 9)");

    m.def("load_state", [](int slot) -> bool {
        if (slot < 0 || slot > 9) {
            throw std::out_of_range("Slot de guardado fuera de rango [0, 9]: " + std::to_string(slot));
        }
        return visemu::plugins::PluginManager::instance().load_state_slot(slot);
    }, nb::arg("slot") = 0, "Carga el estado desde la ranura en disco del juego (0 a 9)");

    m.def("save_state_to_file", [](const std::string& filepath) -> bool {
        return visemu::plugins::PluginManager::instance().save_state_to_file(filepath);
    }, nb::arg("filepath"), "Guarda el estado de la emulacion en un archivo en disco");

    m.def("load_state_from_file", [](const std::string& filepath) -> bool {
        return visemu::plugins::PluginManager::instance().load_state_from_file(filepath);
    }, nb::arg("filepath"), "Carga el estado de la emulacion desde un archivo en disco");

    m.def("rewind", [](int steps) {
        if (steps <= 0) {
            throw std::invalid_argument("El numero de pasos a rebobinar debe ser al menos 1: " + std::to_string(steps));
        }
        visemu::plugins::PluginManager::instance().req_rewind_steps = steps;
    }, nb::arg("steps") = 1, "Rebobina la emulacion en N pasos temporales");

    m.def("save_state_bytes", []() -> nb::bytes {
        auto state = visemu::plugins::PluginManager::instance().save_state_bytes();
        return nb::bytes(reinterpret_cast<const char*>(state.data()), state.size());
    }, "Guarda y devuelve el estado completo de emulacion serializado en memoria como bytes");

    m.def("load_state_bytes", [](nb::bytes data) -> bool {
        std::span<const uint8_t> sp(reinterpret_cast<const uint8_t*>(data.c_str()), data.size());
        return visemu::plugins::PluginManager::instance().load_state_bytes(sp);
    }, nb::arg("data"), "Carga un estado completo de emulacion desde bytes en memoria");

    m.def("is_paused", []() -> bool {
        return visemu::plugins::PluginManager::instance().is_paused();
    }, "Indica si el emulador esta en pausa");

    m.def("get_rewind_count", []() -> size_t {
        return visemu::plugins::PluginManager::instance().get_rewind_snapshots_count();
    }, "Obtiene el numero de instantaneas de rebobinado disponibles en memoria");

    m.def("unregister_on_frame", [](uint32_t token) -> bool {
        return visemu::plugins::PluginManager::instance().unregister_frame_callback(token);
    }, nb::arg("token"), "Desregistra un callback de fotograma por su token ID");

    m.def("clear_frame_callbacks", []() {
        visemu::plugins::PluginManager::instance().clear_frame_callbacks();
    }, "Elimina todos los callbacks de fotograma registrados");

    m.def("on_start", [](nb::callable callback) -> uint32_t {
        return visemu::plugins::PluginManager::instance().register_start_callback([callback]() {
            callback();
        });
    }, nb::arg("callback"), "Registra un callback invocado al iniciar o reiniciar la emulacion (devuelve token ID)");

    m.def("unregister_on_start", [](uint32_t token) -> bool {
        return visemu::plugins::PluginManager::instance().unregister_start_callback(token);
    }, nb::arg("token"), "Desregistra un callback de inicio por su token ID");

    m.def("clear_start_callbacks", []() {
        visemu::plugins::PluginManager::instance().clear_start_callbacks();
    }, "Elimina todos los callbacks de inicio/reinicio registrados");

    m.def("on_scanline", [](uint8_t line, nb::callable callback) -> uint32_t {
        if (line > 153) throw nb::index_error("La linea debe estar entre 0 y 153");
        return visemu::plugins::PluginManager::instance().register_scanline_callback(
            line,
            [callback](uint8_t l) {
                callback(l);
            }
        );
    }, nb::arg("scanline"), nb::arg("callback"), "Registra un hook por linea de escaneo (devuelve token ID)");

    m.def("unregister_on_scanline", [](uint32_t token) -> bool {
        return visemu::plugins::PluginManager::instance().unregister_scanline_callback(token);
    }, nb::arg("token"), "Desregistra un hook de scanline por su token ID");

    m.def("clear_scanline_callbacks", []() {
        visemu::plugins::PluginManager::instance().clear_scanline_callbacks();
    }, "Elimina todos los callbacks de scanline registrados");

    m.def("send_serial_byte", [](uint8_t byte) {
        visemu::plugins::PluginManager::instance().send_serial_byte(byte);
    }, nb::arg("byte"), "Inyecta un byte en el bus de comunicacion Serial/Link Cable");

    m.def("on_serial", [](nb::callable callback) -> uint32_t {
        return visemu::plugins::PluginManager::instance().register_serial_callback(
            [callback](uint8_t b) {
                callback(b);
            }
        );
    }, nb::arg("callback"), "Registra un callback invocado al transmitirse un byte por Serial Link Cable (devuelve token ID)");

    m.def("unregister_on_serial", [](uint32_t token) -> bool {
        return visemu::plugins::PluginManager::instance().unregister_serial_callback(token);
    }, nb::arg("token"), "Desregistra un hook de serial por su token ID");

    m.def("clear_serial_callbacks", []() {
        visemu::plugins::PluginManager::instance().clear_serial_callbacks();
    }, "Elimina todos los callbacks de comunicacion serial registrados");

    m.def("clear_all_callbacks", []() {
        auto& pm = visemu::plugins::PluginManager::instance();
        pm.clear_frame_callbacks();
        pm.clear_start_callbacks();
        pm.clear_scanline_callbacks();
        pm.clear_serial_callbacks();
    }, "Elimina todos los callbacks registrados (fotograma, inicio, scanline y serial)");

    m.def("get_serial_registers", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        uint8_t sb = core->read_byte(0xFF01);
        uint8_t sc = core->read_byte(0xFF02);
        d["SB"] = sb;
        d["SC"] = sc;
        d["sb"] = sb;
        d["sc"] = sc;
        d["transfer_active"] = (sc & 0x80) != 0;
        d["internal_clock"] = (sc & 0x01) != 0;
        return d;
    }, "Obtiene los registros de hardware del bus Serial Link Cable ($FF01 SB y $FF02 SC)");

    m.def("set_serial_registers", [](std::optional<uint8_t> sb, std::optional<uint8_t> sc) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        if (sb.has_value()) core->write_byte(0xFF01, sb.value());
        if (sc.has_value()) core->write_byte(0xFF02, sc.value());
    }, nb::arg("sb") = nb::none(), nb::arg("sc") = nb::none(),
       "Escribe en los registros de hardware del bus Serial Link Cable ($FF01 SB y/o $FF02 SC)");

    m.def("get_emulation_settings", []() -> nb::dict {
        auto& emu = tremu::settings::SettingsManager::instance().emulation;
        nb::dict d;
        d["speed_multiplier"] = emu.speed_multiplier;
        d["pause_on_focus_loss"] = emu.pause_on_focus_loss;
        d["boot_clean_room"] = emu.boot_clean_room;
        return d;
    }, "Obtiene los parametros actuales de configuracion de emulacion");

    m.def("set_emulation_settings", [](std::optional<float> speed_multiplier,
                                       std::optional<bool> pause_on_focus_loss,
                                       std::optional<bool> boot_clean_room) {
        auto& emu = tremu::settings::SettingsManager::instance().emulation;
        if (speed_multiplier.has_value()) {
            if (std::isnan(speed_multiplier.value()) || speed_multiplier.value() <= 0.0f) {
                throw std::invalid_argument("speed_multiplier debe ser mayor a 0");
            }
            emu.speed_multiplier = std::clamp(speed_multiplier.value(), 0.1f, 10.0f);
        }
        if (pause_on_focus_loss.has_value()) {
            emu.pause_on_focus_loss = pause_on_focus_loss.value();
        }
        if (boot_clean_room.has_value()) {
            emu.boot_clean_room = boot_clean_room.value();
        }
    }, nb::arg("speed_multiplier") = nb::none(),
       nb::arg("pause_on_focus_loss") = nb::none(),
       nb::arg("boot_clean_room") = nb::none(),
       "Actualiza selectivamente los parametros de configuracion de emulacion");
}

} // namespace visemu::plugins
