#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_cpu(nb::module_ m) {
auto get_regs_impl = []() {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;

        auto regs = core->get_cpu_registers();
        d["A"] = regs.a;
        d["F"] = regs.f;
        d["B"] = regs.b;
        d["C"] = regs.c;
        d["D"] = regs.d;
        d["E"] = regs.e;
        d["H"] = regs.h;
        d["L"] = regs.l;
        d["SP"] = regs.sp;
        d["PC"] = regs.pc;
        d["Z"] = regs.flag_z;
        d["N"] = regs.flag_n;
        d["H_FLAG"] = regs.flag_h;
        d["C_FLAG"] = regs.flag_c;
        d["flag_z"] = regs.flag_z;
        d["flag_n"] = regs.flag_n;
        d["flag_h"] = regs.flag_h;
        d["flag_c"] = regs.flag_c;
        d["HALTED"] = regs.halted;
        d["IME"] = regs.ime;
        return d;
    };

    m.def("get_cpu_registers", get_regs_impl, "Devuelve un diccionario con los registros y flags actuales de la CPU");

    m.def("get_cpu_register", [](const std::string& reg_name) -> uint16_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        auto regs = core->get_cpu_registers();
        std::string s = reg_name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::toupper(c)); });
        if (s == "A") return regs.a;
        if (s == "F") return regs.f;
        if (s == "B") return regs.b;
        if (s == "C") return regs.c;
        if (s == "D") return regs.d;
        if (s == "E") return regs.e;
        if (s == "H") return regs.h;
        if (s == "L") return regs.l;
        if (s == "SP") return regs.sp;
        if (s == "PC") return regs.pc;
        if (s == "AF") return (static_cast<uint16_t>(regs.a) << 8) | regs.f;
        if (s == "BC") return (static_cast<uint16_t>(regs.b) << 8) | regs.c;
        if (s == "DE") return (static_cast<uint16_t>(regs.d) << 8) | regs.e;
        if (s == "HL") return (static_cast<uint16_t>(regs.h) << 8) | regs.l;
        throw std::invalid_argument("Registro de CPU desconocido: '" + reg_name + "'");
    }, nb::arg("reg_name"), "Obtiene el valor actual de un registro de CPU por nombre");

    m.def("set_cpu_register", [](const std::string& reg_name, uint16_t value) {
        std::string s = reg_name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::toupper(c)); });
        if (s != "A" && s != "B" && s != "C" && s != "D" && s != "E" && s != "H" && s != "L" && s != "F" &&
            s != "PC" && s != "SP" && s != "AF" && s != "BC" && s != "DE" && s != "HL") {
            throw std::invalid_argument("Registro de CPU desconocido: '" + reg_name + "'");
        }
        if ((s == "A" || s == "B" || s == "C" || s == "D" || s == "E" || s == "H" || s == "L" || s == "F") && value > 0xFF) {
            throw std::out_of_range("El valor para el registro de 8 bits '" + reg_name + "' debe estar en el rango 0..255 (0x00..0xFF)");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            core->set_cpu_register(reg_name, value);
        }
    }, nb::arg("reg_name"), nb::arg("value"), "Modifica el valor de un registro de CPU (PC, SP, A, B, C, D, E, H, L)");

    m.def("disassemble", [](uint16_t address) -> std::string {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return "NOP";
        return core->disassemble(address);
    }, nb::arg("address"), "Desensambla la instruccion ubicada en la direccion especificada");

    m.def("disassemble_pc", []() -> std::string {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return "NOP";
        auto regs = core->get_cpu_registers();
        return core->disassemble(regs.pc);
    }, "Desensambla la instruccion actual apuntada por el contador de programa (PC)");

    m.def("get_cycle_count", []() -> uint64_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        return core->get_total_cycles();
    }, "Devuelve el total de ciclos T de CPU ejecutados");

    m.def("get_interrupts", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            auto [ie, if_val] = core->get_interrupts();
            d["IE"] = ie;
            d["IF"] = if_val;
        } else {
            d["IE"] = 0;
            d["IF"] = 0;
        }
        return d;
    }, "Devuelve el estado de los registros de interrupciones IE ($FFFF) e IF ($FF0F)");

    m.def("add_breakpoint", [](uint16_t address) {
        visemu::plugins::PluginManager::instance().add_breakpoint(address);
    }, nb::arg("address"), "Agrega un punto de interrupcion (breakpoint) en la direccion PC");

    m.def("remove_breakpoint", [](uint16_t address) {
        visemu::plugins::PluginManager::instance().remove_breakpoint(address);
    }, nb::arg("address"), "Elimina un punto de interrupcion (breakpoint)");

    m.def("clear_breakpoints", []() {
        visemu::plugins::PluginManager::instance().clear_breakpoints();
    }, "Elimina todos los puntos de interrupcion");

    m.def("get_breakpoints", []() -> nb::list {
        nb::list bps;
        for (uint16_t b : visemu::plugins::PluginManager::instance().get_breakpoints()) {
            bps.append(b);
        }
        return bps;
    }, "Devuelve una lista de las direcciones con breakpoints activos");

    m.def("get_cpu_state", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        auto r = core->get_cpu_registers();
        d["A"] = r.a;
        d["F"] = r.f;
        d["B"] = r.b;
        d["C"] = r.c;
        d["D"] = r.d;
        d["E"] = r.e;
        d["H"] = r.h;
        d["L"] = r.l;
        d["SP"] = r.sp;
        d["PC"] = r.pc;
        d["flag_z"] = (r.f & 0x80) != 0;
        d["flag_n"] = (r.f & 0x40) != 0;
        d["flag_h"] = (r.f & 0x20) != 0;
        d["flag_c"] = (r.f & 0x10) != 0;
        d["total_cycles"] = core->get_total_cycles();
        return d;
    }, "Devuelve un diccionario detallado con registros y banderas de la CPU SM83");

    m.def("set_cpu_registers", [](nb::kwargs kwargs) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        for (auto item : kwargs) {
            std::string reg = nb::cast<std::string>(item.first);
            uint16_t val = nb::cast<uint16_t>(item.second);
            std::string s = reg;
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::toupper(c)); });
            if (s != "A" && s != "B" && s != "C" && s != "D" && s != "E" && s != "H" && s != "L" && s != "F" &&
                s != "PC" && s != "SP" && s != "AF" && s != "BC" && s != "DE" && s != "HL") {
                throw std::invalid_argument("Registro de CPU desconocido en kwargs: '" + reg + "'");
            }
            if ((s == "A" || s == "B" || s == "C" || s == "D" || s == "E" || s == "H" || s == "L" || s == "F") && val > 0xFF) {
                throw std::out_of_range("El valor para el registro de 8 bits '" + reg + "' debe estar en el rango 0..255 (0x00..0xFF)");
            }
            core->set_cpu_register(reg, val);
        }
    }, "Modifica registros de CPU mediante argumentos clave (a=0xFF, pc=0x0150, etc.)");

    m.def("disassemble_range", [](uint16_t start_addr, int count) -> nb::list {
        if (count < 0) {
            throw std::invalid_argument("El numero de instrucciones debe ser mayor o igual a cero: " + std::to_string(count));
        }
        nb::list res;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return res;
        uint32_t addr = start_addr;
        for (int i = 0; i < count && addr <= 0xFFFF; ++i) {
            uint8_t len = 1;
            res.append(core->disassemble(static_cast<uint16_t>(addr), &len));
            addr += (len > 0 ? len : 1);
        }
        return res;
    }, nb::arg("start_addr"), nb::arg("count") = 5, "Desensambla N instrucciones consecutivas a partir de una direccion avanzando por la longitud real de cada instruccion");

    m.def("get_instruction_length", [](uint16_t address) -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 1;
        uint8_t len = 1;
        core->disassemble(address, &len);
        return len;
    }, nb::arg("address"), "Obtiene la longitud en bytes (1..3) de la instruccion ubicada en la direccion especificada");

    m.def("set_pc", [](uint16_t addr) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_cpu_register("PC", addr);
    }, nb::arg("address"), "Establece directamente el contador de programa (PC)");

    m.def("set_sp", [](uint16_t addr) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_cpu_register("SP", addr);
    }, nb::arg("address"), "Establece directamente el puntero de pila (SP)");

    m.def("set_cpu_flag", [](const std::string& flag, bool value) {
        char f = !flag.empty() ? static_cast<char>(std::tolower(static_cast<unsigned char>(flag[0]))) : ' ';
        if (f != 'z' && f != 'n' && f != 'h' && f != 'c') {
            throw nb::value_error("Bandera desconocida (se esperaba 'z', 'n', 'h' o 'c')");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_cpu_flag(flag, value);
    }, nb::arg("flag"), nb::arg("value"), "Modifica individualmente una bandera de la CPU ('z', 'n', 'h', 'c')");

    m.def("get_cpu_flag", [](const std::string& flag) -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        auto regs = core->get_cpu_registers();
        char f = !flag.empty() ? static_cast<char>(std::tolower(static_cast<unsigned char>(flag[0]))) : ' ';
        if (f == 'z') return regs.flag_z;
        if (f == 'n') return regs.flag_n;
        if (f == 'h') return regs.flag_h;
        if (f == 'c') return regs.flag_c;
        throw nb::value_error("Bandera desconocida (se esperaba 'z', 'n', 'h' o 'c')");
    }, nb::arg("flag"), "Devuelve el estado booleano de una bandera de la CPU ('z', 'n', 'h', 'c')");

    m.def("step_instruction", [](size_t count) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            for (size_t i = 0; i < count; ++i) core->step_instruction();
        }
    }, nb::arg("count") = 1, "Avanza la ejecucion de la CPU N instrucciones SM83");

    m.def("step_frame", [](size_t count) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            for (size_t i = 0; i < count; ++i) core->step_frame();
        }
    }, nb::arg("count") = 1, "Avanza la ejecucion N fotogramas completos de juego");

    m.def("get_call_stack", []() -> nb::list {
        nb::list stack;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return stack;
        auto regs = core->get_cpu_registers();
        uint16_t sp = regs.sp;
        int depth = 0;
        for (uint32_t addr = sp; addr + 1 <= 0xFFFE && depth < 16; addr += 2) {
            uint16_t ret_addr = static_cast<uint16_t>(core->read_byte(static_cast<uint16_t>(addr)) |
                                                      (core->read_byte(static_cast<uint16_t>(addr + 1)) << 8));
            if (ret_addr > 0x0000 && ret_addr < 0xFFFF) {
                std::string caller_info = "UNKNOWN";
                uint16_t call_site = 0;
                if (ret_addr >= 3) {
                    uint8_t op = core->read_byte(ret_addr - 3);
                    if (op == 0xCD || op == 0xC4 || op == 0xCC || op == 0xD4 || op == 0xDC) {
                        call_site = ret_addr - 3;
                        caller_info = core->disassemble(call_site);
                    }
                }
                if (caller_info == "UNKNOWN" && ret_addr >= 1) {
                    uint8_t op = core->read_byte(ret_addr - 1);
                    if ((op & 0xC7) == 0xC7) {
                        call_site = ret_addr - 1;
                        caller_info = core->disassemble(call_site);
                    }
                }
                nb::dict frame;
                frame["depth"] = depth++;
                frame["stack_pointer"] = addr;
                frame["return_address"] = ret_addr;
                frame["call_site"] = call_site;
                frame["instruction"] = caller_info;
                stack.append(frame);
            }
        }
        return stack;
    }, "Reconstruye la pila de llamadas (Call Stack) activa de la CPU");

    m.def("start_profiler", []() {
        visemu::plugins::PluginManager::instance().start_profiler();
    }, "Inicia el profiler de instrucciones SM83 para detectar puntos calientes (hotspots)");

    m.def("stop_profiler", []() {
        visemu::plugins::PluginManager::instance().stop_profiler();
    }, "Detiene el profiler de instrucciones");

    m.def("reset_profiler", []() {
        visemu::plugins::PluginManager::instance().reset_profiler();
    }, "Limpia las estadisticas acumuladas del profiler");

    m.def("is_profiler_active", []() -> bool {
        return visemu::plugins::PluginManager::instance().is_profiler_active();
    }, "Indica si el profiler de instrucciones SM83 se encuentra activo");

    m.def("get_profiler_hotspots", [](size_t top_n) -> nb::list {
        nb::list res;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        auto hotspots = visemu::plugins::PluginManager::instance().get_profiler_hotspots(top_n);
        for (const auto& [pc, hits] : hotspots) {
            nb::dict d;
            d["pc"] = pc;
            d["count"] = hits;
            d["disasm"] = core ? core->disassemble(pc) : "";
            res.append(d);
        }
        return res;
    }, nb::arg("top_n") = 10, "Devuelve las subrutinas e instrucciones mas ejecutadas por la CPU");

    m.def("trigger_interrupt", [](const std::string& name) -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        std::string s = name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        if (s == "vblank" || s == "v_blank" || s == "0") { core->request_interrupt(0); return true; }
        if (s == "stat" || s == "lcdc" || s == "1") { core->request_interrupt(1); return true; }
        if (s == "timer" || s == "tima" || s == "2") { core->request_interrupt(2); return true; }
        if (s == "serial" || s == "3") { core->request_interrupt(3); return true; }
        if (s == "joypad" || s == "4") { core->request_interrupt(4); return true; }
        throw nb::value_error("Interrupcion desconocida (se esperaba 'vblank', 'stat', 'timer', 'serial' o 'joypad')");
    }, nb::arg("name"), "Fuerza el disparo de una interrupcion de hardware ('vblank', 'stat', 'timer', 'serial', 'joypad')");

    m.def("add_symbol", [](uint16_t address, const std::string& name) {
        visemu::plugins::PluginManager::instance().add_symbol(address, name);
    }, nb::arg("address"), nb::arg("name"), "Registra una etiqueta o nombre de función para una dirección de memoria");

    m.def("load_symbols", [](nb::object symbols_or_path) -> bool {
        if (nb::isinstance<nb::str>(symbols_or_path)) {
            std::string path = nb::cast<std::string>(symbols_or_path);
            return visemu::plugins::PluginManager::instance().load_symbols_file(path);
        } else if (nb::isinstance<nb::dict>(symbols_or_path)) {
            auto d = nb::cast<nb::dict>(symbols_or_path);
            for (auto item : d) {
                uint16_t addr = nb::cast<uint16_t>(item.first);
                std::string name = nb::cast<std::string>(item.second);
                visemu::plugins::PluginManager::instance().add_symbol(addr, name);
            }
            return true;
        }
        return false;
    }, nb::arg("symbols_or_path"), "Carga simbolos desde un archivo (.sym de RGBDS/WLA) o diccionario {direccion: 'nombre'}");

    m.def("get_symbol", [](uint16_t address) -> std::string {
        return visemu::plugins::PluginManager::instance().get_symbol(address);
    }, nb::arg("address"), "Obtiene el nombre simbolico registrado para una direccion de memoria");

    m.def("get_symbol_address", [](const std::string& name) -> int32_t {
        return visemu::plugins::PluginManager::instance().get_symbol_address(name);
    }, nb::arg("name"), "Obtiene la direccion de memoria correspondiente a un simbolo (-1 si no existe)");

    m.def("clear_symbols", []() {
        visemu::plugins::PluginManager::instance().clear_symbols();
    }, "Elimina todos los simbolos registrados");

    m.def("get_all_symbols", []() -> nb::dict {
        nb::dict d;
        auto syms = visemu::plugins::PluginManager::instance().get_all_symbols();
        for (const auto& [addr, name] : syms) {
            d[nb::cast(addr)] = name;
        }
        return d;
    }, "Devuelve un diccionario con todos los simbolos registrados {direccion: nombre}");

    m.def("disassemble_symbolic", [](uint16_t address) -> std::string {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return "NOP";
        std::string dis = core->disassemble(address);
        std::string sym = visemu::plugins::PluginManager::instance().get_symbol(address);
        if (!sym.empty()) {
            return "<" + sym + "> " + dis;
        }
        return dis;
    }, nb::arg("address"), "Desensambla la instruccion en la direccion indicada resolviendo simbolos registrados");

    m.def("set_interrupt_enable", [](bool vblank, bool stat, bool timer, bool serial, bool joypad) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            uint8_t val = (vblank ? 0x01 : 0) | (stat ? 0x02 : 0) | (timer ? 0x04 : 0) | (serial ? 0x08 : 0) | (joypad ? 0x10 : 0);
            core->write_byte(0xFFFF, val);
        }
    }, nb::arg("vblank") = true, nb::arg("stat") = false, nb::arg("timer") = false, nb::arg("serial") = false, nb::arg("joypad") = false,
       "Configura el registro de habilitacion de interrupciones IE ($FFFF)");

    m.def("set_interrupt_flags", [](bool vblank, bool stat, bool timer, bool serial, bool joypad) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            uint8_t val = 0xE0 | (vblank ? 0x01 : 0) | (stat ? 0x02 : 0) | (timer ? 0x04 : 0) | (serial ? 0x08 : 0) | (joypad ? 0x10 : 0);
            core->write_byte(0xFF0F, val);
        }
    }, nb::arg("vblank") = false, nb::arg("stat") = false, nb::arg("timer") = false, nb::arg("serial") = false, nb::arg("joypad") = false,
       "Configura directamente las banderas de peticion de interrupcion IF ($FF0F)");

    m.def("has_breakpoint", [](uint16_t address) -> bool {
        return visemu::plugins::PluginManager::instance().check_breakpoint(address);
    }, nb::arg("address"), "Comprueba si existe un punto de interrupcion activo en la direccion PC indicada");

    m.def("read_stack", [](int count) -> nb::list {
        if (count <= 0 || count > 256) {
            throw std::invalid_argument("El numero de palabras a leer de la pila debe estar entre 1 y 256");
        }
        nb::list words;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return words;
        uint32_t sp = core->get_cpu_registers().sp;
        for (int i = 0; i < count && sp + 1 <= 0xFFFF; ++i, sp += 2) {
            words.append(core->read_word(static_cast<uint16_t>(sp)));
        }
        return words;
    }, nb::arg("count") = 8, "Lee N palabras de 16 bits desde la cima actual de la pila de hardware (SP)");

    m.def("push_stack", [](uint16_t value) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        uint16_t sp = static_cast<uint16_t>(core->get_cpu_registers().sp - 2);
        core->set_cpu_register("SP", sp);
        core->write_word(sp, value);
    }, nb::arg("value"), "Apila una palabra de 16 bits en la pila de hardware decrementando SP en 2 bytes");

    m.def("pop_stack", []() -> uint16_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        uint16_t sp = core->get_cpu_registers().sp;
        uint16_t val = core->read_word(sp);
        core->set_cpu_register("SP", static_cast<uint16_t>(sp + 2));
        return val;
    }, "Desapila y devuelve la palabra de 16 bits en la cima de la pila incrementando SP en 2 bytes");
}

} // namespace visemu::plugins
