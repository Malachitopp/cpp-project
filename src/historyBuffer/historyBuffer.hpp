#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "wire/wire.hpp"

using PacketBytes = std::array<std::uint8_t, kPacketSize>;

class HistoryBuffer
{
private:
    struct Slot
    {
        bool filled {false};
        std::uint64_t sequenceNumber {};
        PacketBytes bytes {};
    };

    std::vector<Slot> buf_;
    const std::size_t max_size_;

public:
    explicit HistoryBuffer(std::size_t size)
        : buf_(size),
          max_size_(size == 0 ? 1 : size) 
        {}

    void store(std::uint64_t seq, const PacketBytes& bytes) {
        auto& slot = buf_[seq % max_size_];
        slot.filled = true;
        slot.sequenceNumber = seq;
        slot.bytes = bytes;
    }

    std::optional<PacketBytes> find(std::uint64_t seq) const {
        const auto& slot = buf_[seq % max_size_];
        if ( slot.sequenceNumber == seq && slot.filled ) {
            return slot.bytes;
        }
        return std::nullopt;
    }

    std::size_t capacity() const {
        return max_size_;
    }
};
