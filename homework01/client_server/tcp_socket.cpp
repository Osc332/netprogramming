#include "tcp_socket.hpp"

#include <network_common.hpp>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <system_error>

namespace
{
    socket_t to_socket(std::intptr_t handle) noexcept
    {
        return static_cast<socket_t>(handle);
    }

    std::intptr_t to_handle(socket_t handle) noexcept
    {
        return static_cast<std::intptr_t>(handle);
    }

    std::string last_error_message()
    {
#ifdef _WIN32
        return std::system_category().message(WSAGetLastError());
#else
        return std::strerror(errno);
#endif
    }
} // namespace

TcpSocket::TcpSocket()
{
    start_wsa();

    socket_t sock = ::socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        stop_wsa();
        throw std::runtime_error("Error creating socket: " + last_error_message());
    }

    handle_ = to_handle(sock);
}

TcpSocket::TcpSocket(std::intptr_t native_handle)
{
    if (native_handle == -1)
    {
        throw std::invalid_argument("Invalid socket handle");
    }

    start_wsa();
    handle_ = native_handle;
}

TcpSocket::~TcpSocket()
{
    close();
    stop_wsa();
}

TcpSocket::TcpSocket(TcpSocket&& other) noexcept
    : handle_(other.handle_)
    , wsa_started_(other.wsa_started_)
{
    other.handle_ = -1;
    other.wsa_started_ = false;
}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept
{
    if (this != &other)
    {
        close();
        stop_wsa();

        handle_ = other.handle_;
        wsa_started_ = other.wsa_started_;

        other.handle_ = -1;
        other.wsa_started_ = false;
    }

    return *this;
}

void TcpSocket::start_wsa()
{
#ifdef _WIN32
    WSADATA wsaData{};
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
        throw std::runtime_error("WSAStartup failed");
    }
    wsa_started_ = true;
#endif
}

void TcpSocket::stop_wsa() noexcept
{
#ifdef _WIN32
    if (wsa_started_)
    {
        WSACleanup();
        wsa_started_ = false;
    }
#endif
}

void TcpSocket::send(const std::string& data)
{
    if (handle_ == -1)
    {
        throw std::runtime_error("Socket is not open");
    }

    const char* ptr = data.data();
    std::size_t left = data.size();

    while (left > 0)
    {
        const std::size_t max_chunk =
            static_cast<std::size_t>((std::numeric_limits<netsize_t>::max)());
        const std::size_t chunk = std::min(left, max_chunk);

        const ssize_t sent = ::send(
            to_socket(handle_),
            ptr,
            static_cast<netsize_t>(chunk),
            0);

        if (sent <= 0)
        {
            throw std::runtime_error("Error sending data: " + last_error_message());
        }

        ptr += sent;
        left -= static_cast<std::size_t>(sent);
    }
}

void TcpSocket::send(const std::vector<std::uint8_t>& data)
{
    if (handle_ == -1)
    {
        throw std::runtime_error("Socket is not open");
    }

    if (data.empty())
    {
        return;
    }

    const char* ptr = reinterpret_cast<const char*>(data.data());
    std::size_t left = data.size();

    while (left > 0)
    {
        const std::size_t max_chunk =
            static_cast<std::size_t>((std::numeric_limits<netsize_t>::max)());
        const std::size_t chunk = std::min(left, max_chunk);

        const ssize_t sent = ::send(
            to_socket(handle_),
            ptr,
            static_cast<netsize_t>(chunk),
            0);

        if (sent <= 0)
        {
            throw std::runtime_error("Error sending data: " + last_error_message());
        }

        ptr += sent;
        left -= static_cast<std::size_t>(sent);
    }
}

std::string TcpSocket::receive(std::size_t max_size)
{
    if (handle_ == -1)
    {
        throw std::runtime_error("Socket is not open");
    }

    if (max_size == 0)
    {
        return {};
    }

    const std::size_t max_chunk =
        static_cast<std::size_t>((std::numeric_limits<netsize_t>::max)());
    const std::size_t chunk = std::min(max_size, max_chunk);

    std::string buffer(chunk, '\0');

    const ssize_t bytes = ::recv(
        to_socket(handle_),
        buffer.data(),
        static_cast<netsize_t>(chunk),
        0);

    if (bytes < 0)
    {
        throw std::runtime_error("Error receiving data: " + last_error_message());
    }

    if (bytes == 0)
    {
        return {};
    }

    buffer.resize(static_cast<std::size_t>(bytes));
    return buffer;
}

std::vector<std::uint8_t> TcpSocket::receive_bytes(std::size_t max_size)
{
    if (handle_ == -1)
    {
        throw std::runtime_error("Socket is not open");
    }

    if (max_size == 0)
    {
        return {};
    }

    const std::size_t max_chunk =
        static_cast<std::size_t>((std::numeric_limits<netsize_t>::max)());
    const std::size_t chunk = std::min(max_size, max_chunk);

    std::vector<std::uint8_t> buffer(chunk);

    const ssize_t bytes = ::recv(
        to_socket(handle_),
        reinterpret_cast<char*>(buffer.data()),
        static_cast<netsize_t>(chunk),
        0);

    if (bytes < 0)
    {
        throw std::runtime_error("Error receiving data: " + last_error_message());
    }

    if (bytes == 0)
    {
        return {};
    }

    buffer.resize(static_cast<std::size_t>(bytes));
    return buffer;
}

std::intptr_t TcpSocket::native_handle() const noexcept
{
    return handle_;
}

void TcpSocket::close() noexcept
{
    if (handle_ != -1)
    {
        close_socket(to_socket(handle_));
        handle_ = -1;
    }
}