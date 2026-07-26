#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "matching_engine/event.h"

namespace matching_engine::detail {

class FixedIdIndex {
 public:
  explicit FixedIdIndex(std::size_t max_entries)
      : entries_(std::bit_ceil(max_entries == 0 ? std::size_t{1}
                                                : max_entries * 2U)),
        mask_(entries_.size() - 1U),
        max_entries_(max_entries) {}

  bool insert(OrderId id, std::uint32_t node) noexcept {
    if (size_ == max_entries_) {
      return false;
    }

    const std::size_t start = static_cast<std::size_t>(mix(id)) & mask_;
    for (std::size_t offset = 0; offset < entries_.size(); ++offset) {
      const std::size_t slot = (start + offset) & mask_;
      Entry& entry = entries_[slot];

      if (!entry.occupied) {
        entry = Entry{id, node, true};
        ++size_;
        return true;
      }
      if (entry.id == id) {
        return false;
      }
    }

    return false;
  }

  std::optional<std::uint32_t> find(OrderId id) const noexcept {
    const std::size_t start = static_cast<std::size_t>(mix(id)) & mask_;

    for (std::size_t offset = 0; offset < entries_.size(); ++offset) {
      const Entry& entry = entries_[(start + offset) & mask_];
      if (!entry.occupied) {
        return std::nullopt;
      }
      if (entry.id == id) {
        return entry.node;
      }
    }

    return std::nullopt;
  }

  bool erase(OrderId id) noexcept {
    const std::size_t start = static_cast<std::size_t>(mix(id)) & mask_;

    for (std::size_t offset = 0; offset < entries_.size(); ++offset) {
      const std::size_t slot = (start + offset) & mask_;
      Entry& entry = entries_[slot];
      if (!entry.occupied) {
        return false;
      }
      if (entry.id != id) {
        continue;
      }

      std::size_t hole = slot;
      std::size_t scan = (hole + 1U) & mask_;
      while (entries_[scan].occupied) {
        const std::size_t home =
            static_cast<std::size_t>(mix(entries_[scan].id)) & mask_;
        const std::size_t hole_distance = (hole - home) & mask_;
        const std::size_t scan_distance = (scan - home) & mask_;
        if (hole_distance < scan_distance) {
          entries_[hole] = entries_[scan];
          hole = scan;
        }
        scan = (scan + 1U) & mask_;
      }
      entries_[hole] = Entry{};
      --size_;
      return true;
    }

    return false;
  }

  std::size_t size() const noexcept { return size_; }
  std::size_t capacity() const noexcept { return max_entries_; }

 private:
  struct Entry {
    OrderId id{};
    std::uint32_t node{};
    bool occupied{};
  };

  static std::uint64_t mix(OrderId id) noexcept {
    std::uint64_t value = id;
    value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31U);
  }

  std::vector<Entry> entries_;
  std::size_t mask_{};
  std::size_t max_entries_{};
  std::size_t size_{};
};

}  // namespace matching_engine::detail
