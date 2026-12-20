#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_cartridge(nb::module_ m) {
m.def("get_cartridge_title", []() -> std::string {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return "";
        return core->get_cartridge_title();
    }, "Devuelve el titulo de la ROM cargada actualmente");

    m.def("get_cartridge_info", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        d["title"] = core->get_cartridge_title();
        d["type"] = core->get_cartridge_type_name();
        d["rom_size"] = core->get_rom_size();
        d["ram_size"] = core->get_ram_size();
        return d;
    }, "Devuelve un diccionario con metadatos completos del cartucho cargado");

    m.def("get_rom_data", [](size_t offset, size_t length) -> nb::bytes {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        auto rom = core->get_rom_data();
        if (offset >= rom.size()) return nb::bytes("", 0);
        size_t len = (length == 0) ? (rom.size() - offset) : std::min(length, rom.size() - offset);
        return nb::bytes(reinterpret_cast<const char*>(rom.data() + offset), len);
    }, nb::arg("offset") = 0, nb::arg("length") = 0, "Obtiene un segmento o la totalidad de los datos de la ROM");

    m.def("dump_rom", [](const std::string& filepath) -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        auto rom = core->get_rom_data();
        if (rom.empty()) return false;
        std::ofstream out(filepath, std::ios::binary);
        if (!out.is_open()) return false;
        out.write(reinterpret_cast<const char*>(rom.data()), rom.size());
        return true;
    }, nb::arg("filepath"), "Guarda la ROM actual en disco");

    m.def("get_rom_bank", []() -> uint16_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->get_current_rom_bank() : 1;
    }, "Devuelve el indice del banco de ROM activo actualmente");

    m.def("get_ram_bank", []() -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->get_current_ram_bank() : 0;
    }, "Devuelve el indice del banco de RAM de cartucho activo actualmente");

    m.def("set_rom_bank", [](uint16_t bank) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            size_t max_banks = core->get_rom_bank_count();
            if (bank >= max_banks) {
                throw std::out_of_range("Indice de banco de ROM fuera de rango: " + std::to_string(bank) +
                                        " (max permitido: " + std::to_string(max_banks > 0 ? max_banks - 1 : 0) + ")");
            }
            core->set_rom_bank(bank);
        }
    }, nb::arg("bank"), "Cambia manualmente el banco de ROM activo ($4000-$7FFF)");

    m.def("set_ram_bank", [](uint8_t bank) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            size_t max_banks = core->get_ram_bank_count();
            size_t allowed_banks = (max_banks == 0) ? 1 : max_banks;
            if (bank >= allowed_banks) {
                throw std::out_of_range("Indice de banco de RAM fuera de rango: " + std::to_string(bank) +
                                        " (max permitido: " + std::to_string(allowed_banks - 1) + ")");
            }
            core->set_ram_bank(bank);
        }
    }, nb::arg("bank"), "Cambia manualmente el banco de RAM de cartucho activo ($A000-$BFFF)");

    m.def("get_rom_bank_count", []() -> size_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->get_rom_bank_count() : 1;
    }, "Devuelve el numero total de bancos de 16KB que contiene la ROM");

    m.def("get_ram_bank_count", []() -> size_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->get_ram_bank_count() : 0;
    }, "Devuelve el numero total de bancos de RAM del cartucho");

    m.def("get_rtc", []() -> nb::dict {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        nb::dict d;
        if (core) {
            auto r = core->get_rtc_data();
            d["seconds"] = r.seconds;
            d["minutes"] = r.minutes;
            d["hours"] = r.hours;
            d["day_low"] = r.day_low;
            d["day_high"] = r.day_high;
            d["days"] = static_cast<int>(r.day_low) | (static_cast<int>(r.day_high & 1) << 8);
        }
        return d;
    }, "Obtiene los registros del reloj en tiempo real (RTC) del cartucho MBC3 (segundos, minutos, horas, dias)");

    m.def("set_rtc", [](uint8_t seconds, uint8_t minutes, uint8_t hours, uint16_t days) {
        if (seconds >= 60) throw std::out_of_range("Segundos RTC fuera de rango [0, 59]: " + std::to_string(seconds));
        if (minutes >= 60) throw std::out_of_range("Minutos RTC fuera de rango [0, 59]: " + std::to_string(minutes));
        if (hours >= 24) throw std::out_of_range("Horas RTC fuera de rango [0, 23]: " + std::to_string(hours));
        if (days >= 512) throw std::out_of_range("Dias RTC fuera de rango [0, 511]: " + std::to_string(days));
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            tremu::core::IEmulatorCore::RtcData r;
            r.seconds = seconds;
            r.minutes = minutes;
            r.hours = hours;
            r.day_low = static_cast<uint8_t>(days & 0xFF);
            r.day_high = static_cast<uint8_t>((days >> 8) & 0x01);
            core->set_rtc_data(r);
        }
    }, nb::arg("seconds"), nb::arg("minutes"), nb::arg("hours"), nb::arg("days") = 0,
       "Modifica los datos del reloj en tiempo real (RTC) de la consola portátil (ej: adelantar la hora en un juego)");

    m.def("dump_sram", [](const std::string& filepath) -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->dump_sram_to_file(filepath) : false;
    }, nb::arg("filepath"), "Guarda la partida guardada (SRAM / Save Game) en un archivo .sav");

    m.def("load_sram", [](const std::string& filepath) -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->load_sram_from_file(filepath) : false;
    }, nb::arg("filepath"), "Carga una partida guardada (.sav) directamente en la memoria SRAM del juego");

    m.def("get_sram", []() -> nb::bytes {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        auto ram = core->get_cartridge_ram();
        return nb::bytes(reinterpret_cast<const char*>(ram.data()), ram.size());
    }, "Obtiene los bytes completos de la memoria SRAM de guardado");

    m.def("set_sram", [](nb::bytes data) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        std::span<const uint8_t> s(reinterpret_cast<const uint8_t*>(data.c_str()), data.size());
        core->set_cartridge_ram(s);
    }, nb::arg("data"), "Sobrescribe la memoria SRAM del cartucho");

    m.def("get_cartridge_header", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        auto rom = core->get_rom_data();
        if (rom.size() < 0x0150) return d;

        std::string title;
        for (size_t i = 0x0134; i <= 0x0143; ++i) {
            if (rom[i] == 0) break;
            title += static_cast<char>(rom[i]);
        }
        d["title"] = title;
        d["cgb_flag"] = rom[0x0143];
        d["sgb_flag"] = rom[0x0146];
        d["cartridge_type"] = rom[0x0147];
        d["cartridge_type_name"] = core->get_cartridge_type_name();
        d["rom_size_code"] = rom[0x0148];
        d["rom_size_bytes"] = core->get_rom_size();
        d["ram_size_code"] = rom[0x0149];
        d["ram_size_bytes"] = core->get_ram_size();
        d["destination_code"] = rom[0x014A];
        d["old_licensee_code"] = rom[0x014B];
        d["mask_rom_version"] = rom[0x014C];
        d["header_checksum"] = rom[0x014D];

        uint8_t chk = 0;
        for (uint16_t a = 0x0134; a <= 0x014C; ++a) {
            chk = chk - rom[a] - 1;
        }
        d["valid_checksum"] = (chk == rom[0x014D]);
        return d;
    }, "Devuelve un diccionario detallado con toda la cabecera oficial del cartucho ROM insertado");

    m.def("has_cartridge", []() -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        return core ? core->has_cartridge() : false;
    }, "Indica si hay un cartucho ROM cargado actualmente en el emulador");

    m.def("has_battery", []() -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        auto rom = core->get_rom_data();
        if (rom.size() <= 0x0147) return false;
        uint8_t type = rom[0x0147];
        return (type == 0x03 || type == 0x06 || type == 0x09 || type == 0x0D ||
                type == 0x0F || type == 0x10 || type == 0x13 || type == 0x1B ||
                type == 0x1E || type == 0x22 || type == 0xFF);
    }, "Comprueba si el cartucho cargado dispone de bateria para guardado persistente");

    m.def("verify_rom_checksums", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        auto rom = core->get_rom_data();
        if (rom.size() < 0x0150) return d;

        uint8_t hdr_calc = 0;
        for (size_t a = 0x0134; a <= 0x014C; ++a) {
            hdr_calc = static_cast<uint8_t>(hdr_calc - rom[a] - 1);
        }
        uint8_t hdr_expected = rom[0x014D];

        uint16_t glob_calc = 0;
        for (size_t i = 0; i < rom.size(); ++i) {
            if (i == 0x014E || i == 0x014F) continue;
            glob_calc = static_cast<uint16_t>(glob_calc + rom[i]);
        }
        uint16_t glob_expected = static_cast<uint16_t>((static_cast<uint16_t>(rom[0x014E]) << 8) | rom[0x014F]);

        d["header_checksum"] = hdr_calc;
        d["expected_header_checksum"] = hdr_expected;
        d["header_valid"] = (hdr_calc == hdr_expected);
        d["global_checksum"] = glob_calc;
        d["expected_global_checksum"] = glob_expected;
        d["global_valid"] = (glob_calc == glob_expected);
        return d;
    }, "Calcula y verifica los checksums de cabecera ($014D) y global ($014E-$014F) de la ROM cargada");

    m.def("clear_sram", [](uint8_t fill_value) -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        auto ram = core->get_cartridge_ram();
        if (ram.empty()) return false;
        std::vector<uint8_t> cleared(ram.size(), fill_value);
        core->set_cartridge_ram(cleared);
        return true;
    }, nb::arg("fill_value") = 0xFF, "Inicializa o formatea toda la memoria SRAM del cartucho con el byte indicado");

    m.def("read_rom_byte", [](size_t offset) -> uint8_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) throw std::runtime_error("No hay nucleo activo");
        auto rom = core->get_rom_data();
        if (offset >= rom.size()) {
            throw std::out_of_range("Offset de ROM fuera de rango: " + std::to_string(offset));
        }
        return rom[offset];
    }, nb::arg("offset"), "Lee un byte directamente del buffer lineal completo de la ROM en el offset especificado");

    m.def("read_rom_word", [](size_t offset) -> uint16_t {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) throw std::runtime_error("No hay nucleo activo");
        auto rom = core->get_rom_data();
        if (offset >= rom.size() || rom.size() - offset < 2) {
            throw std::out_of_range("Offset de ROM de 16 bits fuera de rango: " + std::to_string(offset));
        }
        return static_cast<uint16_t>(rom[offset] | (static_cast<uint16_t>(rom[offset + 1]) << 8));
    }, nb::arg("offset"), "Lee una palabra de 16 bits (Little-Endian) directamente del buffer lineal de la ROM");

    m.def("search_rom", [](nb::bytes pattern) -> nb::list {
        if (pattern.size() == 0) {
            throw std::invalid_argument("El patron de busqueda en ROM no puede estar vacio");
        }
        nb::list res;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return res;
        auto rom = core->get_rom_data();
        const auto* pat = reinterpret_cast<const uint8_t*>(pattern.c_str());
        size_t pat_len = pattern.size();
        if (pat_len > rom.size()) return res;
        for (size_t i = 0; i + pat_len <= rom.size(); ++i) {
            bool match = true;
            for (size_t j = 0; j < pat_len; ++j) {
                if (rom[i + j] != pat[j]) {
                    match = false;
                    break;
                }
            }
            if (match) {
                res.append(i);
            }
        }
        return res;
    }, nb::arg("pattern"), "Busca una secuencia exacta de bytes a lo largo de todos los bancos de la ROM y devuelve sus offsets lineales");

    m.def("resolve_rom_offset", [](size_t offset) -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        size_t rom_size = core ? core->get_rom_size() : 0;
        size_t bank = offset / 0x4000;
        uint16_t addr = (offset < 0x4000)
            ? static_cast<uint16_t>(offset)
            : static_cast<uint16_t>(0x4000 + (offset & 0x3FFF));
        d["offset"] = offset;
        d["bank"] = bank;
        d["address"] = addr;
        d["in_bounds"] = (offset < rom_size);
        return d;
    }, nb::arg("offset"), "Convierte un offset lineal de archivo ROM en su par (banco de 16KB, direccion CPU $0000-$7FFF)");
}

} // namespace visemu::plugins
