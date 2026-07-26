#pragma once

#include <cstdint>

#include "matching_engine/event.h"

namespace matching_engine {

class Fnv1a64 {
 public:
  void add_u8(std::uint8_t byte) noexcept {
    value_ ^= static_cast<std::uint64_t>(byte);
    value_ *= 1099511628211ULL;
  }

  void add_u32(std::uint32_t value) noexcept {
    add_u8(static_cast<std::uint8_t>(value));
    add_u8(static_cast<std::uint8_t>(value >> 8U));
    add_u8(static_cast<std::uint8_t>(value >> 16U));
    add_u8(static_cast<std::uint8_t>(value >> 24U));
  }

  void add_u64(std::uint64_t value) noexcept {
    add_u8(static_cast<std::uint8_t>(value));
    add_u8(static_cast<std::uint8_t>(value >> 8U));
    add_u8(static_cast<std::uint8_t>(value >> 16U));
    add_u8(static_cast<std::uint8_t>(value >> 24U));
    add_u8(static_cast<std::uint8_t>(value >> 32U));
    add_u8(static_cast<std::uint8_t>(value >> 40U));
    add_u8(static_cast<std::uint8_t>(value >> 48U));
    add_u8(static_cast<std::uint8_t>(value >> 56U));
  }

  std::uint64_t value() const noexcept { return value_; }

 private:
  std::uint64_t value_{14695981039346656037ULL};
};

inline std::uint64_t hash_event(const Event& event) noexcept {
  Fnv1a64 hash;
  hash.add_u64(event.sequence);
  hash.add_u64(event.order_id);
  hash.add_u64(event.auxiliary);
  hash.add_u32(static_cast<std::uint32_t>(event.price));
  hash.add_u32(event.quantity);
  hash.add_u8(static_cast<std::uint8_t>(event.type));
  hash.add_u8(static_cast<std::uint8_t>(event.message_class));
  hash.add_u8(static_cast<std::uint8_t>(event.side));
  return hash.value();
}

}  // namespace matching_engine
