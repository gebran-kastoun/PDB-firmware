// Fixed-size queue, safe for one producer and one consumer (interrupt + main loop).
#pragma once
#include <array>
#include <atomic>
#include <cstddef>

namespace pdb {

template <typename T, std::size_t Size>
class RingBuffer {
    static_assert(Size >= 2 && (Size & (Size - 1)) == 0, "Size must be a power of two");

public:
    bool push(T value) {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        if (head - tail_.load(std::memory_order_acquire) == Size) return false;
        data_[head & (Size - 1)] = value;
        head_.store(head + 1, std::memory_order_release);
        return true;
    }
    bool pop(T& out) {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) return false;
        out = data_[tail & (Size - 1)];
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }
    std::size_t size() const {
        return head_.load(std::memory_order_acquire) - tail_.load(std::memory_order_acquire);
    }
    std::size_t space() const { return Size - size(); }

private:
    std::array<T, Size> data_{};
    std::atomic<std::size_t> head_{0};
    std::atomic<std::size_t> tail_{0};
};

}  // namespace pdb
