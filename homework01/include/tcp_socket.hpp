#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class TcpSocket
{
public:
    virtual ~TcpSocket();

    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;

protected:
    TcpSocket();
    explicit TcpSocket(std::intptr_t native_handle);

    void send(const std::string& data);
    void send(const std::vector<std::uint8_t>& data);

    std::string receive(std::size_t max_size = 4096);
    std::vector<std::uint8_t> receive_bytes(std::size_t max_size = 4096);

    std::intptr_t native_handle() const noexcept;
    void close() noexcept;

private:
    void start_wsa();
    void stop_wsa() noexcept;

    std::intptr_t handle_ = -1;
    bool wsa_started_ = false;
};