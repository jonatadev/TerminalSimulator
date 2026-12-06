#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace bbg {

// Lock-free Single-Producer Single-Consumer (SPSC) Ring Buffer.
template <typename T, std::size_t Capacity>
class SPSCRingBuffer {
public:
    static_assert(Capacity >= 2, "SPSCRingBuffer capacity must be at least 2");

    [[nodiscard]] bool Push(const T& item) noexcept {
        const std::size_t w = write_idx_.load(std::memory_order_relaxed);
        const std::size_t next_w = (w + 1) % Capacity;
        if (next_w == read_idx_.load(std::memory_order_acquire)) {
            return false;
        }
        buffer_[w] = item;
        write_idx_.store(next_w, std::memory_order_release);
        return true;
    }

    [[nodiscard]] bool Pop(T& item) noexcept {
        const std::size_t r = read_idx_.load(std::memory_order_relaxed);
        if (r == write_idx_.load(std::memory_order_acquire)) {
            return false;
        }
        item = buffer_[r];
        read_idx_.store((r + 1) % Capacity, std::memory_order_release);
        return true;
    }

    [[nodiscard]] static constexpr std::size_t UsableCapacity() noexcept { return Capacity - 1; }

private:
    std::array<T, Capacity> buffer_{};
    alignas(64) std::atomic<std::size_t> write_idx_{0};
    alignas(64) std::atomic<std::size_t> read_idx_{0};
};

} // namespace bbg
