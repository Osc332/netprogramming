#pragma once

#include "tcp_client.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class TcpServer : private TcpSocket
{
public:
    TcpServer();
    explicit TcpServer(std::uint16_t port, const std::string& address = "0.0.0.0");
    ~TcpServer() = default;

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    TcpServer(TcpServer&&) noexcept = default;
    TcpServer& operator=(TcpServer&&) noexcept = default;

    void bind(const std::string& address, std::uint16_t port);
    void listen(int backlog = 16);

    TcpClient& accept();

    void send(const std::string& data);
    void send(const std::vector<std::uint8_t>& data);

    std::string receive(std::size_t max_size = 4096);
    std::vector<std::uint8_t> receive_bytes(std::size_t max_size = 4096);

    using TcpSocket::close;

private:
    std::optional<TcpClient> connection_;
};