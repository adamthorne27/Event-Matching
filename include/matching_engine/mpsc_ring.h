#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>

#include "matching_engine/memory_order.h"

namespace matching_engine {

template <typename T, MemoryOrderMode Mode>
class MpscRing {
  struct Cell {
    std::atomic<std::size_t> sequence{};
    T value{};
  };

 public:
  explicit MpscRing(std::size_t power_of_two_capacity)
      : capacity_(power_of_two_capacity) {
    if (capacity_ < 2U || (capacity_ & (capacity_ - 1U)) != 0U) {
      throw std::invalid_argument(
          "ring capacity must be a power of two and at least 2");
    }
    mask_ = capacity_ - 1U;
    cells_ = std::make_unique<Cell[]>(capacity_);
    for (std::size_t index = 0; index < capacity_; ++index) {
      cells_[index].sequence.store(index, Orders<Mode>::relaxed);
    }
  }

  bool try_push(const T& value) noexcept {
    std::size_t position = enqueue_.load(Orders<Mode>::relaxed);
    for (;;) {
      Cell& cell = cells_[position & mask_];
      const std::size_t sequence =
          cell.sequence.load(Orders<Mode>::acquire);
      const std::intptr_t difference =
          static_cast<std::intptr_t>(sequence) -
          static_cast<std::intptr_t>(position);

      if (difference == 0) {
        if (enqueue_.compare_exchange_weak(position, position + 1U,
                                           Orders<Mode>::relaxed,
                                           Orders<Mode>::relaxed)) {
          cell.value = value;
          cell.sequence.store(position + 1U, Orders<Mode>::release);
          return true;
        }
      } else if (difference < 0) {
        return false;
      } else {
        position = enqueue_.load(Orders<Mode>::relaxed);
      }
    }
  }

  bool try_pop(T& value) noexcept {
    const std::size_t position = dequeue_;
    Cell& cell = cells_[position & mask_];
    const std::size_t expected_sequence = position + 1U;
    const std::size_t sequence = cell.sequence.load(Orders<Mode>::acquire);
    const std::intptr_t difference =
        static_cast<std::intptr_t>(sequence) -
        static_cast<std::intptr_t>(expected_sequence);
    if (difference != 0) {
      return false;
    }

    value = cell.value;
    cell.sequence.store(position + capacity_, Orders<Mode>::release);
    dequeue_ = position + 1U;
    return true;
  }

  std::size_t capacity() const noexcept { return capacity_; }

  bool lock_free() const noexcept {
    if (!enqueue_.is_lock_free()) {
      return false;
    }
    for (std::size_t index = 0; index < capacity_; ++index) {
      if (!cells_[index].sequence.is_lock_free()) {
        return false;
      }
    }
    return true;
  }

 private:
  std::unique_ptr<Cell[]> cells_;
  std::size_t capacity_{};
  std::size_t mask_{};
  alignas(64) std::atomic<std::size_t> enqueue_{0};
  alignas(64) std::size_t dequeue_{0};
};

}  // namespace matching_engine
