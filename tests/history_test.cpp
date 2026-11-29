#include <gtest/gtest.h>
#include "historyBuffer/historyBuffer.hpp"

#include <cstdint>

namespace {

PacketBytes make_packet(std::uint8_t marker) {
    PacketBytes bytes {};
    bytes.fill(marker);
    return bytes;
}

}

TEST(HistoryBuffer, StoredPacketIsFound) {
    HistoryBuffer history(8);
    history.store(3, make_packet(0xAB));

    auto found = history.find(3);

    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(*found, make_packet(0xAB));
}

TEST(HistoryBuffer, EmptyBufferFindsNothing) {
    HistoryBuffer history(8);

    EXPECT_FALSE(history.find(0).has_value());
    EXPECT_FALSE(history.find(5).has_value());
}

TEST(HistoryBuffer, SequenceZeroIsFoundOnceStored) {
    HistoryBuffer history(8);
    history.store(0, make_packet(0x11));

    auto found = history.find(0);

    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(*found, make_packet(0x11));
}

TEST(HistoryBuffer, NeverStoredSequenceIsNotFound) {
    HistoryBuffer history(8);
    history.store(1, make_packet(0x01));
    history.store(2, make_packet(0x02));

    EXPECT_FALSE(history.find(3).has_value());
    EXPECT_FALSE(history.find(100).has_value());
}

TEST(HistoryBuffer, SequenceSharingASlotIsNotFound) {
    HistoryBuffer history(4);
    history.store(1, make_packet(0x01));

    EXPECT_FALSE(history.find(5).has_value());
    EXPECT_FALSE(history.find(9).has_value());
}

TEST(HistoryBuffer, OldPacketsAreOverwritten) {
    HistoryBuffer history(4);
    for (std::uint64_t seq = 0; seq <= 5; ++seq) {
        history.store(seq, make_packet(static_cast<std::uint8_t>(seq)));
    }

    EXPECT_FALSE(history.find(0).has_value());
    EXPECT_FALSE(history.find(1).has_value());

    for (std::uint64_t seq = 2; seq <= 5; ++seq) {
        auto found = history.find(seq);
        ASSERT_TRUE(found.has_value()) << "sequence " << seq;
        EXPECT_EQ(*found, make_packet(static_cast<std::uint8_t>(seq)));
    }
}

TEST(HistoryBuffer, FindDoesNotRemoveThePacket) {
    HistoryBuffer history(4);
    history.store(2, make_packet(0x22));

    EXPECT_TRUE(history.find(2).has_value());
    EXPECT_TRUE(history.find(2).has_value());
}

TEST(HistoryBuffer, LargeSequenceNumbers) {
    HistoryBuffer history(65536);
    const std::uint64_t seq = 0x0000000100000007ULL;
    history.store(seq, make_packet(0x77));

    auto found = history.find(seq);

    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(*found, make_packet(0x77));
    EXPECT_FALSE(history.find(7).has_value());
}

TEST(HistoryBuffer, CapacityIsReported) {
    HistoryBuffer history(16);

    EXPECT_EQ(history.capacity(), 16u);
}
