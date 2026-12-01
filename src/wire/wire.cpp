#include "wire.hpp" 
#include <iostream> 
#include <string>
#include "sbs.hpp" 
#include <cstdint> 
#include <charconv>
#include <cmath>
#include <optional>

namespace {

constexpr std::uint16_t kHasAltitude     = 1 << 0;
constexpr std::uint16_t kHasGroundSpeed  = 1 << 1;
constexpr std::uint16_t kHasTrack        = 1 << 2;
constexpr std::uint16_t kHasLat          = 1 << 3;
constexpr std::uint16_t kHasLon          = 1 << 4;
constexpr std::uint16_t kHasVerticalRate = 1 << 5;
constexpr std::uint16_t kHasCallsign     = 1 << 6;
constexpr std::uint16_t kHasSquawk       = 1 << 7;
constexpr std::uint16_t kHasAlert        = 1 << 8;
constexpr std::uint16_t kHasEmergency    = 1 << 9;
constexpr std::uint16_t kHasSpi          = 1 << 10;
constexpr std::uint16_t kHasOnGround     = 1 << 11;

constexpr std::uint8_t kFlagAlert     = 1 << 0;
constexpr std::uint8_t kFlagEmergency = 1 << 1;
constexpr std::uint8_t kFlagSpi       = 1 << 2;
constexpr std::uint8_t kFlagOnGround  = 1 << 3;

constexpr std::size_t kCallsignSize = 8;
constexpr std::size_t kSquawkDigits = 4;
constexpr double kDegreeScale = 1e7;

void write_u16(std::span<std::uint8_t> packet, std::size_t& offset, std::uint16_t value) {
    packet[offset] = value >> 8; 
    packet[offset +1] = value & 0xff;
    offset += 2;
}
void write_u32(std::span<std::uint8_t> packet, std::size_t& offset, std::uint32_t value) {
    packet[offset] = value >> 24;
    packet[offset + 1] = (value >> 16) & 0xff;
    packet[offset + 2] = (value >> 8) & 0xff; 
    packet[offset + 3] = (value) & 0xff;
    offset += 4;
}

void write_u64(std::span<std::uint8_t> packet, std::size_t& offset, std::uint64_t value) {
    packet[offset] = value >> 56;
    packet[offset + 1] = (value >> 48) & 0xff;
    packet[offset+2] = (value >> 40) & 0xff;
    packet[offset +3] = (value >> 32) & 0xff;
    packet[offset +4] = (value >> 24) & 0xff;
    packet[offset +5] = (value >> 16) & 0xff;
    packet[offset + 6] = (value >> 8) & 0xff;
    packet[offset + 7] = (value) & 0xff;
    offset += 8; 
}

template <typename T>
void bitmap(std::uint16_t& bitmask, const std::optional<T>& field,std::uint16_t bit ) {
    if (field.has_value()) {
            bitmask = bitmask | bit;
        }
        

}



// ----------------------------------------------------------------
// Read functions


uint16_t read_u16(std::size_t& offset, std::span<const uint8_t> bytes) {
    //value = packet[offset]
    uint16_t output {};

    output =  (bytes[offset] << 8)  ;
    output |= (bytes[offset + 1]);

    offset += 2;

    return output;
}

std::uint32_t read_u32(std::size_t& offset, std::span<const std::uint8_t> bytes) {
    std::uint32_t output {};

    output  = static_cast<std::uint32_t>(bytes[offset]) << 24;
    output |= static_cast<std::uint32_t>(bytes[offset + 1]) << 16;
    output |= static_cast<std::uint32_t>(bytes[offset + 2]) << 8;
    output |= static_cast<std::uint32_t>(bytes[offset + 3]);

    offset += 4;

    return output;
}

std::uint64_t read_u64(std::size_t& offset, std::span<const std::uint8_t> bytes) {
    std::uint64_t output {};

    output  = static_cast<std::uint64_t>(bytes[offset]) << 56;
    output |= static_cast<std::uint64_t>(bytes[offset + 1]) << 48;
    output |= static_cast<std::uint64_t>(bytes[offset + 2]) << 40;
    output |= static_cast<std::uint64_t>(bytes[offset + 3]) << 32;
    output |= static_cast<std::uint64_t>(bytes[offset + 4]) << 24;
    output |= static_cast<std::uint64_t>(bytes[offset + 5]) << 16;
    output |= static_cast<std::uint64_t>(bytes[offset + 6]) << 8;
    output |= static_cast<std::uint64_t>(bytes[offset + 7]);

    offset += 8;

    return output;
}


    
} 
std::array<std::uint8_t, kPacketSize> encode(const Header* header, const SbsMessage* msg) {
    std::array<std::uint8_t, kPacketSize> packet {};
    size_t offset {};
    std::uint16_t bitmask{};
    //offset = previous offset + previous size 

    write_u64(packet, offset, header->sequenceNumber);
    write_u64(packet, offset, header->timestamp);
    packet[offset] =static_cast<uint8_t>(header->messageType) & 0xff; 
    ++offset;
    packet[offset] = static_cast<uint8_t>(header->version) &0xff; 
    ++offset; 

    write_u32(packet, offset, msg->icao);


    bitmap(bitmask, msg->altitude_ft, kHasAltitude);
    bitmap(bitmask, msg->ground_speed_kt, kHasGroundSpeed);
    bitmap(bitmask, msg->track_deg, kHasTrack);
    bitmap(bitmask, msg->lat_deg, kHasLat);
    bitmap(bitmask, msg->lon_deg, kHasLon);
    bitmap(bitmask, msg->vertical_rate_fpm, kHasVerticalRate);
    bitmap(bitmask, msg->callsign, kHasCallsign);
    bitmap(bitmask, msg->squawk, kHasSquawk);
    bitmap(bitmask, msg->alert, kHasAlert);
    bitmap(bitmask, msg->emergency, kHasEmergency);
    bitmap(bitmask, msg->spi, kHasSpi);
    bitmap(bitmask, msg->on_ground, kHasOnGround);

    write_u16(packet, offset, bitmask);

    write_u32(packet, offset, static_cast<std::uint32_t>(msg->altitude_ft.value_or(0)));
    write_u16(packet, offset, static_cast<std::uint16_t>(std::lround(msg->ground_speed_kt.value_or(0.0))));
    write_u16(packet, offset, static_cast<std::uint16_t>(std::lround(msg->track_deg.value_or(0.0))));

    auto lat = static_cast<std::int32_t>(std::lround(msg->lat_deg.value_or(0.0) * kDegreeScale));
    auto lon = static_cast<std::int32_t>(std::lround(msg->lon_deg.value_or(0.0) * kDegreeScale));
    write_u32(packet, offset, static_cast<std::uint32_t>(lat));
    write_u32(packet, offset, static_cast<std::uint32_t>(lon));

    auto vertical_rate = static_cast<std::int16_t>(msg->vertical_rate_fpm.value_or(0));
    write_u16(packet, offset, static_cast<std::uint16_t>(vertical_rate));

    if (msg->callsign) {
        for (std::size_t i = 0; i < kCallsignSize; ++i) {
            packet[offset + i] = i < msg->callsign->size()
                ? static_cast<std::uint8_t>((*msg->callsign)[i])
                : static_cast<std::uint8_t>(' ');
        }
    }
    offset += kCallsignSize;

    std::uint16_t squawk {};
    if (msg->squawk) {
        std::from_chars(msg->squawk->data(), msg->squawk->data() + msg->squawk->size(), squawk);
    }
    write_u16(packet, offset, squawk);

    std::uint8_t flags {};
    if (msg->alert.value_or(false)) { flags |= kFlagAlert; }
    if (msg->emergency.value_or(false)) { flags |= kFlagEmergency; }
    if (msg->spi.value_or(false)) { flags |= kFlagSpi; }
    if (msg->on_ground.value_or(false)) { flags |= kFlagOnGround; }
    packet[offset] = flags;
    ++offset;

    return packet;
}      



std::optional<Packet> decode(std::span<const std::uint8_t> bytes) {
    Packet output; 
    std::size_t offset {};


    if (bytes.size_bytes() != kPacketSize) { return std::nullopt; } 

    output.header.sequenceNumber = read_u64(offset, bytes);
    output.header.timestamp = read_u64(offset, bytes);
    output.header.messageType = bytes[offset];
    ++offset;
    output.header.version = bytes[offset];
    ++offset;

    if (output.header.version != kVersion) { return std::nullopt; }

    if (output.header.messageType < static_cast<std::uint8_t>(Transmission::IdAndCategory) ||
        output.header.messageType > static_cast<std::uint8_t>(Transmission::AllCallReply)) {
        return std::nullopt;
    }
    output.msg.transmission = static_cast<Transmission>(output.header.messageType);


    output.msg.icao = read_u32(offset, bytes);

    auto bitmask = read_u16(offset, bytes);

    auto altitude = static_cast<std::int32_t>(read_u32(offset, bytes));
    if (bitmask & kHasAltitude) { output.msg.altitude_ft = altitude; }

    auto ground_speed = read_u16(offset, bytes);
    if (bitmask & kHasGroundSpeed) { output.msg.ground_speed_kt = ground_speed; }

    auto track = read_u16(offset, bytes);
    if (bitmask & kHasTrack) { output.msg.track_deg = track; }

    auto lat = static_cast<std::int32_t>(read_u32(offset, bytes));
    if (bitmask & kHasLat) { output.msg.lat_deg = lat / kDegreeScale; }

    auto lon = static_cast<std::int32_t>(read_u32(offset, bytes));
    if (bitmask & kHasLon) { output.msg.lon_deg = lon / kDegreeScale; }

    auto vertical_rate = static_cast<std::int16_t>(read_u16(offset, bytes));
    if (bitmask & kHasVerticalRate) { output.msg.vertical_rate_fpm = vertical_rate; }

    std::string callsign;
    for (std::size_t i = 0; i < kCallsignSize; ++i) {
        callsign.push_back(static_cast<char>(bytes[offset + i]));
    }
    offset += kCallsignSize;
    if (bitmask & kHasCallsign) {
        callsign.erase(callsign.find_last_not_of(' ') + 1); // removes the padding
        output.msg.callsign = callsign;
    }

    auto squawk = std::to_string(read_u16(offset, bytes));
    if (bitmask & kHasSquawk) {
        if (squawk.size() < kSquawkDigits) {
            squawk.insert(0, kSquawkDigits - squawk.size(), '0');
        }
        output.msg.squawk = squawk;
    }

    auto flags = bytes[offset];
    ++offset;
    if (bitmask & kHasAlert) { output.msg.alert = (flags & kFlagAlert) != 0; }
    if (bitmask & kHasEmergency) { output.msg.emergency = (flags & kFlagEmergency) != 0; }
    if (bitmask & kHasSpi) { output.msg.spi = (flags & kFlagSpi) != 0; }
    if (bitmask & kHasOnGround) { output.msg.on_ground = (flags & kFlagOnGround) != 0; }

    return output;

}

 

// ----------------------------------------------------------------------------------
//
//

std::array<std::uint8_t, kResendRequestSize> encode_resend_request(const ResendRequest& request) {
    std::array<std::uint8_t, kResendRequestSize> packet {};
    size_t offset {};
    
    write_u64(packet,offset,request.SN);
    write_u16(packet, offset, request.count);

    return packet;
}

std::optional<ResendRequest> decode_resend_request(std::span<const std::uint8_t> bytes) {
    if (bytes.size_bytes() != kResendRequestSize) { return std::nullopt; }

    ResendRequest output {};
    size_t offset {};

    output.SN = read_u64(offset, bytes);
    output.count = read_u16(offset, bytes);

    return output;
}

