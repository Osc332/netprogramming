#pragma once

#ifndef NETWORK_COMMON_H
#define NETWORK_COMMON_H

#include <cstddef>

#if defined(_WIN32) || defined(WIN32)

#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS

// Ключевые директивы:
// - NOMINMAX убирает макросы min/max из <windows.h>
// - WIN32_LEAN_AND_MEAN уменьшает объём подтягиваемых заголовков
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

using ssize_t = int;
using socket_t = SOCKET;
using netsize_t = int;

#else

#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

#define INVALID_SOCKET -1

using socket_t = int;
using netsize_t = std::size_t;

#endif

inline void close_socket(socket_t socket) noexcept
{
#if defined(_WIN32) || defined(WIN32)
    if (socket != INVALID_SOCKET)
    {
        closesocket(socket);
    }
#else
    if (socket != INVALID_SOCKET)
    {
        ::close(socket);
    }
#endif
}

#endif // NETWORK_COMMON_H