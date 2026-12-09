#include "tcp_client.hpp"

#include <network_common.hpp>

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <system_error>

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

TcpClient::TcpClient() = default;

TcpClient::TcpClient(const std::string& host, std::uint16_t port)
    : TcpClient()
{
    connect(host, port);
}

TcpClient::TcpClient(std::intptr_t accepted_handle)
    : TcpSocket(accepted_handle)
{
}

void TcpClient::connect(const std::string& host, std::uint16_t port)
{
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1)
    {
        throw std::runtime_error("Invalid IPv4 address: " + host);
    }

    const int rv = ::connect(
        static_cast<socket_t>(native_handle()),
        reinterpret_cast<sockaddr*>(&addr),
        sizeof(addr));

    if (rv == -1)
    {
        throw std::runtime_error("Error connecting to server: " + last_error_message());
    }
}