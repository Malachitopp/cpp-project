#include <gtest/gtest.h>
#include "wire/wire.hpp"

#include <array>
#include <cstdint>
#include <fstream>
#include <string>

namespace {

Header make_header(Transmission transmission) {
    Header header;
    header.sequenceNumber = 0x0102030405060708ULL;
    header.timestamp = 0x1112131415161718ULL;
    header.messageType = static_cast<std::uint8_t>(transmission);
    header.version = kVersion;
    return header;
}

SbsMessage make_full_message() {
    SbsMessage msg;
    msg.transmission = Transmission::AirbornePosition;
    msg.icao = 0x4D2023;
    msg.callsign = "AMC421";
    msg.altitude_ft = 20750;
    msg.ground_speed_kt = 378.0;
    msg.track_deg = 157.0;
    msg.lat_deg = 36.98971;
    msg.lon_deg = 13.84146;
    msg.vertical_rate_fpm = -1792;
    msg.squawk = "7500";
    msg.alert = false;
    msg.emergency = true;
    msg.spi = false;
    msg.on_ground = true;
    return msg;
}

std::optional<Packet> round_trip(const SbsMessage& msg) {
    Header header = make_header(msg.transmission);
    auto bytes = encode(&header, &msg);
    return decode(bytes);
}

}

TEST(WireEncode, HeaderBytesAreBigEndian) {
    Header header = make_header(Transmission::AirbornePosition);
    SbsMessage msg;
    msg.transmission = Transmission::AirbornePosition;

    auto bytes = encode(&header, &msg);

    ASSERT_EQ(bytes.size(), kPacketSize);
    for (std::size_t i = 0; i < 8; ++i) {
        EXPECT_EQ(bytes[i], 0x01 + i);
        EXPECT_EQ(bytes[8 + i], 0x11 + i);
    }
    EXPECT_EQ(bytes[16], 3);
    EXPECT_EQ(bytes[17], kVersion);
}

TEST(WireEncode, BodyBytesMatchLayout) {
    Header header = make_header(Transmission::AirbornePosition);
    SbsMessage msg;
    msg.transmission = Transmission::AirbornePosition;
    msg.icao = 0x4D2023;
    msg.altitude_ft = 20750;
    msg.track_deg = 157.0;
    msg.callsign = "AMC421";

    auto bytes = encode(&header, &msg);

    EXPECT_EQ(bytes[18], 0x00);
    EXPECT_EQ(bytes[19], 0x4D);
    EXPECT_EQ(bytes[20], 0x20);
    EXPECT_EQ(bytes[21], 0x23);

    EXPECT_EQ(bytes[22], 0x00);
    EXPECT_EQ(bytes[23], 0x45);

    EXPECT_EQ(bytes[24], 0x00);
    EXPECT_EQ(bytes[25], 0x00);
    EXPECT_EQ(bytes[26], 0x51);
    EXPECT_EQ(bytes[27], 0x0E);

    EXPECT_EQ(bytes[30], 0x00);
    EXPECT_EQ(bytes[31], 0x9D);

    EXPECT_EQ(bytes[42], 'A');
    EXPECT_EQ(bytes[47], '1');
    EXPECT_EQ(bytes[48], ' ');
    EXPECT_EQ(bytes[49], ' ');
}

TEST(WireRoundTrip, AllFieldsPresent) {
    SbsMessage msg = make_full_message();

    auto decoded = round_trip(msg);

    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->header.sequenceNumber, 0x0102030405060708ULL);
    EXPECT_EQ(decoded->header.timestamp, 0x1112131415161718ULL);
    EXPECT_EQ(decoded->header.messageType, 3);
    EXPECT_EQ(decoded->header.version, kVersion);

    EXPECT_EQ(decoded->msg.transmission, Transmission::AirbornePosition);
    EXPECT_EQ(decoded->msg.icao, 0x4D2023u);
    EXPECT_EQ(decoded->msg.callsign, "AMC421");
    EXPECT_EQ(decoded->msg.altitude_ft, 20750);
    ASSERT_TRUE(decoded->msg.ground_speed_kt.has_value());
    ASSERT_TRUE(decoded->msg.track_deg.has_value());
    ASSERT_TRUE(decoded->msg.lat_deg.has_value());
    ASSERT_TRUE(decoded->msg.lon_deg.has_value());
    EXPECT_DOUBLE_EQ(*decoded->msg.ground_speed_kt, 378.0);
    EXPECT_DOUBLE_EQ(*decoded->msg.track_deg, 157.0);
    EXPECT_NEAR(*decoded->msg.lat_deg, 36.98971, 1e-7);
    EXPECT_NEAR(*decoded->msg.lon_deg, 13.84146, 1e-7);
    EXPECT_EQ(decoded->msg.vertical_rate_fpm, -1792);
    EXPECT_EQ(decoded->msg.squawk, "7500");
    EXPECT_EQ(decoded->msg.alert, false);
    EXPECT_EQ(decoded->msg.emergency, true);
    EXPECT_EQ(decoded->msg.spi, false);
    EXPECT_EQ(decoded->msg.on_ground, true);
}

TEST(WireRoundTrip, AbsentFieldsStayAbsent) {
    SbsMessage msg;
    msg.transmission = Transmission::AllCallReply;
    msg.icao = 0x4D2023;

    auto decoded = round_trip(msg);

    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->msg.transmission, Transmission::AllCallReply);
    EXPECT_EQ(decoded->msg.icao, 0x4D2023u);
    EXPECT_FALSE(decoded->msg.callsign.has_value());
    EXPECT_FALSE(decoded->msg.altitude_ft.has_value());
    EXPECT_FALSE(decoded->msg.ground_speed_kt.has_value());
    EXPECT_FALSE(decoded->msg.track_deg.has_value());
    EXPECT_FALSE(decoded->msg.lat_deg.has_value());
    EXPECT_FALSE(decoded->msg.lon_deg.has_value());
    EXPECT_FALSE(decoded->msg.vertical_rate_fpm.has_value());
    EXPECT_FALSE(decoded->msg.squawk.has_value());
    EXPECT_FALSE(decoded->msg.alert.has_value());
    EXPECT_FALSE(decoded->msg.emergency.has_value());
    EXPECT_FALSE(decoded->msg.spi.has_value());
    EXPECT_FALSE(decoded->msg.on_ground.has_value());
}

TEST(WireRoundTrip, FieldAfterAbsentFieldsIsNotShifted) {
    SbsMessage msg;
    msg.transmission = Transmission::AirborneVelocity;
    msg.icao = 0x4D2023;
    msg.vertical_rate_fpm = -1792;
    msg.on_ground = true;

    auto decoded = round_trip(msg);

    ASSERT_TRUE(decoded.has_value());
    EXPECT_FALSE(decoded->msg.altitude_ft.has_value());
    EXPECT_FALSE(decoded->msg.lat_deg.has_value());
    EXPECT_EQ(decoded->msg.vertical_rate_fpm, -1792);
    EXPECT_EQ(decoded->msg.on_ground, true);
    EXPECT_FALSE(decoded->msg.alert.has_value());
}

TEST(WireRoundTrip, PresentZeroIsNotAbsent) {
    SbsMessage msg;
    msg.transmission = Transmission::AirbornePosition;
    msg.altitude_ft = 0;
    msg.lat_deg = 0.0;
    msg.vertical_rate_fpm = 0;
    msg.alert = false;

    auto decoded = round_trip(msg);

    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->msg.altitude_ft, 0);
    ASSERT_TRUE(decoded->msg.lat_deg.has_value());
    EXPECT_DOUBLE_EQ(*decoded->msg.lat_deg, 0.0);
    EXPECT_EQ(decoded->msg.vertical_rate_fpm, 0);
    EXPECT_EQ(decoded->msg.alert, false);
    EXPECT_FALSE(decoded->msg.lon_deg.has_value());
}

TEST(WireRoundTrip, NegativeValues) {
    SbsMessage msg;
    msg.transmission = Transmission::AirbornePosition;
    msg.altitude_ft = -325;
    msg.lat_deg = -33.94611;
    msg.lon_deg = -151.17722;
    msg.vertical_rate_fpm = -3008;

    auto decoded = round_trip(msg);

    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->msg.altitude_ft, -325);
    ASSERT_TRUE(decoded->msg.lat_deg.has_value());
    ASSERT_TRUE(decoded->msg.lon_deg.has_value());
    EXPECT_NEAR(*decoded->msg.lat_deg, -33.94611, 1e-7);
    EXPECT_NEAR(*decoded->msg.lon_deg, -151.17722, 1e-7);
    EXPECT_EQ(decoded->msg.vertical_rate_fpm, -3008);
}

TEST(WireRoundTrip, FullLengthCallsign) {
    SbsMessage msg;
    msg.transmission = Transmission::IdAndCategory;
    msg.callsign = "ABCD1234";

    auto decoded = round_trip(msg);

    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->msg.callsign, "ABCD1234");
}

TEST(WireRoundTrip, SquawkIsPaddedToFourDigits) {
    SbsMessage msg;
    msg.transmission = Transmission::SurveillanceId;

    msg.squawk = "112";
    auto short_squawk = round_trip(msg);
    ASSERT_TRUE(short_squawk.has_value());
    EXPECT_EQ(short_squawk->msg.squawk, "0112");

    msg.squawk = "0021";
    auto leading_zeros = round_trip(msg);
    ASSERT_TRUE(leading_zeros.has_value());
    EXPECT_EQ(leading_zeros->msg.squawk, "0021");

    msg.squawk = "7700";
    auto full = round_trip(msg);
    ASSERT_TRUE(full.has_value());
    EXPECT_EQ(full->msg.squawk, "7700");
}

TEST(WireRoundTrip, EveryTransmissionType) {
    for (std::uint8_t type = 1; type <= 8; ++type) {
        SbsMessage msg;
        msg.transmission = static_cast<Transmission>(type);

        auto decoded = round_trip(msg);

        ASSERT_TRUE(decoded.has_value());
        EXPECT_EQ(decoded->msg.transmission, static_cast<Transmission>(type));
    }
}

TEST(WireDecode, RejectsWrongSize) {
    std::array<std::uint8_t, kPacketSize - 1> too_short {};
    std::array<std::uint8_t, kPacketSize + 1> too_long {};
    std::array<std::uint8_t, 0> empty {};

    EXPECT_FALSE(decode(too_short).has_value());
    EXPECT_FALSE(decode(too_long).has_value());
    EXPECT_FALSE(decode(empty).has_value());
}

TEST(WireDecode, RejectsWrongVersion) {
    SbsMessage msg = make_full_message();
    Header header = make_header(msg.transmission);
    auto bytes = encode(&header, &msg);

    bytes[17] = kVersion + 1;

    EXPECT_FALSE(decode(bytes).has_value());
}

TEST(WireDecode, RejectsMessageTypeZeroAndNine) {
    SbsMessage msg = make_full_message();
    Header header = make_header(msg.transmission);
    auto bytes = encode(&header, &msg);

    bytes[16] = 0;
    EXPECT_FALSE(decode(bytes).has_value());

    bytes[16] = 9;
    EXPECT_FALSE(decode(bytes).has_value());
}

TEST(WireFile, EveryLineInSampleRoundTrips) {
    std::ifstream file(SBS_SAMPLE_PATH);
    ASSERT_TRUE(file.is_open());

    std::string line;
    std::size_t count {};
    while (std::getline(file, line)) {
        auto parsed = parse_sbs(line);
        ASSERT_TRUE(parsed.has_value()) << line;

        auto decoded = round_trip(*parsed);
        ASSERT_TRUE(decoded.has_value()) << line;

        EXPECT_EQ(decoded->msg.transmission, parsed->transmission) << line;
        EXPECT_EQ(decoded->msg.icao, parsed->icao) << line;
        EXPECT_EQ(decoded->msg.callsign, parsed->callsign) << line;
        EXPECT_EQ(decoded->msg.altitude_ft, parsed->altitude_ft) << line;
        EXPECT_EQ(decoded->msg.ground_speed_kt, parsed->ground_speed_kt) << line;
        EXPECT_EQ(decoded->msg.track_deg, parsed->track_deg) << line;
        EXPECT_EQ(decoded->msg.vertical_rate_fpm, parsed->vertical_rate_fpm) << line;
        EXPECT_EQ(decoded->msg.alert, parsed->alert) << line;
        EXPECT_EQ(decoded->msg.emergency, parsed->emergency) << line;
        EXPECT_EQ(decoded->msg.spi, parsed->spi) << line;
        EXPECT_EQ(decoded->msg.on_ground, parsed->on_ground) << line;

        EXPECT_EQ(decoded->msg.lat_deg.has_value(), parsed->lat_deg.has_value()) << line;
        if (decoded->msg.lat_deg && parsed->lat_deg) {
            EXPECT_NEAR(*decoded->msg.lat_deg, *parsed->lat_deg, 1e-7) << line;
        }
        EXPECT_EQ(decoded->msg.lon_deg.has_value(), parsed->lon_deg.has_value()) << line;
        if (decoded->msg.lon_deg && parsed->lon_deg) {
            EXPECT_NEAR(*decoded->msg.lon_deg, *parsed->lon_deg, 1e-7) << line;
        }

        EXPECT_EQ(decoded->msg.squawk.has_value(), parsed->squawk.has_value()) << line;
        if (decoded->msg.squawk && parsed->squawk) {
            EXPECT_EQ(std::stoi(*decoded->msg.squawk), std::stoi(*parsed->squawk)) << line;
            EXPECT_EQ(decoded->msg.squawk->size(), 4u) << line;
        }

        ++count;
    }
    EXPECT_GT(count, 0u);
}
