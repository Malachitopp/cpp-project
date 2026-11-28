#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "sbs.hpp"

inline constexpr std::size_t kHeaderSize = 18;
inline constexpr std::size_t kBodySize = 35;
inline constexpr std::size_t kPacketSize = kHeaderSize + kBodySize;

inline constexpr std::uint8_t kVersion = 1;

struct Header {
    std::uint64_t sequenceNumber {};
    std::uint64_t timestamp {};
    std::uint8_t messageType {};
    std::uint8_t version {};
};

struct Packet {
    Header header;
    SbsMessage msg;
};

std::array<std::uint8_t, kPacketSize> encode(const Header* header, const SbsMessage* msg);
std::optional<Packet> decode(std::span<const std::uint8_t> bytes);
