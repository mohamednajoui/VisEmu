#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_cheats(nb::module_ m) {
m.def("freeze_memory", [](uint16_t address, uint8_t value) {
        if (address < 0x8000) {
            throw std::invalid_argument("No se puede congelar memoria ROM (< 0x8000). Para ROM utilice Game Genie.");
        }
        visemu::plugins::PluginManager::instance().freeze_memory(address, value);
    }, nb::arg("address"), nb::arg("value"), "Fija un valor en memoria en cada cuadro (vidas infinitas, municion, etc.)");

    m.def("unfreeze_memory", [](uint16_t address) {
        visemu::plugins::PluginManager::instance().unfreeze_memory(address);
    }, nb::arg("address"), "Libera una direccion de memoria congelada");

    m.def("is_memory_frozen", [](uint16_t address) -> bool {
        const auto& list = visemu::plugins::PluginManager::instance().get_frozen_memory();
        return std::any_of(list.begin(), list.end(), [address](const auto& item) {
            return item.first == address;
        });
    }, nb::arg("address"), "Comprueba si una direccion de memoria esta congelada");

    m.def("get_frozen_memory", []() -> nb::dict {
        nb::dict d;
        auto list = visemu::plugins::PluginManager::instance().get_frozen_memory();
        for (const auto& item : list) {
            d[nb::cast(item.first)] = item.second;
        }
        return d;
    }, "Obtiene un diccionario con todas las direcciones de memoria congeladas");

    m.def("search_memory", [](uint16_t value, const std::string& region, bool is_16bit) -> nb::list {
        nb::list results;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return results;

        std::string reg = region;
        std::transform(reg.begin(), reg.end(), reg.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });

        uint16_t start_addr = 0xC000;
        uint16_t end_addr = 0xDFFF;
        if (reg == "wram") {
            start_addr = 0xC000;
            end_addr = 0xDFFF;
        } else if (reg == "hram") {
            start_addr = 0xFF80;
            end_addr = 0xFFFE;
        } else if (reg == "all" || reg == "ram") {
            start_addr = 0xC000;
            end_addr = 0xFFFF;
        } else {
            throw std::invalid_argument("Region de memoria desconocida: '" + region + "'. Opciones validas: 'wram', 'hram', 'all', 'ram'");
        }

        for (uint32_t addr = start_addr; addr <= end_addr; ++addr) {
            if (is_16bit) {
                if (addr < end_addr) {
                    uint16_t val = core->read_word(static_cast<uint16_t>(addr));
                    if (val == value) {
                        results.append(addr);
                    }
                }
            } else {
                uint8_t val = core->read_byte(static_cast<uint16_t>(addr));
                if (val == static_cast<uint8_t>(value & 0xFF)) {
                    results.append(addr);
                }
            }
        }
        return results;
    }, nb::arg("value"), nb::arg("region") = "wram", nb::arg("is_16bit") = false,
       "Busca un valor de 8 o 16 bits en la memoria ('wram', 'hram', 'all') y devuelve las direcciones coincidentes");

    m.def("memory_snapshot", []() {
        visemu::plugins::PluginManager::instance().take_memory_snapshot();
    }, "Guarda una instantanea de la memoria como referencia para comparaciones diferenciales");

    m.def("memory_diff", [](const std::string& comparator, int value, int delta) -> nb::list {
        auto matches = visemu::plugins::PluginManager::instance().memory_diff(comparator, value, delta);
        nb::list res;
        for (uint16_t addr : matches) res.append(addr);
        return res;
    }, nb::arg("comparator") = "==", nb::arg("value") = 0, nb::arg("delta") = 0,
       "Busqueda diferencial en memoria ('==', '!=', '>', '<', '+=', '-=', 'val') para creacion de trucos");

    auto apply_ar_lambda = [](const std::string& code) -> nb::dict {
        nb::dict d;
        std::string clean;
        for (char c : code) {
            if (c != '-' && c != ' ' && c != ':') clean += static_cast<char>(::toupper(static_cast<unsigned char>(c)));
        }
        auto hex_val = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        bool all_hex = true;
        for (char c : clean) {
            if (hex_val(c) < 0) {
                all_hex = false;
                break;
            }
        }
        if (clean.size() == 8 && all_hex) {
            uint8_t type = static_cast<uint8_t>((hex_val(clean[0]) << 4) | hex_val(clean[1]));
            uint8_t value = static_cast<uint8_t>((hex_val(clean[2]) << 4) | hex_val(clean[3]));
            uint8_t byte1 = static_cast<uint8_t>((hex_val(clean[4]) << 4) | hex_val(clean[5]));
            uint8_t byte2 = static_cast<uint8_t>((hex_val(clean[6]) << 4) | hex_val(clean[7]));
            uint16_t addr_le = static_cast<uint16_t>((byte2 << 8) | byte1);
            uint16_t addr_be = static_cast<uint16_t>((byte1 << 8) | byte2);
            uint16_t target_addr = addr_le;
            if (addr_le < 0x8000 && addr_be >= 0x8000) {
                target_addr = addr_be;
            }
            if (target_addr >= 0x8000) {
                d["valid"] = true;
                d["type"] = type;
                d["address"] = target_addr;
                d["value"] = value;
                char hex_addr[16], hex_val_str[16];
                snprintf(hex_addr, sizeof(hex_addr), "$%04X", target_addr);
                snprintf(hex_val_str, sizeof(hex_val_str), "$%02X", value);
                d["hex_address"] = std::string(hex_addr);
                d["hex_value"] = std::string(hex_val_str);
                d["code"] = code;

                visemu::plugins::PluginManager::instance().freeze_memory(target_addr, value);
            } else {
                d["valid"] = false;
                d["code"] = code;
            }
        } else {
            d["valid"] = false;
            d["code"] = code;
        }
        return d;
    };

    m.def("apply_gameshark", apply_ar_lambda, nb::arg("code"),
          "Decodifica y activa un codigo GameShark / Action Replay de 8 digitos hexadecimales (ej: '019934C0')");

    m.def("get_active_cheats", []() -> nb::list {
        nb::list res;
        auto frozen = visemu::plugins::PluginManager::instance().get_frozen_memory();
        for (const auto& [addr, val] : frozen) {
            nb::dict d;
            d["address"] = addr;
            d["value"] = val;
            char hex_a[16], hex_v[16];
            snprintf(hex_a, sizeof(hex_a), "$%04X", addr);
            snprintf(hex_v, sizeof(hex_v), "$%02X", val);
            d["hex_address"] = std::string(hex_a);
            d["hex_value"] = std::string(hex_v);
            res.append(d);
        }
        return res;
    }, "Devuelve la lista de todos los trucos de memoria y congelamientos activos");

    m.def("clear_cheats", []() {
        visemu::plugins::PluginManager::instance().clear_named_cheats();
    }, "Desactiva y elimina todos los trucos activos");

    m.def("add_freeze_cheat", [](const std::string& name, uint16_t address, uint8_t value) {
        if (address < 0x8000) {
            throw std::invalid_argument("No se puede congelar memoria ROM (< 0x8000). Para ROM utilice Game Genie.");
        }
        visemu::plugins::PluginManager::instance().add_freeze_cheat(name, address, value);
    }, nb::arg("name"), nb::arg("address"), nb::arg("value"), "Fija continuamente un valor en memoria bajo un nombre identificativo");

    m.def("add_game_genie", [](const std::string& code) -> nb::dict {
        nb::dict d;
        uint16_t addr = 0;
        uint8_t val = 0;
        int cmp = -1;
        bool ok = visemu::plugins::PluginManager::instance().add_game_genie_cheat(code, code, addr, val, cmp);
        d["code"] = code;
        d["valid"] = ok;
        if (ok) {
            d["address"] = addr;
            d["value"] = val;
            d["compare"] = cmp;
            char hex_a[16], hex_v[16];
            snprintf(hex_a, sizeof(hex_a), "$%04X", addr);
            snprintf(hex_v, sizeof(hex_v), "$%02X", val);
            d["hex_address"] = std::string(hex_a);
            d["hex_value"] = std::string(hex_v);
        }
        return d;
    }, nb::arg("code"), "Registra y aplica un truco Game Genie");

    m.def("disable_cheat", [](const std::string& name) -> bool {
        return visemu::plugins::PluginManager::instance().disable_cheat(name);
    }, nb::arg("name"), "Desactiva un truco activo especifico por nombre");

    m.def("enable_cheat", [](const std::string& name) -> bool {
        return visemu::plugins::PluginManager::instance().enable_cheat(name);
    }, nb::arg("name"), "Reactiva un truco previamente desactivado por nombre");

    m.def("get_named_cheats", []() -> nb::list {
        nb::list res;
        auto cheats = visemu::plugins::PluginManager::instance().get_all_cheats();
        for (const auto& c : cheats) {
            nb::dict d;
            d["name"] = c.name;
            d["address"] = c.address;
            d["value"] = c.value;
            d["compare"] = c.compare;
            d["is_game_genie"] = c.is_game_genie;
            d["enabled"] = c.enabled;
            char hex_a[16], hex_v[16];
            snprintf(hex_a, sizeof(hex_a), "$%04X", c.address);
            snprintf(hex_v, sizeof(hex_v), "$%02X", c.value);
            d["hex_address"] = std::string(hex_a);
            d["hex_value"] = std::string(hex_v);
            res.append(d);
        }
        return res;
    }, "Devuelve la lista detallada de trucos con nombre");

    m.def("has_cheat", [](const std::string& name) -> bool {
        auto cheats = visemu::plugins::PluginManager::instance().get_all_cheats();
        return std::any_of(cheats.begin(), cheats.end(), [&name](const auto& c) {
            return c.name == name;
        });
    }, nb::arg("name"), "Comprueba si un truco con el nombre indicado se encuentra registrado");

    m.def("encode_game_genie", [](uint16_t address, uint8_t value, int compare) -> std::string {
        if (address >= 0x8000) {
            throw std::invalid_argument("Game Genie solo soporta direcciones de ROM (< 0x8000)");
        }
        if (compare != -1 && (compare < 0 || compare > 255)) {
            throw std::invalid_argument("El byte de comparacion Game Genie debe ser -1 o estar entre 0 y 255");
        }
        uint16_t enc_addr = static_cast<uint16_t>(address ^ 0xF000);
        uint8_t d0 = (value >> 4) & 0x0F;
        uint8_t d1 = value & 0x0F;
        uint8_t d2 = (enc_addr >> 8) & 0x0F;
        uint8_t d3 = (enc_addr >> 4) & 0x0F;
        uint8_t d4 = enc_addr & 0x0F;
        uint8_t d5 = (enc_addr >> 12) & 0x0F;

        char buf[16];
        if (compare < 0) {
            snprintf(buf, sizeof(buf), "%X%X%X-%X%X%X", d0, d1, d2, d3, d4, d5);
        } else {
            uint8_t c = static_cast<uint8_t>(compare) ^ 0xBA;
            uint8_t raw_cmp = static_cast<uint8_t>(((c << 2) | (c >> 6)) & 0xFF);
            uint8_t d6 = (raw_cmp >> 4) & 0x0F;
            uint8_t d7 = ((raw_cmp >> 4) ^ 0x08) & 0x0F;
            uint8_t d8 = raw_cmp & 0x0F;
            snprintf(buf, sizeof(buf), "%X%X%X-%X%X%X-%X%X%X", d0, d1, d2, d3, d4, d5, d6, d7, d8);
        }
        return std::string(buf);
    }, nb::arg("address"), nb::arg("value"), nb::arg("compare") = -1,
       "Codifica un parche de ROM en un codigo Game Genie de 6 o 9 digitos (ej: '001-23A-BC4')");

    m.def("encode_gameshark", [](uint16_t address, uint8_t value, uint8_t bank) -> std::string {
        if (address < 0x8000) {
            throw std::invalid_argument("GameShark solo soporta direcciones de RAM (>= 0x8000)");
        }
        char buf[16];
        uint8_t lo = static_cast<uint8_t>(address & 0xFF);
        uint8_t hi = static_cast<uint8_t>((address >> 8) & 0xFF);
        snprintf(buf, sizeof(buf), "%02X%02X%02X%02X", bank, value, lo, hi);
        return std::string(buf);
    }, nb::arg("address"), nb::arg("value"), nb::arg("bank") = 1,
       "Codifica una direccion de RAM y valor en un codigo GameShark de 8 digitos hexadecimales");
}

} // namespace visemu::plugins
