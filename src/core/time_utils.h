#pragma once

#include <cstddef>
#include <cstdio>
#include <ctime>
#include <string_view>

namespace bbg {

// Thread-safe local wall-clock timestamp formatted as "HH:MM:SS" into caller-provided buffer.
[[nodiscard]] inline std::string_view FormatLocalTimeHMS(char* buf, std::size_t buf_size) noexcept {
    if (buf == nullptr || buf_size < 9) {
        return {};
    }
    const std::time_t now = std::time(nullptr);
    std::tm local_tm{};
#if defined(_WIN32)
    if (localtime_s(&local_tm, &now) != 0) {
        buf[0] = '\0';
        return {};
    }
#else
    if (localtime_r(&now, &local_tm) == nullptr) {
        buf[0] = '\0';
        return {};
    }
#endif
    const int written = std::snprintf(buf, buf_size, "%02d:%02d:%02d", local_tm.tm_hour,
                                      local_tm.tm_min, local_tm.tm_sec);
    if (written <= 0) {
        buf[0] = '\0';
        return {};
    }
    const auto len = static_cast<std::size_t>(written) < buf_size ? static_cast<std::size_t>(written)
                                                                  : (buf_size - 1);
    return std::string_view{buf, len};
}

} // namespace bbg
