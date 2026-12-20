#pragma once

#include <cstdint>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <format>

namespace tremu {

using u8  = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

using i8  = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

// Operaciones a nivel de bit
[[nodiscard]] constexpr bool test_bit(auto val, u8 bit) noexcept {
    return (val & (1ULL << bit)) != 0;
}

template <typename T>
constexpr void set_bit(T& val, u8 bit) noexcept {
    val |= static_cast<T>(1ULL << bit);
}

template <typename T>
constexpr void reset_bit(T& val, u8 bit) noexcept {
    val &= static_cast<T>(~(1ULL << bit));
}

template <typename T>
constexpr void write_bit(T& val, u8 bit, bool state) noexcept {
    if (state) {
        set_bit(val, bit);
    } else {
        reset_bit(val, bit);
    }
}

} // namespace tremu
