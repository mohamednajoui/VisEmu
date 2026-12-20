#pragma once
#include <cstdint>
#include <span>
#include <filesystem>
#include <fstream>
#include <vector>
#include <atomic>
#include <chrono>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace tremu::core {
inline std::filesystem::path utf8_path(const std::string& path) {
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

inline uint64_t fingerprint(std::span<const uint8_t> bytes) noexcept {
    uint64_t hash = 14695981039346656037ull;
    for (uint8_t byte : bytes) hash = (hash ^ byte) * 1099511628211ull;
    return hash;
}

// guardem primer en un arxiu temporal i després el substituïm de cop per no deixar partides a mitges si falla
inline bool write_file_atomic(const std::filesystem::path& path, std::span<const uint8_t> bytes) {
    static std::atomic<uint64_t> sequence{0};
    auto temp = path;
    temp += ".tmp." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
            "." + std::to_string(sequence++);
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    bool ok = out.good();
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        std::error_code ec;
        std::filesystem::rename(temp, path, ec);
        ok = !ec;
#endif
    }
    if (!ok) { std::error_code ec; std::filesystem::remove(temp, ec); }
    return ok;
}

inline bool read_file(const std::filesystem::path& path, std::vector<uint8_t>& bytes, size_t limit) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const auto size = in.tellg();
    if (size < 0 || static_cast<uint64_t>(size) > limit) return false;
    bytes.resize(static_cast<size_t>(size));
    in.seekg(0);
    return static_cast<bool>(in.read(reinterpret_cast<char*>(bytes.data()), size));
}
}
