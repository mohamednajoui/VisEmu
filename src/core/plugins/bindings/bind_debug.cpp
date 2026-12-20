#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_debug(nb::module_ m) {
    m.def("hit_node", [](uint32_t node_id) {
        visemu::nodes::NodeDebugger::instance().hit_node(node_id);
    }, nb::arg("node_id"), "Notifica la ejecución de un nodo visual para iluminación en vivo");

    m.def("hit_link", [](uint32_t link_id) {
        visemu::nodes::NodeDebugger::instance().hit_link(link_id);
    }, nb::arg("link_id"), "Notifica el flujo por un cable visual para animación de pulso");

    m.def("set_pin_value", [](uint32_t pin_id, const std::string& value) {
        visemu::nodes::NodeDebugger::instance().set_pin_value(pin_id, value);
    }, nb::arg("pin_id"), nb::arg("value"), "Actualiza el valor en vivo de un pin inspeccionado");

    m.def("get_pin_value", [](uint32_t pin_id) -> std::string {
        return visemu::nodes::NodeDebugger::instance().get_pin_value(pin_id);
    }, nb::arg("pin_id"), "Obtiene el último valor registrado en un pin inspeccionado");

    m.def("has_breakpoint", [](uint32_t node_id) -> bool {
        return visemu::nodes::NodeDebugger::instance().has_breakpoint(node_id);
    }, nb::arg("node_id"), "Comprueba si un nodo tiene un punto de interrupción activo");

    m.def("set_breakpoint", [](uint32_t node_id, bool enabled) {
        visemu::nodes::NodeDebugger::instance().set_breakpoint(node_id, enabled);
    }, nb::arg("node_id"), nb::arg("enabled") = true, "Activa o desactiva un punto de interrupción en un nodo visual");

    m.def("toggle_breakpoint", [](uint32_t node_id) {
        visemu::nodes::NodeDebugger::instance().toggle_breakpoint(node_id);
    }, nb::arg("node_id"), "Alterna el estado del punto de interrupción en un nodo visual");

    m.def("get_breakpoints", []() -> nb::list {
        const auto& bps = visemu::nodes::NodeDebugger::instance().get_breakpoints();
        std::vector<uint32_t> sorted_bps(bps.begin(), bps.end());
        std::sort(sorted_bps.begin(), sorted_bps.end());
        nb::list res;
        for (uint32_t id : sorted_bps) {
            res.append(id);
        }
        return res;
    }, "Devuelve la lista ordenada de IDs de nodos con puntos de interrupción activos");

    m.def("break_at", [](uint32_t node_id, const std::string& name) {
        visemu::nodes::NodeDebugger::instance().trigger_breakpoint(node_id, name);
        visemu::plugins::PluginManager::instance().req_pause = true;
        visemu::plugins::PluginManager::instance().set_paused(true);
    }, nb::arg("node_id"), nb::arg("name") = "", "Pausa el emulador al alcanzar un breakpoint visual");

    m.def("resume", []() {
        visemu::nodes::NodeDebugger::instance().resume_execution();
        visemu::plugins::PluginManager::instance().req_resume = true;
        visemu::plugins::PluginManager::instance().set_paused(false);
    }, "Reanuda la ejecución tras pausar en un breakpoint");

    m.def("step", []() {
        visemu::nodes::NodeDebugger::instance().request_step();
        visemu::plugins::PluginManager::instance().req_step_frame = true;
    }, "Solicita avanzar un paso de ejecución desde el depurador visual de nodos");

    m.def("is_paused", []() -> bool {
        return visemu::nodes::NodeDebugger::instance().is_paused_at_breakpoint();
    }, "Indica si la ejecución está congelada en un punto de interrupción");

    m.def("get_paused_node", []() -> nb::dict {
        auto& dbg = visemu::nodes::NodeDebugger::instance();
        nb::dict d;
        d["paused"] = dbg.is_paused_at_breakpoint();
        d["node_id"] = dbg.get_paused_node_id();
        d["name"] = dbg.get_paused_node_name();
        return d;
    }, "Devuelve información sobre el nodo donde se encuentra detenida la ejecución");

    m.def("set_pin_watched", [](uint32_t pin_id, bool watched) {
        visemu::nodes::NodeDebugger::instance().set_pin_watched(pin_id, watched);
    }, nb::arg("pin_id"), nb::arg("watched") = true, "Marca o desmarca un pin para observación en vivo");

    m.def("is_pin_watched", [](uint32_t pin_id) -> bool {
        return visemu::nodes::NodeDebugger::instance().is_pin_watched(pin_id);
    }, nb::arg("pin_id"), "Comprueba si un pin está marcado para observación en vivo");

    m.def("get_watched_pins", []() -> nb::list {
        const auto& pins = visemu::nodes::NodeDebugger::instance().get_watched_pins();
        std::vector<uint32_t> sorted_pins(pins.begin(), pins.end());
        std::sort(sorted_pins.begin(), sorted_pins.end());
        nb::list res;
        for (uint32_t id : sorted_pins) {
            res.append(id);
        }
        return res;
    }, "Devuelve la lista ordenada de IDs de pines observados");

    m.def("get_node_pulse", [](uint32_t node_id) -> float {
        return visemu::nodes::NodeDebugger::instance().get_node_pulse(node_id);
    }, nb::arg("node_id"), "Obtiene la intensidad actual del pulso luminoso de un nodo (0.0 a 0.5)");

    m.def("get_link_pulse", [](uint32_t link_id) -> float {
        return visemu::nodes::NodeDebugger::instance().get_link_pulse(link_id);
    }, nb::arg("link_id"), "Obtiene la intensidad actual del pulso luminoso de un enlace (0.0 a 0.6)");

    m.def("is_node_active", [](uint32_t node_id) -> bool {
        return visemu::nodes::NodeDebugger::instance().is_node_active(node_id);
    }, nb::arg("node_id"), "Indica si un nodo presenta pulso luminoso de ejecucion activo (> 0.01)");

    m.def("is_link_active", [](uint32_t link_id) -> bool {
        return visemu::nodes::NodeDebugger::instance().is_link_active(link_id);
    }, nb::arg("link_id"), "Indica si un cable visual presenta pulso luminoso de flujo activo (> 0.01)");

    m.def("toggle_pin_watched", [](uint32_t pin_id) {
        visemu::nodes::NodeDebugger::instance().toggle_pin_watched(pin_id);
    }, nb::arg("pin_id"), "Alterna el estado de observacion en vivo de un pin del grafo");

    m.def("update_timers", [](float delta_time) {
        if (delta_time < 0.0f || std::isnan(delta_time)) {
            throw std::invalid_argument("delta_time en update_timers no puede ser negativo");
        }
        visemu::nodes::NodeDebugger::instance().update_timers(delta_time);
    }, nb::arg("delta_time"), "Avanza el decaimiento temporal de los pulsos luminosos de nodos y enlaces");

    m.def("clear", []() {
        visemu::nodes::NodeDebugger::instance().clear();
    }, "Limpia todos los estados de telemetría, breakpoints y pines observados del depurador visual");
}

} // namespace visemu::plugins
