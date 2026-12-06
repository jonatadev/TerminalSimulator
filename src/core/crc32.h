#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace bbg {

namespace detail {

constexpr std::array<std::uint32_t, 256> MakeCrc32Table() noexcept {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) {
            c = ((c & 1U) != 0U) ? (0xEDB88320U ^ (c >> 1U)) : (c >> 1U);
        }
        table[i] = c;
    }
    return table;
}

inline constexpr auto kCrc32Table = MakeCrc32Table();

} // namespace detail

/**
 * @brief Computes the standard IEEE 802.3 CRC32 checksum over raw bytes.
 * @param data Input byte span.
 * @return 32-bit CRC checksum (0xCBF43926 for ASCII "123456789").
 * @thread_safety Constexpr pure function; safe to call concurrently from any thread.
 */
[[nodiscard]] constexpr std::uint32_t Crc32(std::span<const std::byte> data) noexcept {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (const std::byte b : data) {
        const auto idx = static_cast<std::uint8_t>((crc ^ static_cast<std::uint8_t>(b)) & 0xFFU);
        crc = detail::kCrc32Table[idx] ^ (crc >> 8U);
    }
    return crc ^ 0xFFFFFFFFU;
}

/**
 * @brief Convenience overload computing IEEE 802.3 CRC32 over a UTF-8 string view.
 * @param text Input character sequence.
 * @return 32-bit CRC checksum.
 */
[[nodiscard]] inline std::uint32_t Crc32(std::string_view text) noexcept {
    return Crc32(std::as_bytes(std::span<const char>{text.data(), text.size()}));
}

} // namespace bbg
