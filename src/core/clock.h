#pragma once

#include "core/time_utils.h"

#include <array>
#include <memory>
#include <string>

namespace bbg {

/**
 * @brief Clock abstraction (Dependency Inversion Principle) for deterministic timestamps.
 * @thread_safety Implementations must be safe to call concurrently from multiple threads.
 */
class IClock {
public:
    virtual ~IClock() = default;

    [[nodiscard]] virtual std::string FormatTimeHMS() const = 0;
};

/**
 * @brief Default wall-clock implementation backed by thread-safe localtime_s / localtime_r.
 */
class SystemClock final : public IClock {
public:
    [[nodiscard]] std::string FormatTimeHMS() const override {
        std::array<char, 16> buf{};
        return std::string(FormatLocalTimeHMS(buf.data(), buf.size()));
    }
};

[[nodiscard]] inline std::shared_ptr<const IClock> CreateDefaultClock() {
    return std::make_shared<SystemClock>();
}

} // namespace bbg
