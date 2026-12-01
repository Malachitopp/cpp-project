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
#include <sys/epoll.h> 
#include <vector>
#include "net/endpoint.hpp"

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

    if (argc != 6) {
        std::cerr << "usage: publisher <ip> <port> <destination ip> <destination port> <resend port>\n";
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
        close(fd);
        return 1;
    }

    if (connect(fd, reinterpret_cast<const sockaddr*> (&addr), sizeof(addr)) == -1) {
        std::perror("connect");
        close(fd);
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
        close(fd);
        return 1;
    }
    const char* udpPortEnd = argv[4] + std::strlen(argv[4]);
    std::uint16_t udpPort {};
    auto [udpPtr, udpEc] = std::from_chars(argv[4], udpPortEnd, udpPort);
    if (udpEc != std::errc{} || udpPtr != udpPortEnd) {
        std::cerr << "invalid UDP port: " << argv[4] << '\n';
        close(fd);
        close(fdUDP);
        return 1;
    }

    sockaddr_in UDPdest {};
    UDPdest.sin_family = AF_INET;
    UDPdest.sin_port = htons(udpPort);
    
    if (inet_pton(AF_INET, argv[3], &UDPdest.sin_addr) <= 0) {
        std::cerr << "invalid UDP address: " << argv[3] << '\n';
        close(fd);
        close(fdUDP);
        return 1;
    }

    HistoryBuffer history(65536);

    auto ResendFD = socket(AF_INET, SOCK_STREAM, 0);
    if (ResendFD == -1) {
        std::perror("resend socket");
        close(fd);
        close(fdUDP);
        return 1;
    }

    auto ResendPort = parse_port(argv[5]);
    if (!ResendPort) {
        close(fd);
        close(fdUDP);
        close(ResendFD);
        return 1;
    }

    sockaddr_in ResendGroup {};
    ResendGroup.sin_family = AF_INET;
    ResendGroup.sin_port = htons(*ResendPort);
    ResendGroup.sin_addr.s_addr = htonl(INADDR_ANY);

    int val {1};
    

    if (setsockopt(ResendFD, SOL_SOCKET, SO_REUSEADDR, &val, sizeof(val)) == -1) {
        std::perror("resend setsockopt");
        close(fd);
        close(fdUDP);
        close(ResendFD);
        return 1;
    }

    if (bind(ResendFD, reinterpret_cast<const sockaddr*> (&ResendGroup), sizeof(ResendGroup)) == -1) {
        std::perror("resend bind");
        close(fd);
        close(fdUDP);
        close(ResendFD);
        return 1;
    }

    if (listen(ResendFD, 8) == -1) {
        std::perror("resend listen");
        close(fd);
        close(fdUDP);
        close(ResendFD);
        return 1;
    }

    int epfd = epoll_create1(EPOLL_CLOEXEC);
    if (epfd == -1) {
        std::perror("epoll_create1");
        close(fd);
        close(fdUDP);
        close(ResendFD);
        return 1;
    }

    epoll_event event {};
    event.events = EPOLLIN;

    event.data.fd = fd;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &event) == -1) {
        std::perror("epoll_ctl replayer");
        close(fd);
        close(fdUDP);
        close(ResendFD);
        close(epfd);
        return 1;
    }

    event.data.fd = ResendFD;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, ResendFD, &event) == -1) {
        std::perror("epoll_ctl resend");
        close(fd);
        close(fdUDP);
        close(ResendFD);
        close(epfd);
        return 1;
    }

    constexpr int kMaxEvents = 16; 
    epoll_event events[kMaxEvents];
    std::array<std::uint8_t, kResendRequestSize> resendBuffer;

    
    bool running = true;
    while ( running ) {
        int ready = epoll_wait(epfd, events, kMaxEvents, -1);
        if (ready == -1) {
            std::perror("epoll_wait");
            break;
        }

        for (int i {}; i < ready; ++i) {
            if (events[i].data.fd ==fd ) {
                n = recv(fd, buffer, sizeof(buffer) , 0);
                if ( n <= 0 ) { running = false; break; }

                msg.append(buffer, n);

                std::size_t pos = msg.find('\n');
                while ( pos != std::string::npos ) {
                    auto line = msg.substr( 0, pos );
                    auto message =  parse_sbs(line);
                if (!message) { ++nopt; }
                else {
                     ++msgCount;
                      if (!publish(fdUDP, UDPdest, sequenceNumber, *message, history)) { close(fd); close(fdUDP); close(ResendFD); close(epfd); return 1; }
                }

                msg.erase(0, pos + 1);

                pos = msg.find('\n');
                }
            // new fd wants to connect to epoll  
            } else if (events[i].data.fd == ResendFD ) {
                int ResendClient = accept(ResendFD, nullptr, nullptr);
                if (ResendClient == -1) {
                    std::perror("resend accept");
                    continue;
                }

                event.data.fd = ResendClient;
                if (epoll_ctl(epfd, EPOLL_CTL_ADD, ResendClient, &event) == -1) {
                    std::perror("epoll_ctl receiver");
                    close(ResendClient);
                }
            } else {
                int receiver = events[i].data.fd;

                auto got = recv(receiver, resendBuffer.data(), resendBuffer.size(), 0);
                if (got <= 0) {
                    close(receiver);
                    continue;
                }

                auto request = decode_resend_request(std::span<const std::uint8_t>(resendBuffer.data(), static_cast<std::size_t>(got)));
                if (!request) {
                    close(receiver);
                    continue;
                }

                std::vector<std::uint8_t> reply(kResendCountSize);
                std::uint16_t found {};
                for (std::uint16_t k {}; k < request->count; ++k) {
                    auto packet = history.find(request->SN + k);
                    if (packet) {
                        reply.insert(reply.end(), packet->begin(), packet->end());
                        ++found;
                    }
                }
                reply[0] = static_cast<std::uint8_t>(found >> 8);
                reply[1] = static_cast<std::uint8_t>(found & 0xff);

                std::size_t sent {};
                while (sent < reply.size()) {
                    auto bytes = send(receiver, reply.data() + sent, reply.size() - sent, MSG_NOSIGNAL);
                    if (bytes == -1) {
                        std::perror("resend send");
                        close(receiver);
                        break;
                    }
                    sent += static_cast<std::size_t>(bytes);
                }
            }
        }
    }

    if ( !msg.empty() && n == 0 ) {
        auto message = parse_sbs(msg);
        if (!message) { ++nopt; }
        else {
            ++msgCount;
            if (!publish(fdUDP, UDPdest, sequenceNumber, *message, history)) { close(fd); close(fdUDP); close(ResendFD); close(epfd); return 1; }
        }
    }

    if (n == -1) { std::perror("recv"); }

    std::cout << "parsed: " << msgCount << '\n'
              << "failed: " << nopt << '\n'
              << "total:  " << msgCount + nopt << '\n';

    close(fd);
    close(fdUDP);
    close(ResendFD);
    close(epfd);
}
