#include "bindings_common.hpp"

namespace visemu::plugins {

tremu::core::Button parse_button_name(const std::string& name) {
    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return static_cast<char>(::toupper(c)); });

    if (upper == "A") return tremu::core::Button::A;
    if (upper == "B") return tremu::core::Button::B;
    if (upper == "UP" || upper == "ARRIBA") return tremu::core::Button::Up;
    if (upper == "DOWN" || upper == "ABAJO") return tremu::core::Button::Down;
    if (upper == "LEFT" || upper == "IZQUIERDA") return tremu::core::Button::Left;
    if (upper == "RIGHT" || upper == "DERECHA") return tremu::core::Button::Right;
    if (upper == "SELECT") return tremu::core::Button::Select;
    if (upper == "START") return tremu::core::Button::Start;
    throw std::invalid_argument("Boton desconocido: '" + name + "' (se esperaba 'A', 'B', 'UP', 'DOWN', 'LEFT', 'RIGHT', 'SELECT' o 'START')");
}

} // namespace visemu::plugins
