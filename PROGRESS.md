# Progress and context

Last updated: 28 November 2026. Read this with [PLAN.md](PLAN.md) (the overall plan) and [NetworkProtocolDesign.md](NetworkProtocolDesign.md) (the wire format tables).

## Where the project is

| Stage (from PLAN.md) | Status |
| --- | --- |
| 0. Setup | Done |
| 1. Decode and replay | Done |
| 2. Multicast feed | In progress: wire format, encode, decode and the publisher's UDP send are done. The feed receiver, the switch to multicast, and the network namespace test are not. |
| 3 onwards | Not started |

**Next task: write the feed receiver** (see "Next steps" below).

## How the programs fit together

```
replayer ──TCP, SBS text──► publisher ──UDP, 53-byte binary──► feed receiver
sender.cpp                  receiver.cpp                        (not written yet)
                            parse_sbs + encode                  decode + gap check
```

- The **replayer** is the TCP server (`bind`, `listen`, `accept`). It stands in for `dump1090`, which serves SBS lines on a port.
- The **publisher** is the TCP client (`connect`). It also owns a UDP socket and sends one encoded packet per parsed message.
- The file names are misleading: `receiver.cpp` builds `publisher` and `sender.cpp` builds `replayer`. Renaming them to match is still to do.

## Files

| File | What it is |
| --- | --- |
| `src/sbs.hpp`, `src/sbs.cpp` | `SbsMessage` struct and `parse_sbs`, which turns one SBS text line into the struct |
| `src/wire/wire.hpp`, `src/wire/wire.cpp` | Wire format: `Header`, `Packet`, size constants, `encode`, `decode` |
| `src/replayer/sender.cpp` | `replayer`: serves a capture file over TCP at a paced rate |
| `src/replayer/receiver.cpp` | `publisher`: TCP in, parse, encode, UDP out |
| `tests/sbs_test.cpp` | 15 parser tests |
| `tests/wire_test.cpp` | 14 wire format tests |
| `data/modes1.sbs` | Capture, 242,561 lines, one aircraft (`4D2023`) |
| `tests/data/sample.sbs` | 156-line sample used by the tests |

## Commands

```
cmake -S . -B build && cmake --build build
ctest --test-dir build

./build/replayer <file> <port> <speed>
./build/publisher <source ip> <source port> <destination ip> <destination port>
```

Example run, in two terminals (start the replayer first):

```
./build/replayer data/modes1.sbs 30003 1
./build/publisher 127.0.0.1 30003 127.0.0.1 5000
```

The replayer sends 200 lines per second multiplied by `<speed>`.

## Wire format (version 1)

One message per UDP datagram, always 53 bytes, all integers big endian. Fields are written one at a time into a byte array, never by copying a struct.

**Header, 18 bytes**

| Offset | Size | Type | Field |
| --- | --- | --- | --- |
| 0 | 8 | uint64 | sequence number, starts at 0, plus one per packet sent |
| 8 | 8 | uint64 | timestamp, nanoseconds from `steady_clock`, taken just before sending |
| 16 | 1 | uint8 | message type, the SBS transmission type 1 to 8 |
| 17 | 1 | uint8 | version, `kVersion` = 1 |

**Body, 35 bytes** (offsets are within the body; add 18 for the position in the packet)

| Offset | Size | Type | Field |
| --- | --- | --- | --- |
| 0 | 4 | uint32 | ICAO address |
| 4 | 2 | uint16 | presence bitmask, one bit per optional field |
| 6 | 4 | int32 | altitude, feet |
| 10 | 2 | uint16 | ground speed, knots, rounded |
| 12 | 2 | uint16 | track, degrees, rounded |
| 14 | 4 | int32 | latitude, degrees × 10⁷ |
| 18 | 4 | int32 | longitude, degrees × 10⁷ |
| 22 | 2 | int16 | vertical rate, feet per minute |
| 24 | 8 | char[8] | callsign, padded with spaces |
| 32 | 2 | uint16 | squawk, as a decimal number |
| 34 | 1 | uint8 | flag values |

**Presence bitmask bits:** 0 altitude, 1 ground speed, 2 track, 3 lat, 4 lon, 5 vertical rate, 6 callsign, 7 squawk, 8 alert, 9 emergency, 10 spi, 11 on_ground.

**Flag value bits:** 0 alert, 1 emergency, 2 spi, 3 on_ground. A flag's presence is in the bitmask and its true/false value is in the flags byte.

**Rules**

- An absent field is written as zeros and its bit is left off. Encode and decode always write or read every field so the offset stays aligned, and only the assignment depends on the bit.
- Decode returns `std::nullopt` for a buffer that isn't exactly `kPacketSize`, a version other than `kVersion`, or a message type outside 1 to 8.

## Design decisions and why

| Decision | Reason |
| --- | --- |
| 64-bit sequence number | A 32-bit counter wraps in about 6 hours at 1000× replay, and wrap handling complicates gap detection |
| 64-bit timestamp | 32 bits of nanoseconds lasts 4.3 seconds; latency measurements need µs or ns |
| Version byte, no magic number | The format will change in later stages, and a stale binary would otherwise decode garbage silently. Stray packets from other programs aren't a risk on this setup |
| One shared body with a presence bitmask | Fields can be missing even within one message type (the capture has `MSG,3` lines with altitude but no position), so per-type layouts would need presence bits anyway |
| ICAO in the body, not the header | The header describes the packet; a future heartbeat has a header but no aircraft |
| Lat and lon as scaled int32 | 4 bytes instead of 8, about 1 cm precision |
| Squawk sent as a number | 2 bytes. Decode always formats it as 4 digits, so `"112"` comes back as `"0112"`. Accepted as the feed's normal form |
| One message per datagram | Simplest and lowest latency. Opportunistic batching is a possible later change, to be measured in Stage 8 |
| Free functions, not a class | Encode and decode hold no state |

## Known limits and loose ends

- **`CMakeLists.txt` still lists `src/udp_sender.cpp` and `src/udp_receiver.cpp`, which have been deleted** (the deletion is not committed). A full build fails until lines 14 and 15 are removed. The old `udp_receiver.cpp` is the natural starting point for the feed receiver and is still in git: `git show HEAD:src/udp_receiver.cpp`.
- Vertical rate is limited to ±32,767 ft/min on the wire; a larger value would wrap.
- A squawk that isn't all digits is sent as 0. `parse_sbs` doesn't validate squawk contents.
- `encode` takes pointers (`const Header*`, `const SbsMessage*`); references would rule out null.
- `encode` writes the message type and version from the `Header` the caller fills in, so a caller can set them wrong. The publisher's `publish` function sets both correctly.
- The helper `bitmap` in `wire.cpp` would be clearer as something like `set_if_present`.
- `Header` uses camelCase (`sequenceNumber`) while `SbsMessage` uses snake_case (`altitude_ft`).
- The replayer dies from `SIGPIPE` if the publisher disconnects mid-replay. Fix: pass `MSG_NOSIGNAL` to `send`. Deliberately skipped for now.
- `msg.erase(0, pos + 1)` in the publisher shifts the whole buffer on every line. Fine for now, relevant for throughput in Stage 4.
- The spelling "squark" in `NetworkProtocolDesign.md` should be "squawk".

## Next steps

### 1. Feed receiver (plain UDP on localhost first)

A new program, linked to `airtrack_core`, added to `CMakeLists.txt` with `add_executable` and `target_link_libraries`.

Setup, once:

1. Take the port from the command line, parsed with `std::from_chars`.
2. Create a `SOCK_DGRAM` socket.
3. `bind` it to `INADDR_ANY` and that port.

Loop, once per datagram:

1. `recvfrom` into a `std::array<std::uint8_t, 1500>`. Larger than 53 on purpose, so an oversized datagram is seen whole and rejected by length instead of being cut down to look valid.
2. Call `decode(std::span<const std::uint8_t>(buffer.data(), n))`.
3. If decode returns nothing, count a bad packet and continue.
4. Check the sequence number against the one expected next:
   - equal: normal
   - greater: packets were lost; add the difference to a missed count and report it
   - less: duplicate or out of order; count separately
   - then set expected to this number plus one
   - accept whatever the first packet's number is

Stopping: UDP has no end-of-stream. Either print a running summary every few thousand packets, or set `SO_RCVTIMEO` so `recvfrom` returns -1 after a few quiet seconds and the totals can be printed.

Check: at 1× replay there should be no gaps. Raise the speed until gaps appear; that is the kernel receive buffer overflowing, which Stage 4 addresses.

### 2. Switch to multicast

- Publisher: send to a group address in `239.x.x.x` (already possible through the command line), and set `IP_MULTICAST_TTL` and `IP_MULTICAST_LOOP`.
- Receiver: join the group with `setsockopt(..., IP_ADD_MEMBERSHIP, ...)`.

### 3. Network namespaces

Run the receiver in a separate namespace so the two programs behave like two machines. Stage 2 is done when that receiver counts every packet and reports any sequence gap.

### 4. Then Stage 3

Recovery: a history buffer and TCP resend service in the publisher, gap repair in the receiver. A heartbeat message (header only, message type above 8, carrying the latest sequence number) belongs here, so a receiver can tell a quiet feed from a dead one and can notice when the last packet before a quiet period was lost.

## Concepts covered so far

For reference when picking the work back up:

- **Sockets:** file descriptors; listening socket versus connected socket; `sockaddr_in`; `htons` and network byte order; `inet_pton`; `SO_REUSEADDR`.
- **TCP is a byte stream:** no message boundaries, so the receiver appends to an accumulator and splits on `\n`; `recv` returning 0 means the peer closed; `send` can accept fewer bytes than asked, so it needs a loop.
- **UDP is datagrams:** boundaries are kept, `sendto` sends all or nothing, packets can be lost or reordered, hence the sequence number.
- **Sizes:** 1,472 bytes is the largest UDP payload that avoids fragmentation on Ethernet; 65,507 is the absolute maximum; 576 is the IPv4 minimum reassembly size.
- **Binary encoding:** fixed-width integer types; splitting a number into bytes with `>>` and `& 0xFF`; joining bytes with `<<` and `|`; casting to the result type before a large shift.
- **Bitmasks:** `1 << n` names a bit, `|=` switches it on, `&` tests it.
- **C++ pieces:** `std::optional`, `std::string_view`, `std::span`, `std::array`, `std::from_chars`, `static_cast` for enums and signedness, references versus pointers, anonymous namespaces, `std::chrono`.

## Working preferences

- This is a learning project. The default is guidance and review, with the code written by hand. Repetitive or boilerplate code has been written on request.
- No comments in code written for this project; explanations go in the conversation.
