#include <asm-generic/socket.h>
#include <optional>
#include <sys/socket.h> 
#include <netinet/in.h> 
#include "wire/wire.hpp"
#include "net/endpoint.hpp"
#include <stdio.h>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <arpa/inet.h>
#include <unistd.h>

bool read_n(size_t size,std::uint8_t* buffer, int fd) {
    int counter {};

    while (counter < size) {
        auto n = recv(fd, buffer + counter, size - counter, 0);
        if ( n == -1 || n == 0 ) {
            return false;
        }
        counter += n;
    }

    return true;
        
}



int main(int argc, char* argv[]) {

    if (argc != 5) {
        std::cerr << "usage: feed_receiver <group address> <port> <publisher ip> <resend port>\n";
        return 1;
    }

    auto group = parse_endpoint(argv[1], argv[2]);
    if (!group) { return 1; }

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd == -1) {
        std::perror("socket");
        return 1;
    }

    int val {1};
    int* valptr = &val; 
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, valptr, sizeof(val)) == -1) {
        std::perror("setsockopt SO_REUSEADDR");
        close(fd);
        return 1;
    }

    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = group->sin_port;
    addr.sin_addr.s_addr = htonl(INADDR_ANY); 

    auto bindVal = bind(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
    if ( bindVal == -1 ) { std::perror("bind"); close(fd); return 1;}
    ip_mreq mreq {};
    mreq.imr_interface.s_addr = htonl(INADDR_ANY);
    mreq.imr_multiaddr = group->sin_addr;
    if (setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) == -1) {
        std::perror("setsockopt IP_ADD_MEMBERSHIP");
        close(fd);
        return 1;
    }
    
    std::array<std::uint8_t, 1500> bytes; 
    
    std::uint64_t expectedSN {};
    size_t gaps {};
    size_t received {};
    size_t bad {};
    const size_t reportInterval = 1000;
    
    auto resendGroup = parse_endpoint(argv[3], argv[4]);
    if (!resendGroup) {
        close(fd);
        return 1;
    }

    auto ResendFD = socket(AF_INET, SOCK_STREAM, 0);
    if (ResendFD == -1) {
        std::perror("resend socket");
        close(fd);
        return 1;
    }

    if (connect(ResendFD, reinterpret_cast<const sockaddr*>(&*resendGroup), sizeof(*resendGroup)) == -1) {
        std::perror("resend connect");
        close(fd);
        close(ResendFD);
        return 1;
    }




    while (true) {
        auto n = recvfrom(fd, bytes.data(), sizeof(bytes), 0, nullptr,nullptr);

        if (n == -1) { std::perror("recvfrom"); close(fd); close(ResendFD); return 1;}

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
            ResendRequest request;
            request.SN = expectedSN;
            request.count = static_cast<std::uint16_t>(std::min<std::uint64_t>(missed, 65535));
            


            auto resendMSG = encode_resend_request(request);
            if (send(ResendFD, resendMSG.data(), resendMSG.size(), 0) == -1) {
                std::perror("resend send");
                close(fd);
                close(ResendFD);
                return 1;
                
            }
            std::array<std::uint8_t, kResendCountSize> countBuffer;
            std::array<std::uint8_t, kPacketSize> packetBuffer;
            
            bool countFilled = read_n(kResendCountSize, countBuffer.data(), ResendFD);

            std::uint16_t count {};
            if (countFilled) {
                count |= countBuffer[0] << 8;
                count |= countBuffer[1];
            } else { 
                std::cerr << "resend: publisher closed the connection \n";
                close(fd);
                close(ResendFD);
                return 1;
            }
            
            size_t recoveredPackets {};
            for (int i {}; i < count;  i++) {
                bool packetFilled = read_n(kPacketSize, packetBuffer.data(), ResendFD);
                if (!packetFilled) {
                    std::cerr << "resend: publisher closed the connection \n";
                    close(fd);
                    close(ResendFD);
                    return 1;
                }
                auto something = decode(packetBuffer);
                ++recoveredPackets;
            }
            std::cout << recoveredPackets << '\n';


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
