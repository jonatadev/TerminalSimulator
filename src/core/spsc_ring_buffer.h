#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace bbg {

/**
 * @brief C++20 concept constraining lock-free ring buffer payloads.
 */
template <typename T>
concept LockFreePayload =
    std::is_trivially_copyable_v<T> && std::default_initializable<T>;

/**
 * @brief Cache-line-padded lock-free Single-Producer Single-Consumer (SPSC) Ring Buffer.
 * @tparam T Trivially copyable payload type satisfying LockFreePayload.
 * @tparam Capacity Power-of-two ring size (>= 2); usable slots = Capacity - 1.
 * @thread_safety Wait-free for exactly one producer thread calling Push() and one consumer
 *                thread calling Pop() concurrently.
 */
template <LockFreePayload T, std::size_t Capacity>
class SPSCRingBuffer {
public:
    static_assert(Capacity >= 2 && std::has_single_bit(Capacity),
                  "SPSCRingBuffer capacity must be a power of two >= 2");

    [[nodiscard]] bool Push(const T& item) noexcept {
        const std::size_t w = write_idx_.load(std::memory_order_relaxed);
        const std::size_t next_w = (w + 1U) & kMask;
        if (next_w == cached_read_idx_) {
            cached_read_idx_ = read_idx_.load(std::memory_order_acquire);
            if (next_w == cached_read_idx_) {
                return false;
            }
        }
        buffer_[w] = item;
        write_idx_.store(next_w, std::memory_order_release);
        return true;
    }

    [[nodiscard]] bool Pop(T& item) noexcept {
        const std::size_t r = read_idx_.load(std::memory_order_relaxed);
        if (r == cached_write_idx_) {
            cached_write_idx_ = write_idx_.load(std::memory_order_acquire);
            if (r == cached_write_idx_) {
                return false;
            }
        }
        item = buffer_[r];
        read_idx_.store((r + 1U) & kMask, std::memory_order_release);
        return true;
    }

    [[nodiscard]] static constexpr std::size_t UsableCapacity() noexcept { return Capacity - 1U; }

private:
    static constexpr std::size_t kMask = Capacity - 1U;
    static constexpr std::size_t kCacheLine = 64;

    alignas(kCacheLine) std::atomic<std::size_t> write_idx_{0};
    std::size_t cached_read_idx_{0}; // Producer-only cache

    alignas(kCacheLine) std::atomic<std::size_t> read_idx_{0};
    std::size_t cached_write_idx_{0}; // Consumer-only cache

    alignas(kCacheLine) std::array<T, Capacity> buffer_{};
};

} // namespace bbg
