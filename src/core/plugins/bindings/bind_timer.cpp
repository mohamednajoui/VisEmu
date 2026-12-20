#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_timer(nb::module_ m) {
    m.def("get_timer_state", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        uint8_t div  = core->read_byte(0xFF04);
        uint8_t tima = core->read_byte(0xFF05);
        uint8_t tma  = core->read_byte(0xFF06);
        uint8_t tac  = core->read_byte(0xFF07);
        d["DIV"] = div;
        d["TIMA"] = tima;
        d["TMA"] = tma;
        d["TAC"] = tac;
        d["div"] = div;
        d["tima"] = tima;
        d["tma"] = tma;
        d["tac"] = tac;
        d["timer_enabled"] = (tac & 0x04) != 0;
        d["enabled"] = (tac & 0x04) != 0;
        uint32_t freqs[] = { 4096, 262144, 65536, 16384 };
        d["clock_freq_hz"] = freqs[tac & 0x03];
        d["freq_hz"] = freqs[tac & 0x03];
        return d;
    }, "Devuelve el estado de los registros del temporizador de hardware ($FF04-$FF07)");

    m.def("set_timer_state", [](std::optional<uint8_t> div, std::optional<uint8_t> tima, std::optional<uint8_t> tma, std::optional<uint8_t> tac) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            if (div.has_value())  core->write_byte(0xFF04, div.value());
            if (tima.has_value()) core->write_byte(0xFF05, tima.value());
            if (tma.has_value())  core->write_byte(0xFF06, tma.value());
            if (tac.has_value())  core->write_byte(0xFF07, tac.value());
        }
    }, nb::arg("div") = nb::none(), nb::arg("tima") = nb::none(), nb::arg("tma") = nb::none(), nb::arg("tac") = nb::none(),
       "Modifica los registros del temporizador de hardware");

    m.def("set_timer_counter", [](uint8_t tima) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->write_byte(0xFF05, tima);
    }, nb::arg("tima"), "Modifica el valor actual del contador del temporizador TIMA ($FF05)");

    m.def("set_timer_modulo", [](uint8_t tma) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->write_byte(0xFF06, tma);
    }, nb::arg("tma"), "Modifica el valor de recarga del temporizador TMA ($FF06)");

    m.def("set_timer_control", [](uint8_t tac) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->write_byte(0xFF07, tac);
    }, nb::arg("tac"), "Modifica el registro de control del temporizador TAC ($FF07)");

    m.def("reset_divider", []() {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->write_byte(0xFF04, 0);
    }, "Reinicia el registro divisor DIV ($FF04) a cero");

    m.def("get_div", []() -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->read_byte(0xFF04) : 0;
    }, "Obtiene el registro divisor DIV ($FF04)");

    m.def("get_tima", []() -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->read_byte(0xFF05) : 0;
    }, "Obtiene el contador del temporizador TIMA ($FF05)");

    m.def("get_tma", []() -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->read_byte(0xFF06) : 0;
    }, "Obtiene el registro de recarga del temporizador TMA ($FF06)");

    m.def("get_tac", []() -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->read_byte(0xFF07) : 0;
    }, "Obtiene el registro de control del temporizador TAC ($FF07)");

    m.def("is_timer_enabled", []() -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        return (core->read_byte(0xFF07) & 0x04) != 0;
    }, "Comprueba si el temporizador de hardware TIMA está habilitado (bit 2 de TAC)");

    m.def("set_timer_enabled", [](bool enabled) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        uint8_t tac = core->read_byte(0xFF07);
        if (enabled) tac |= 0x04;
        else tac &= static_cast<uint8_t>(~0x04);
        core->write_byte(0xFF07, tac);
    }, nb::arg("enabled"), "Habilita o deshabilita el temporizador de hardware TIMA preservando su frecuencia");

    m.def("get_clock_frequency", []() -> uint32_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 4096;
        uint8_t tac = core->read_byte(0xFF07);
        constexpr uint32_t freqs[] = { 4096, 262144, 65536, 16384 };
        return freqs[tac & 0x03];
    }, "Devuelve la frecuencia actual del reloj del temporizador en Hz (4096, 16384, 65536 o 262144)");

    m.def("set_clock_frequency", [](uint32_t freq_hz) {
        uint8_t clock_bits = 0;
        if (freq_hz == 4096) clock_bits = 0x00;
        else if (freq_hz == 262144) clock_bits = 0x01;
        else if (freq_hz == 65536) clock_bits = 0x02;
        else if (freq_hz == 16384) clock_bits = 0x03;
        else {
            throw std::invalid_argument("Frecuencia TAC inválida: " + std::to_string(freq_hz) +
                                        ". Valores soportados: 4096, 16384, 65536, 262144 Hz");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        uint8_t tac = core->read_byte(0xFF07);
        tac = static_cast<uint8_t>((tac & ~0x03) | clock_bits);
        core->write_byte(0xFF07, tac);
    }, nb::arg("freq_hz"), "Configura la frecuencia del reloj del temporizador en Hz (4096, 16384, 65536, 262144)");

    m.def("get_cycles_per_tick", []() -> uint32_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 1024;
        uint8_t tac = core->read_byte(0xFF07);
        constexpr uint32_t cycles[] = { 1024, 16, 64, 256 };
        return cycles[tac & 0x03];
    }, "Devuelve el numero de T-cycles de CPU necesarios para incrementar TIMA en 1 segun TAC ($FF07)");

    m.def("get_ticks_to_overflow", []() -> uint32_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 256;
        uint8_t tima = core->read_byte(0xFF05);
        return 256u - static_cast<uint32_t>(tima);
    }, "Devuelve cuantos incrementos de TIMA restan hasta el proximo desbordamiento e interrupcion Timer");

    m.def("get_cycles_to_overflow", []() -> uint32_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 262144;
        uint8_t tima = core->read_byte(0xFF05);
        uint8_t tac = core->read_byte(0xFF07);
        constexpr uint32_t cycles[] = { 1024, 16, 64, 256 };
        return (256u - static_cast<uint32_t>(tima)) * cycles[tac & 0x03];
    }, "Calcula el numero de T-cycles de CPU restantes hasta que TIMA desborde con la frecuencia actual");

    m.def("get_overflow_period_ms", []() -> double {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return (256.0 * 1024.0) / 4194.304;
        uint8_t tma = core->read_byte(0xFF06);
        uint8_t tac = core->read_byte(0xFF07);
        constexpr uint32_t cycles[] = { 1024, 16, 64, 256 };
        uint32_t total_cycles = (256u - static_cast<uint32_t>(tma)) * cycles[tac & 0x03];
        return static_cast<double>(total_cycles) / 4194.304;
    }, "Calcula el periodo exacto en milisegundos entre desbordamientos de TIMA segun TMA ($FF06) y TAC ($FF07)");
}

} // namespace visemu::plugins
