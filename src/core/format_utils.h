#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string_view>

namespace bbg {

/**
 * @brief Zero-allocation fixed-point decimal formatter backed by std::to_chars.
 * @param buf Destination character buffer (always null-terminated on return when cap >= 2).
 * @param cap Total capacity of @p buf in bytes including the null terminator.
 * @param val Finite floating-point value to format.
 * @param decimals Number of digits after the decimal point.
 * @param show_plus Prefix non-negative values with '+' when true.
 * @return View over the formatted string, or empty view on non-finite input or buffer overflow.
 * @thread_safety Pure function; safe to call concurrently with distinct buffers.
 */
[[nodiscard]] inline std::string_view FormatFixed(char* buf, std::size_t cap, double val,
                                                  int decimals, bool show_plus = false) noexcept {
    if (buf == nullptr || cap < 2) {
        return {};
    }
    if (!std::isfinite(val)) {
        buf[0] = '\0';
        return {};
    }

    char* cur = buf;
    char* const end = buf + cap - 1; // Reserve space for '\0'

    if (show_plus && !std::signbit(val)) {
        if (cur >= end) {
            buf[0] = '\0';
            return {};
        }
        *cur++ = '+';
    }

    const auto [ptr, ec] = std::to_chars(cur, end, val, std::chars_format::fixed, decimals);
    if (ec != std::errc{}) {
        buf[0] = '\0';
        return {};
    }
    *ptr = '\0';
    return std::string_view{buf, static_cast<std::size_t>(ptr - buf)};
}

/**
 * @brief Zero-allocation thousands-separated fixed-point formatter (e.g., 102477.1 -> "102,477.1").
 * @param buf Destination character buffer (always null-terminated when cap >= 2).
 * @param cap Total capacity of @p buf in bytes including the null terminator.
 * @param val Finite floating-point value to format.
 * @param decimals Number of fractional digits.
 * @return View over the formatted string, or empty view on error.
 * @thread_safety Pure function; safe to call concurrently with distinct buffers.
 */
[[nodiscard]] inline std::string_view FormatNumberWithCommas(char* buf, std::size_t cap, double val,
                                                             int decimals) noexcept {
    if (buf == nullptr || cap < 2) {
        return {};
    }

    std::array<char, 64> tmp{};
    const std::string_view raw = FormatFixed(tmp.data(), tmp.size(), val, decimals, false);
    if (raw.empty()) {
        buf[0] = '\0';
        return {};
    }

    const std::size_t dot_pos = raw.find('.');
    const std::size_t int_end = (dot_pos == std::string_view::npos) ? raw.size() : dot_pos;
    const std::size_t start_digit = (!raw.empty() && raw[0] == '-') ? 1U : 0U;

    std::size_t out = 0;
    const std::size_t max_out = cap - 1U;
    if (start_digit == 1U && out < max_out) {
        buf[out++] = '-';
    }

    const std::size_t digit_count = int_end - start_digit;
    for (std::size_t i = 0; i < digit_count && out < max_out; ++i) {
        if (i > 0 && ((digit_count - i) % 3U) == 0U && out < max_out) {
            buf[out++] = ',';
        }
        if (out < max_out) {
            buf[out++] = raw[start_digit + i];
        }
    }

    if (dot_pos != std::string_view::npos && out < max_out) {
        const std::size_t frac_len = std::min(raw.size() - dot_pos, max_out - out);
        std::memcpy(buf + out, raw.data() + dot_pos, frac_len);
        out += frac_len;
    }

    buf[out] = '\0';
    return std::string_view{buf, out};
}

} // namespace bbg
