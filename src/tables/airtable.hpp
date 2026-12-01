#pragma once

#include <vector>
#include "wire/wire.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <bit> 
#include <algorithm>
#include <string_view>

class AirTable {
public:
    struct AirCraft {
        std::uint32_t icao {};
        bool filled {false};
        std::uint64_t last_seen_ns {};

        std::optional<std::array<char, 8>> callsign;
        std::optional<std::int32_t> altitude_ft;
        std::optional<double> ground_speed_kt;
        std::optional<double> track_deg;
        std::optional<double> lat_deg;
        std::optional<double> lon_deg;
        std::optional<std::int32_t> vertical_rate_fpm;
        std::optional<std::array<char, 4>> squawk;

        std::optional<bool> alert;
        std::optional<bool> emergency;
        std::optional<bool> spi;
        std::optional<bool> on_ground;
    };

private:
    std::vector<AirCraft> aircrafts;
    size_t mask {};


    std::size_t findIndex( std::uint32_t icao ) const {
        auto index = icao & mask;

        while (aircrafts[index].filled && aircrafts[index].icao != icao) {
            index = (index + 1) & mask;
        } 
        return index;
    }

    template <std::size_t N>
    static std::array<char, N> toFixed( std::string_view text ) {
        std::array<char, N> output;
        output.fill(' ');
        std::copy_n(text.begin(), std::min(text.size(), N), output.begin());
        return output;
    }


public:
    explicit AirTable( size_t size ) :
        aircrafts(std::bit_ceil(size)), mask(aircrafts.size() - 1)
        {}
        

    void update( const Packet& packet) {
        auto aircraftIndex = findIndex(packet.msg.icao);
        auto& aircraftSlot = aircrafts[aircraftIndex];
        const auto& msg = packet.msg;

        if ( !aircraftSlot.filled ) {
            aircraftSlot.filled = true;
            aircraftSlot.icao = msg.icao;
        }

        aircraftSlot.last_seen_ns = packet.header.timestamp;

        if (msg.callsign) { aircraftSlot.callsign = toFixed<8>(*msg.callsign); }
        if (msg.squawk) { aircraftSlot.squawk = toFixed<4>(*msg.squawk); }

        if (msg.altitude_ft) { aircraftSlot.altitude_ft = msg.altitude_ft; }
        if (msg.ground_speed_kt) { aircraftSlot.ground_speed_kt = msg.ground_speed_kt; }
        if (msg.track_deg) { aircraftSlot.track_deg = msg.track_deg; }
        if (msg.lat_deg) { aircraftSlot.lat_deg = msg.lat_deg; }
        if (msg.lon_deg) { aircraftSlot.lon_deg = msg.lon_deg; }
        if (msg.vertical_rate_fpm) { aircraftSlot.vertical_rate_fpm = msg.vertical_rate_fpm; }

        if (msg.alert) { aircraftSlot.alert = msg.alert; }
        if (msg.emergency) { aircraftSlot.emergency = msg.emergency; }
        if (msg.spi) { aircraftSlot.spi = msg.spi; }
        if (msg.on_ground) { aircraftSlot.on_ground = msg.on_ground; }
    }

    std::optional<AirCraft> find( std::uint32_t icao ) const {
        const auto& aircraftSlot = aircrafts[findIndex(icao)];
        if ( !aircraftSlot.filled ) { return std::nullopt; }
        return aircraftSlot;
    }

};
