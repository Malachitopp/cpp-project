#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>

inline std::optional<std::uint16_t> parse_port(const char* text) {
    const char* end = text + std::strlen(text);
    std::uint16_t port {};
    auto [ptr, ec] = std::from_chars(text, end, port);
    if (ec != std::errc{} || ptr != end) {
        std::cerr << "invalid port: " << text << '\n';
        return std::nullopt;
    }
    return port;
}

inline std::optional<sockaddr_in> parse_endpoint(const char* address, const char* port) {
    auto parsedPort = parse_port(port);
    if (!parsedPort) { return std::nullopt; }

    sockaddr_in endpoint {};
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = htons(*parsedPort);
    if (inet_pton(AF_INET, address, &endpoint.sin_addr) != 1) {
        std::cerr << "invalid address: " << address << '\n';
        return std::nullopt;
    }
    return endpoint;
}
