#include <asm-generic/socket.h>
#include <optional>
#include <sys/socket.h> 
#include <netinet/in.h> 
#include "wire/wire.hpp"
#include <stdio.h>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <arpa/inet.h>



int main(int argc, char* argv[]) {

    if (argc != 3) {
        std::cerr << "usage: receiver <group address> <port>\n";
        return 1;
    }

    const char* address = argv[1];

    const char* portEnd = argv[2] + std::strlen(argv[2]);
    std::uint16_t port {};
    auto [ptr, ec] = std::from_chars(argv[2], portEnd, port);
    if (ec != std::errc{} || ptr != portEnd) {
        std::cerr << "invalid port: " << argv[2] << '\n';
        return 1;
    }

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd == -1) {
        std::perror("socket");
        return 1;
    }

    int val {1};
    int* valptr = &val; 
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, valptr, sizeof(val)) == -1) {
        std::perror("setsockopt SO_REUSEADDR");
        return 1;
    }

    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY); 

    auto bindVal = bind(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
    if ( bindVal == -1 ) { std::perror("bind"); return 1;}
  
    ip_mreq mreq {};
    mreq.imr_interface.s_addr = htonl(INADDR_ANY);
    if (inet_pton(AF_INET, address, &mreq.imr_multiaddr) != 1) {
        std::cerr << "invalid group address: " << address << '\n';
        return 1;
    }
    if (setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) == -1) {
        std::perror("setsockopt IP_ADD_MEMBERSHIP");
        return 1;
    }
    
    std::array<std::uint8_t, 1500> bytes; 
    
    std::uint64_t expectedSN {};
    size_t gaps {};
    size_t received {};
    size_t bad {};
    const size_t reportInterval = 1000;


    while (true) {
        auto n = recvfrom(fd, bytes.data(), sizeof(bytes), 0, nullptr,nullptr);

        if (n == -1) { std::perror("recvfrom"); return 1;}

        auto packet = decode(std::span<const std::uint8_t>(bytes.data(), n));

        if (packet == std::nullopt) {
            ++bad;
            std::cout << "bad packet: " << n << " bytes\n";
            continue;
        }

        ++received;

        if  ( expectedSN != 0 && packet->header.sequenceNumber > expectedSN ) {
            auto missed = packet->header.sequenceNumber - expectedSN;
            gaps += missed;
            std::cout << "gap: expected " << expectedSN
                      << ", got " << packet->header.sequenceNumber
                      << ", missed " << missed << '\n';
        }

        if (received % reportInterval == 0) {
            std::cout << "received: " << received
                      << "  missed: " << gaps
                      << "  bad: " << bad
                      << "  last sequence: " << packet->header.sequenceNumber << std::endl;
        }

        expectedSN = packet->header.sequenceNumber + 1;
    }
    







    


    
    
}
