#pragma once

#include "tremu/accessibility.hpp"
#include <array>
#include <format>
#include <locale>
#include <sstream>

namespace tremu::frontend {

inline bool configured(const accessibility::ButtonConfig& config) {
    return config.latch_mode || config.auto_fire || config.dwell_time_sec > 0 || config.companion.has_value();
}

inline bool compatible_pair(size_t button, int other) {
    if (other < 0 || other >= 8) return false;
    const auto index = static_cast<size_t>(other);
    return button != index && !(button < 4 && (button ^ 1u) == index);
}

struct Aid {
    accessibility::ButtonConfig config{false, false, 8.0f, 0.0f};
    bool enabled = false;
};

struct AidProfile {
    std::array<Aid, 8> aids{};
    bool scanning = false;
    bool show_pad = false;
    float interval = 0.8f;

    void apply(accessibility::AccessibilityPipeline& pipeline, core::Button button) const {
        const auto& aid = aids[static_cast<size_t>(button)];
        pipeline.get_config(button) = aid.enabled ? aid.config : Aid{}.config;
    }

    using Buffer = std::array<char, 2048>;
    size_t serialize(Buffer& buffer) const {
        auto header = std::format_to_n(buffer.data(), buffer.size(), "VisEmu-2 {} {} {:.2f}\n",
                                       static_cast<int>(scanning), static_cast<int>(show_pad), interval);
        auto* cursor = header.out;
        auto* end = buffer.data() + buffer.size();
        for (const auto& aid : aids) {
            const auto& cfg = aid.config;
            auto row = std::format_to_n(cursor, end - cursor, "{} {} {} {:.2f} {:.2f} {}\n",
                static_cast<int>(aid.enabled), static_cast<int>(cfg.latch_mode), static_cast<int>(cfg.auto_fire),
                cfg.auto_fire_rate_hz, cfg.dwell_time_sec, cfg.companion ? static_cast<int>(*cfg.companion) : -1);
            if (row.size > end - cursor) return 0;
            cursor = row.out;
        }
        return static_cast<size_t>(cursor - buffer.data());
    }

    bool parse(std::string_view data) {
        std::istringstream input{std::string(data)};
        input.imbue(std::locale::classic());
        AidProfile loaded;
        std::string version;
        if (!(input >> version >> loaded.scanning >> loaded.show_pad >> loaded.interval) ||
            (version != "VisEmu-1" && version != "VisEmu-2") ||
            !(loaded.interval >= 0.25f && loaded.interval <= 2.5f)) return false;
        for (size_t i = 0; i < loaded.aids.size(); ++i) {
            auto& aid = loaded.aids[i];
            auto& cfg = aid.config;
            if (!(input >> aid.enabled >> cfg.latch_mode >> cfg.auto_fire >>
                  cfg.auto_fire_rate_hz >> cfg.dwell_time_sec)) return false;
            if (!(cfg.auto_fire_rate_hz >= 1 && cfg.auto_fire_rate_hz <= 30 &&
                  cfg.dwell_time_sec >= 0 && cfg.dwell_time_sec <= 2)) return false;
            if (version == "VisEmu-2") {
                int other;
                if (!(input >> other)) return false;
                if (other != -1) {
                    if (!compatible_pair(i, other)) return false;
                    cfg.companion = static_cast<core::Button>(other);
                }
            }
            aid.enabled = aid.enabled && configured(cfg);
        }
        if (!(input >> std::ws).eof()) return false;
        *this = loaded;
        return true;
    }
};

} // namespace tremu::frontend
