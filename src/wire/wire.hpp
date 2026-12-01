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


inline constexpr std::size_t kResendRequestSize = 10;
inline constexpr std::size_t kResendCountSize = 2;

struct ResendRequest {
    std::uint64_t SN {};
    std::uint16_t count {};
};


std::array<std::uint8_t, kResendRequestSize> encode_resend_request(const ResendRequest& );
std::optional<ResendRequest> decode_resend_request(std::span<const std::uint8_t>);


