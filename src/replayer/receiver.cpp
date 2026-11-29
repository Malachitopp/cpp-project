#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <string>
#include <cstring>
#include <charconv>
#include <string_view>
#include "sbs.hpp"
#include <chrono> 
#include <wire/wire.hpp>
#include "historyBuffer/historyBuffer.hpp"

namespace {

bool publish(int fd, const sockaddr_in& dest, std::uint64_t& sequenceNumber, const SbsMessage& message, HistoryBuffer& history) {
    Header header;
    header.sequenceNumber = sequenceNumber;

    auto sinceEpoch = std::chrono::steady_clock::now().time_since_epoch();
    auto sinceEpochNanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(sinceEpoch);

    header.timestamp = sinceEpochNanoseconds.count();
    header.messageType = static_cast<std::uint8_t>(message.transmission);
    header.version = kVersion;

    auto packet = encode(&header, &message);

    auto bytes = sendto(fd, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*> (&dest), sizeof(dest));
    if (bytes == -1) {
        std::perror("sendto");
        return false;
    }

    history.store( sequenceNumber, packet);

    ++sequenceNumber;
    return true;
}

}

int main(int argc, char* argv[]) {

    if (argc != 5) {
        std::cerr << "usage: publisher <ip> <port> <destination ip> <destination port>\n";
        return 1;
    }

    const char* port_end = argv[2] + std::strlen(argv[2]);
    std::uint16_t port {};
    auto [ptr, ec] = std::from_chars(argv[2], port_end, port);
    if (ec != std::errc{} || ptr != port_end) {
        std::cerr << "invalid port: " << argv[2] << '\n';
        return 1;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        std::perror("socket");
        return 1;
    }

    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (inet_pton(AF_INET, argv[1], &addr.sin_addr) <= 0) {
        std::cerr << "invalid address: " << argv[1] << '\n';
        return 1;
    }

    if (connect(fd, reinterpret_cast<const sockaddr*> (&addr), sizeof(addr)) == -1) {
        std::perror("connect");
        return 1;
    }

    char buffer[4096];
    ssize_t n {};
    std::string msg;
    long nopt {};
    long msgCount {};
    
    uint64_t sequenceNumber {};
    


    // UDP socket creation 
    
    auto fdUDP = socket(AF_INET, SOCK_DGRAM, 0);
    if (fdUDP == -1) {
        std::perror("UDP socket");
        return 1;
    }
    const char* udpPortEnd = argv[4] + std::strlen(argv[4]);
    std::uint16_t udpPort {};
    auto [udpPtr, udpEc] = std::from_chars(argv[4], udpPortEnd, udpPort);
    if (udpEc != std::errc{} || udpPtr != udpPortEnd) {
        std::cerr << "invalid UDP port: " << argv[4] << '\n';
        return 1;
    }

    sockaddr_in UDPdest {};
    UDPdest.sin_family = AF_INET;
    UDPdest.sin_port = htons(udpPort);
    
    if (inet_pton(AF_INET, argv[3], &UDPdest.sin_addr) <= 0) {
        std::cerr << "invalid UDP address: " << argv[3] << '\n';
        return 1;
    }

    HistoryBuffer history(65536);

    while ( true ) {
        n = recv(fd, buffer, sizeof(buffer) , 0);
        if ( n <= 0 ) { break; }

        msg.append(buffer, n);

        std::size_t pos = msg.find('\n');
        while ( pos != std::string::npos ) {
            auto line = msg.substr( 0, pos );
            auto message =  parse_sbs(line);
            if (!message) { ++nopt; }
            else {
                ++msgCount;
                if (!publish(fdUDP, UDPdest, sequenceNumber, *message, history)) { return 1; }
            }

            msg.erase(0, pos + 1);

            pos = msg.find('\n');
        }
    }
    if ( !msg.empty() && n == 0 ) {
        auto message = parse_sbs(msg);
        if (!message) { ++nopt; }
        else {
            ++msgCount;
            if (!publish(fdUDP, UDPdest, sequenceNumber, *message, history)) { return 1; }
        }
    }

    if (n == -1) { std::perror("recv"); }

    std::cout << "parsed: " << msgCount << '\n'
              << "failed: " << nopt << '\n'
              << "total:  " << msgCount + nopt << '\n';

    close(fd);
    close(fdUDP);
}
