#include "bindings_common.hpp"

namespace visemu::plugins {

static void check_range(uint16_t address, size_t count) {
    if (count > 0x10000u - address) {
        throw nb::index_error("El bloque de memoria excede el limite de 0xFFFF");
    }
}

void bind_memory(nb::module_ m) {
    m.def("read_byte", [](uint16_t address) -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0xFF;
        return core->read_byte(address);
    }, nb::arg("address"), "Lee un byte de cualquier direccion de memoria ($0000-$FFFF)");

    m.def("read_bit", [](uint16_t address, uint8_t bit) -> bool {
        if (bit > 7) {
            throw nb::index_error("El índice de bit debe estar en el rango [0, 7]");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        return (core->read_byte(address) & (1u << bit)) != 0;
    }, nb::arg("address"), nb::arg("bit"), "Lee el estado booleano de un bit (0..7) en una direccion de memoria");

    m.def("write_byte", [](uint16_t address, uint8_t value) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            core->write_byte(address, value);
        }
    }, nb::arg("address"), nb::arg("value"), "Escribe un byte en la memoria de la consola portátil");

    m.def("write_bit", [](uint16_t address, uint8_t bit, bool value) {
        if (bit > 7) {
            throw nb::index_error("El índice de bit debe estar en el rango [0, 7]");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        uint8_t current = core->read_byte(address);
        if (value) current |= (1u << bit);
        else current &= ~(1u << bit);
        core->write_byte(address, current);
    }, nb::arg("address"), nb::arg("bit"), nb::arg("value"), "Modifica un bit individual (0..7) en una direccion de memoria");

    m.def("get_vram", []() -> nb::bytes {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        auto vram = core->get_vram();
        return nb::bytes(reinterpret_cast<const char*>(vram.data()), vram.size());
    }, "Obtiene los 8 KB de VRAM como bytes");

    m.def("get_wram", []() -> nb::bytes {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        auto wram = core->get_wram();
        return nb::bytes(reinterpret_cast<const char*>(wram.data()), wram.size());
    }, "Obtiene los 8 KB de WRAM como bytes");

    m.def("get_hram", []() -> nb::bytes {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        auto hram = core->get_hram();
        return nb::bytes(reinterpret_cast<const char*>(hram.data()), hram.size());
    }, "Obtiene los 127 bytes de HRAM ($FF80-$FFFE)");

    m.def("get_oam", []() -> nb::bytes {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        auto oam = core->get_oam();
        return nb::bytes(reinterpret_cast<const char*>(oam.data()), oam.size());
    }, "Obtiene los 160 bytes de la tabla de atributos de sprites OAM ($FE00-$FE9F)");

    m.def("toggle_bit", [](uint16_t address, uint8_t bit) -> bool {
        if (bit > 7) {
            throw nb::index_error("El índice de bit debe estar en el rango [0, 7]");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        uint8_t current = core->read_byte(address);
        current ^= static_cast<uint8_t>(1u << bit);
        core->write_byte(address, current);
        return (current & (1u << bit)) != 0;
    }, nb::arg("address"), nb::arg("bit"), "Invierte un bit individual (0..7) en una direccion de memoria y devuelve su nuevo estado");

    m.def("read_word", [](uint16_t address) -> uint16_t {
        check_range(address, 2);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        return core->read_word(address);
    }, nb::arg("address"), "Lee una palabra de 16 bits (Little-Endian) del bus");

    m.def("write_word", [](uint16_t address, uint16_t value) {
        check_range(address, 2);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            core->write_word(address, value);
        }
    }, nb::arg("address"), nb::arg("value"), "Escribe una palabra de 16 bits (Little-Endian) en el bus");

    m.def("read_string", [](uint16_t address, size_t max_len) -> std::string {
        check_range(address, max_len);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return "";
        std::string str;
        for (size_t i = 0; i < max_len; ++i) {
            uint8_t c = core->read_byte(address + static_cast<uint16_t>(i));
            if (c == 0) break;
            if (c >= 32 && c <= 126) str += static_cast<char>(c);
            else str += '?';
        }
        return str;
    }, nb::arg("address"), nb::arg("max_len") = 32, "Lee una cadena de caracteres terminada en null de la memoria");

    m.def("write_string", [](uint16_t address, const std::string& text) {
        check_range(address, text.size() + 1);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        for (size_t i = 0; i < text.size(); ++i) {
            uint16_t a = address + static_cast<uint16_t>(i);
            uint8_t val = static_cast<uint8_t>(text[i]);
            if (core) core->write_byte(a, val);
        }
        uint16_t term_a = address + static_cast<uint16_t>(text.size());
        if (core) core->write_byte(term_a, 0);
    }, nb::arg("address"), nb::arg("text"), "Escribe una cadena de texto terminada en null en la memoria");

    m.def("read_int16", [](uint16_t address, bool signed_val) -> int32_t {
        check_range(address, 2);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        uint16_t val = core->read_word(address);
        return signed_val ? static_cast<int32_t>(static_cast<int16_t>(val)) : static_cast<int32_t>(val);
    }, nb::arg("address"), nb::arg("signed") = true, "Lee un entero de 16 bits de la memoria");

    m.def("write_int16", [](uint16_t address, int32_t value) {
        check_range(address, 2);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->write_word(address, static_cast<uint16_t>(static_cast<int16_t>(value)));
    }, nb::arg("address"), nb::arg("value"), "Escribe un entero de 16 bits en la memoria");

    m.def("read_int32", [](uint16_t address, bool signed_val) -> int64_t {
        check_range(address, 4);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        uint32_t b0 = core->read_byte(address);
        uint32_t b1 = core->read_byte(address + 1);
        uint32_t b2 = core->read_byte(address + 2);
        uint32_t b3 = core->read_byte(address + 3);
        uint32_t val = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
        return signed_val ? static_cast<int32_t>(val) : static_cast<int64_t>(val);
    }, nb::arg("address"), nb::arg("signed") = false, "Lee un entero de 32 bits de la memoria");

    m.def("write_int32", [](uint16_t address, uint32_t value) {
        check_range(address, 4);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        uint8_t b0 = static_cast<uint8_t>(value & 0xFF);
        uint8_t b1 = static_cast<uint8_t>((value >> 8) & 0xFF);
        uint8_t b2 = static_cast<uint8_t>((value >> 16) & 0xFF);
        uint8_t b3 = static_cast<uint8_t>((value >> 24) & 0xFF);
        if (core) {
            core->write_byte(address + 0, b0);
            core->write_byte(address + 1, b1);
            core->write_byte(address + 2, b2);
            core->write_byte(address + 3, b3);
        }
    }, nb::arg("address"), nb::arg("value"), "Escribe un entero de 32 bits en la memoria");

    m.def("get_memory_dump", []() -> nb::bytes {
        auto dump = visemu::plugins::PluginManager::instance().get_memory_dump();
        return nb::bytes(reinterpret_cast<const char*>(dump.data()), dump.size());
    }, "Vuelca la totalidad de los 64 KB de espacio direccionable de la consola portátil como bytes");

    m.def("read_bytes", [](uint16_t addr, size_t count) -> nb::bytes {
        check_range(addr, count);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        std::vector<char> buf(count);
        for (size_t i = 0; i < count; ++i) {
            buf[i] = static_cast<char>(core->read_byte(static_cast<uint16_t>(addr + i)));
        }
        return nb::bytes(buf.data(), buf.size());
    }, nb::arg("address"), nb::arg("count"), "Lee un bloque secuencial de N bytes de la memoria");

    m.def("write_bytes", [](uint16_t addr, nb::bytes data) {
        check_range(addr, data.size());
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        const char* ptr = data.c_str();
        for (size_t i = 0; i < data.size(); ++i) {
            uint16_t a = static_cast<uint16_t>(addr + i);
            uint8_t val = static_cast<uint8_t>(ptr[i]);
            if (core) core->write_byte(a, val);
        }
    }, nb::arg("address"), nb::arg("data"), "Escribe un bloque secuencial de bytes en la memoria");

    m.def("get_memory_map_info", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        d["ROM0"] = "0x0000 - 0x3FFF (Banco 0)";
        char romx_buf[64], sram_buf[64];
        snprintf(romx_buf, sizeof(romx_buf), "0x4000 - 0x7FFF (Banco %u / %zu)",
                 core ? core->get_current_rom_bank() : 1,
                 core ? core->get_rom_bank_count() : 1);
        snprintf(sram_buf, sizeof(sram_buf), "0xA000 - 0xBFFF (Banco %u / %zu)",
                 core ? core->get_current_ram_bank() : 0,
                 core ? core->get_ram_bank_count() : 0);
        d["ROMX"] = std::string(romx_buf);
        d["VRAM"] = "0x8000 - 0x9FFF (8 KiB Video RAM)";
        d["SRAM"] = std::string(sram_buf);
        d["WRAM0"] = "0xC000 - 0xCFFF (4 KiB Work RAM Fijo)";
        d["WRAMX"] = "0xD000 - 0xDFFF (4 KiB Work RAM)";
        d["ECHO"] = "0xE000 - 0xFDFF (Espejo de WRAM)";
        d["OAM"] = "0xFE00 - 0xFE9F (160 B Atributos Sprites)";
        d["IO"] = "0xFF00 - 0xFF7F (Registros de Hardware I/O)";
        d["HRAM"] = "0xFF80 - 0xFFFE (127 B High RAM)";
        d["IE"] = "0xFFFF (Interrupt Enable Register)";
        return d;
    }, "Devuelve la descripcion de las regiones de memoria y bancos activos del mapa consola portátil");

    m.def("add_write_watchpoint", [](uint16_t address, nb::callable callback) {
        visemu::plugins::PluginManager::instance().add_watchpoint(
            address, false, true,
            [callback](uint16_t addr, bool is_write, uint8_t val, uint16_t pc) {
                callback(addr, is_write, val, pc);
            }
        );
    }, nb::arg("address"), nb::arg("callback"), "Invoca callback(address, is_write, value, pc) tras una escritura en la direccion indicada");

    m.def("add_watchpoint", [](uint16_t address, bool on_read, bool on_write, nb::object callback) {
        std::function<void(uint16_t, bool, uint8_t, uint16_t)> cb = nullptr;
        if (!callback.is_none()) {
            nb::callable fn = nb::cast<nb::callable>(callback);
            cb = [fn](uint16_t addr, bool is_write, uint8_t val, uint16_t pc) {
                fn(addr, is_write, val, pc);
            };
        }
        visemu::plugins::PluginManager::instance().add_watchpoint(address, on_read, on_write, cb);
    }, nb::arg("address"), nb::arg("on_read") = true, nb::arg("on_write") = true, nb::arg("callback") = nb::none(),
       "Supervisa lecturas o escrituras en una direccion de memoria");

    m.def("remove_watchpoint", [](uint16_t address) {
        visemu::plugins::PluginManager::instance().remove_watchpoint(address);
    }, nb::arg("address"), "Elimina un watchpoint activo");

    m.def("clear_watchpoints", []() {
        visemu::plugins::PluginManager::instance().clear_watchpoints();
    }, "Elimina todos los watchpoints activos");

    m.def("get_watchpoint_hits", []() -> nb::list {
        auto hits = visemu::plugins::PluginManager::instance().get_watchpoint_hits();
        nb::list res;
        for (const auto& h : hits) {
            nb::dict d;
            d["address"] = h.address;
            d["is_write"] = h.is_write;
            d["value"] = h.value;
            d["pc"] = h.pc;
            res.append(d);
        }
        return res;
    }, "Devuelve y vacia la lista de accesos detectados a direcciones observadas");

    m.def("fill_memory", [](uint16_t address, size_t length, uint8_t value) {
        check_range(address, length);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        for (size_t i = 0; i < length; ++i) {
            core->write_byte(static_cast<uint16_t>(address + i), value);
        }
    }, nb::arg("address"), nb::arg("length"), nb::arg("value"),
       "Rellena un rango contiguo de memoria con un valor byte constante");

    m.def("copy_memory", [](uint16_t src_address, uint16_t dst_address, size_t length) {
        check_range(src_address, length);
        check_range(dst_address, length);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core || length == 0) return;
        std::vector<uint8_t> temp(length);
        for (size_t i = 0; i < length; ++i) {
            temp[i] = core->read_byte(static_cast<uint16_t>(src_address + i));
        }
        for (size_t i = 0; i < length; ++i) {
            core->write_byte(static_cast<uint16_t>(dst_address + i), temp[i]);
        }
    }, nb::arg("src_address"), nb::arg("dst_address"), nb::arg("length"),
       "Copia un bloque de bytes entre dos regiones de memoria de forma segura ante solapamientos");

    m.def("find_pattern", [](nb::bytes pattern, uint16_t start_address, uint16_t end_address) -> nb::list {
        if (pattern.size() == 0) {
            throw std::invalid_argument("El patron de busqueda no puede estar vacio");
        }
        if (start_address > end_address) {
            throw std::invalid_argument("start_address no puede ser mayor que end_address");
        }
        nb::list matches;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return matches;
        size_t pat_len = pattern.size();
        size_t range_len = static_cast<size_t>(end_address) - static_cast<size_t>(start_address) + 1;
        if (pat_len > range_len) return matches;

        const auto* pat_ptr = reinterpret_cast<const uint8_t*>(pattern.c_str());
        size_t last_start = static_cast<size_t>(end_address) - pat_len + 1;
        for (size_t addr = start_address; addr <= last_start; ++addr) {
            bool found = true;
            for (size_t j = 0; j < pat_len; ++j) {
                if (core->read_byte(static_cast<uint16_t>(addr + j)) != pat_ptr[j]) {
                    found = false;
                    break;
                }
            }
            if (found) {
                matches.append(static_cast<uint16_t>(addr));
            }
        }
        return matches;
    }, nb::arg("pattern"), nb::arg("start_address") = 0x0000, nb::arg("end_address") = 0xFFFF,
       "Busca una secuencia exacta de bytes en el rango de memoria indicado y devuelve las direcciones coincidentes");

    m.def("compute_crc32", [](uint16_t start_address, uint16_t end_address) -> uint32_t {
        if (start_address > end_address) {
            throw std::invalid_argument("start_address no puede ser mayor que end_address");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        uint32_t crc = 0xFFFFFFFFu;
        for (uint32_t addr = start_address; addr <= end_address; ++addr) {
            uint8_t byte = core->read_byte(static_cast<uint16_t>(addr));
            crc ^= static_cast<uint32_t>(byte);
            for (int bit = 0; bit < 8; ++bit) {
                uint32_t mask = (crc & 1u) ? 0xFFFFFFFFu : 0u;
                crc = (crc >> 1) ^ (0xEDB88320u & mask);
            }
        }
        return ~crc;
    }, nb::arg("start_address") = 0x0000, nb::arg("end_address") = 0xFFFF,
       "Calcula la suma de verificacion CRC32 (IEEE 802.3) sobre el rango de memoria especificado");

    m.def("xor_memory", [](uint16_t address, size_t length, uint8_t key) {
        check_range(address, length);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        for (size_t i = 0; i < length; ++i) {
            uint16_t a = static_cast<uint16_t>(address + i);
            core->write_byte(a, static_cast<uint8_t>(core->read_byte(a) ^ key));
        }
    }, nb::arg("address"), nb::arg("length"), nb::arg("key"),
       "Aplica una operacion logica XOR byte a byte sobre un rango contiguo de memoria");

    m.def("read_bcd", [](uint16_t address, size_t byte_count, bool big_endian) -> uint32_t {
        if (byte_count == 0 || byte_count > 4) {
            throw std::invalid_argument("byte_count en read_bcd debe estar entre 1 y 4 bytes");
        }
        check_range(address, byte_count);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return 0;
        uint32_t result = 0;
        for (size_t i = 0; i < byte_count; ++i) {
            size_t offset = big_endian ? i : (byte_count - 1 - i);
            uint8_t b = core->read_byte(static_cast<uint16_t>(address + offset));
            uint8_t hi = (b >> 4) & 0x0F;
            uint8_t lo = b & 0x0F;
            result = result * 100u + static_cast<uint32_t>(hi * 10u + lo);
        }
        return result;
    }, nb::arg("address"), nb::arg("byte_count") = 1, nb::arg("big_endian") = true,
       "Lee un valor numerico codificado en decimal binario (BCD) de 1 a 4 bytes");

    m.def("write_bcd", [](uint16_t address, uint32_t value, size_t byte_count, bool big_endian) {
        if (byte_count == 0 || byte_count > 4) {
            throw std::invalid_argument("byte_count en write_bcd debe estar entre 1 y 4 bytes");
        }
        check_range(address, byte_count);
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        uint32_t rem = value;
        for (size_t i = 0; i < byte_count; ++i) {
            uint32_t two_digits = rem % 100u;
            rem /= 100u;
            uint8_t bcd = static_cast<uint8_t>(((two_digits / 10u) << 4) | (two_digits % 10u));
            size_t offset = big_endian ? (byte_count - 1 - i) : i;
            core->write_byte(static_cast<uint16_t>(address + offset), bcd);
        }
    }, nb::arg("address"), nb::arg("value"), nb::arg("byte_count") = 1, nb::arg("big_endian") = true,
       "Escribe un entero positivo en formato decimal binario (BCD) de 1 a 4 bytes en memoria");
}

} // namespace visemu::plugins
