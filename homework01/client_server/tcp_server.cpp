#include "tcp_server.hpp"

#include <network_common.hpp>

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace
{
    std::string last_error_message()
    {
#ifdef _WIN32
        return std::system_category().message(WSAGetLastError());
#else
        return std::strerror(errno);
#endif
    }
} // namespace

TcpServer::TcpServer() = default;

TcpServer::TcpServer(std::uint16_t port, const std::string& address)
    : TcpServer()
{
    bind(address, port);
    listen();
}

void TcpServer::bind(const std::string& address, std::uint16_t port)
{
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
    {
        throw std::runtime_error("Invalid IPv4 address: " + address);
    }

    const int rv = ::bind(
        static_cast<socket_t>(native_handle()),
        reinterpret_cast<sockaddr*>(&addr),
        sizeof(addr));

    if (rv == -1)
    {
        throw std::runtime_error("Error binding socket: " + last_error_message());
    }
}

void TcpServer::listen(int backlog)
{
    const int rv = ::listen(
        static_cast<socket_t>(native_handle()),
        backlog);

    if (rv == -1)
    {
        throw std::runtime_error("Error listening socket: " + last_error_message());
    }
}

TcpClient& TcpServer::accept()
{
    socket_t client_socket = ::accept(
        static_cast<socket_t>(native_handle()),
        nullptr,
        nullptr);

    if (client_socket == INVALID_SOCKET)
    {
        throw std::runtime_error("Error accepting client: " + last_error_message());
    }

    TcpClient accepted(static_cast<std::intptr_t>(client_socket));
    connection_ = std::move(accepted);

    return *connection_;
}

void TcpServer::send(const std::string& data)
{
    if (!connection_)
    {
        throw std::logic_error("No accepted client");
    }

    connection_->send(data);
}

void TcpServer::send(const std::vector<std::uint8_t>& data)
{
    if (!connection_)
    {
        throw std::logic_error("No accepted client");
    }

    connection_->send(data);
}

std::string TcpServer::receive(std::size_t max_size)
{
    if (!connection_)
    {
        throw std::logic_error("No accepted client");
    }

    return connection_->receive(max_size);
}

std::vector<std::uint8_t> TcpServer::receive_bytes(std::size_t max_size)
{
    if (!connection_)
    {
        throw std::logic_error("No accepted client");
    }

    return connection_->receive_bytes(max_size);
}