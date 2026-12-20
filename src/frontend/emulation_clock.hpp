#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tremu::frontend {

class EmulationClock {
public:
    static constexpr double cycles_per_second = 4194304.0;
    static constexpr uint32_t cycles_per_frame = 70224;

    uint32_t budget(double elapsed_seconds, float speed) noexcept {
        if (!std::isfinite(elapsed_seconds) || !std::isfinite(speed)) return 0;
        // si la finestra es queda bloquejada un moment, no volem recuperar segons sencers de cop
        credit_ += std::clamp(elapsed_seconds, 0.0, 0.1) * cycles_per_second *
                   std::clamp(static_cast<double>(speed), 0.1, 10.0);
        return credit_ > 0 ? static_cast<uint32_t>(credit_) : 0;
    }

    void consume(uint32_t cycles) noexcept { credit_ -= cycles; }
    void reset() noexcept { credit_ = 0.0; }

private:
    double credit_ = 0.0;
};

} // namespace tremu::frontend
