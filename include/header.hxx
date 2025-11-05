#pragma once

#include <cstdint>
#include <array>

namespace bar {

constexpr std::array<uint8_t, 4> BAR = {0xf0, 0x9f, 0x8d, 0xbe};

enum struct entry_type : uint8_t { reg = 0, dir = 1, sym = 2 };

// Flags for header_t
namespace header_flags {
  constexpr uint8_t NONE = 0x00;
  constexpr uint8_t HAS_EXTENDED = 0x01;  // Extended header follows
  constexpr uint8_t RESERVED_2 = 0x02;
  constexpr uint8_t RESERVED_4 = 0x04;
  constexpr uint8_t RESERVED_8 = 0x08;
  constexpr uint8_t RESERVED_16 = 0x10;
  constexpr uint8_t RESERVED_32 = 0x20;
  constexpr uint8_t RESERVED_64 = 0x40;
  constexpr uint8_t RESERVED_128 = 0x80;
}

#pragma pack(push, 1)
struct header_t {
  entry_type type;
  uint8_t flags;  // repurposed from unused field
  int64_t mtime;
  uint16_t path;
  uint32_t mode;
  uint64_t data;
};  // 1 + 1 + 8 + 2 + 4 + 8
#pragma pack(pop)

// Extended header for parallel processing support
#pragma pack(push, 1)
struct extended_header_t {
  uint64_t next_entry_offset;  // Offset to next entry for random access
  uint64_t reserved[3];         // Reserved for future use
};
#pragma pack(pop)

static_assert(sizeof(header_t) == 24);  // less than cacheline

struct header {
  using repr = std::array<uint8_t, sizeof(header_t)>;
};

}  // namespace bar
