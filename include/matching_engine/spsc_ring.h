#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <stdexcept>

#include "matching_engine/memory_order.h"

namespace matching_engine {

template <typename T, MemoryOrderMode Mode>
class SpscRing {
 public:
  explicit SpscRing(std::size_t power_of_two_capacity)
      : capacity_(power_of_two_capacity) {
    if (capacity_ < 2U || (capacity_ & (capacity_ - 1U)) != 0U) {
      throw std::invalid_argument(
          "ring capacity must be a power of two and at least 2");
    }
    mask_ = capacity_ - 1U;
    values_ = std::make_unique<T[]>(capacity_);
  }

  bool try_push(const T& value) noexcept {
    const std::size_t head = head_.load(Orders<Mode>::relaxed);
    const std::size_t tail = tail_.load(Orders<Mode>::acquire);
    if (head - tail == capacity_) {
      return false;
    }

    values_[head & mask_] = value;
    head_.store(head + 1U, Orders<Mode>::release);
    return true;
  }

  bool try_pop(T& value) noexcept {
    const std::size_t tail = tail_.load(Orders<Mode>::relaxed);
    const std::size_t head = head_.load(Orders<Mode>::acquire);
    if (tail == head) {
      return false;
    }

    value = values_[tail & mask_];
    tail_.store(tail + 1U, Orders<Mode>::release);
    return true;
  }

  std::size_t capacity() const noexcept { return capacity_; }

  bool lock_free() const noexcept {
    return head_.is_lock_free() && tail_.is_lock_free();
  }

 private:
  std::unique_ptr<T[]> values_;
  std::size_t capacity_{};
  std::size_t mask_{};
  alignas(64) std::atomic<std::size_t> head_{0};
  alignas(64) std::atomic<std::size_t> tail_{0};
};

}  // namespace matching_engine
