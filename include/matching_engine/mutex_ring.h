#pragma once

#include <cstddef>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace matching_engine {

template <typename T>
class MutexRing {
 public:
  explicit MutexRing(std::size_t power_of_two_capacity)
      : capacity_(power_of_two_capacity) {
    if (capacity_ < 2U || (capacity_ & (capacity_ - 1U)) != 0U) {
      throw std::invalid_argument(
          "ring capacity must be a power of two and at least 2");
    }
    mask_ = capacity_ - 1U;
    values_ = std::make_unique<T[]>(capacity_);
  }

  bool try_push(const T& value) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (size_ == capacity_) {
      return false;
    }

    values_[head_] = value;
    head_ = (head_ + 1U) & mask_;
    ++size_;
    return true;
  }

  bool try_pop(T& value) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (size_ == 0U) {
      return false;
    }

    value = values_[tail_];
    tail_ = (tail_ + 1U) & mask_;
    --size_;
    return true;
  }

  std::size_t capacity() const noexcept { return capacity_; }

  bool lock_free() const noexcept { return false; }

 private:
  std::unique_ptr<T[]> values_;
  std::size_t capacity_{};
  std::size_t mask_{};
  std::size_t head_{};
  std::size_t tail_{};
  std::size_t size_{};
  std::mutex mutex_;
};

}  // namespace matching_engine
