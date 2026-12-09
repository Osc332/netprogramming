#pragma once

#include "tcp_socket.hpp"

#include <cstdint>
#include <string>

class TcpServer;

class TcpClient : private TcpSocket
{
public:
    TcpClient();
    explicit TcpClient(const std::string& host, std::uint16_t port);
    ~TcpClient() = default;

    TcpClient(const TcpClient&) = delete;
    TcpClient& operator=(const TcpClient&) = delete;

    TcpClient(TcpClient&&) noexcept = default;
    TcpClient& operator=(TcpClient&&) noexcept = default;

    using TcpSocket::send;
    using TcpSocket::receive;
    using TcpSocket::receive_bytes;
    using TcpSocket::close;

    void connect(const std::string& host, std::uint16_t port);

private:
    friend class TcpServer;

    explicit TcpClient(std::intptr_t accepted_handle);
};