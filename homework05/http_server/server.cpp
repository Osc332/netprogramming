#if defined(_WIN32) || defined(WIN32)
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#endif

// HTTP-сервер, отображающий .txt и .log файлы.
// Корень файлов — директория, в которой находится исполняемый файл сервера.
// Пример: http://127.0.0.1:8080/homework/file.txt
// будет искать <папка server_http.exe>/homework/file.txt

#include "response.hpp"

#include <network_common.hpp>
#include <polling.hpp>

#include <iostream>
#include <cstring>
#include <csignal>
#include <string>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <vector>
#include <system_error>

#if defined(_WIN32) || defined(WIN32)
#include <windows.h>
using sockopt_t = char;
#else
using sockopt_t = int;
#endif

volatile bool run = true;

constexpr int maxRecvTimeout = 1000;

namespace
{

    std::filesystem::path GetExecutableDirectory()
    {
#if defined(_WIN32) || defined(WIN32)
        std::vector<char> buffer(MAX_PATH);

        for (;;)
        {
            DWORD len = GetModuleFileNameA(
                nullptr,
                buffer.data(),
                static_cast<DWORD>(buffer.size())
            );

            if (len == 0)
            {
                return std::filesystem::current_path();
            }

            if (len < static_cast<DWORD>(buffer.size()))
            {
                return std::filesystem::path(
                    std::string(buffer.data(), len)
                ).parent_path();
            }

            buffer.resize(buffer.size() * 2);
        }
#else
        return std::filesystem::current_path();
#endif
    }

    std::string ToLower(std::string s)
    {
        std::transform(
            s.begin(),
            s.end(),
            s.begin(),
            [](unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            }
        );
        return s;
    }

    bool IsSupportedTextFile(const std::filesystem::path& path)
    {
        const std::string ext = ToLower(path.extension().string());
        return ext == ".txt" || ext == ".log";
    }

    bool IsSafeRelativePath(const std::filesystem::path& path)
    {
        if (path.is_absolute())
        {
            return false;
        }

        for (const auto& part : path)
        {
            if (part == "..")
            {
                return false;
            }
        }

        return true;
    }

} // namespace

int main()
{
    auto stopHandler = [](int)
        {
            run = false;
        };

    std::signal(SIGINT, stopHandler);
    std::signal(SIGTERM, stopHandler);

    Startup();

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        std::cerr << "Error creating socket: "
            << std::strerror(errno) << std::endl;
        return 1;
    }

    std::string address = "127.0.0.1";
    short port = 8080;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    const sockopt_t opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    int rv = bind(
        sock,
        reinterpret_cast<sockaddr*>(&addr),
        sizeof(sockaddr_in)
    );

    if (rv == -1)
    {
        std::cerr << "Error binding socket: "
            << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }

    rv = listen(sock, 1);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: "
            << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Started listening connections on "
        << address << ":" << port << std::endl;

    pollfd psock{ .fd = sock, .events = POLLIN, .revents = 0 };

    while (run)
    {
        if (poll(&psock, 1, -1) == -1)
        {
            run = false;
            break;
        }

        socket_t client = accept(sock, nullptr, nullptr);
        if (client == INVALID_SOCKET)
        {
            std::cerr << "Error accepting client: "
                << std::strerror(errno) << std::endl;
            close(sock);
            return 1;
        }

        std::cout << "Connected client!" << std::endl;

        std::string allData;
        allData.reserve(256);

        char buffer[256];

        pollfd ps{ .fd = client, .events = POLLIN, .revents = 0 };

        while (poll(&ps, 1, maxRecvTimeout) > 0)
        {
            ssize_t bytes = recv(
                client,
                buffer,
                static_cast<netsize_t>(sizeof(buffer)),
                0
            );

            if (bytes <= 0)
            {
                break;
            }

            allData.append(
                buffer,
                static_cast<size_t>(bytes)
            );
        }

        std::istringstream ss(allData);
        std::string requestLine;
        std::getline(ss, requestLine);

        std::istringstream req(requestLine);

        std::string request;
        std::string uri;
        std::string version;

        req >> request >> uri >> version;

        if (version.empty())
        {
            version = "HTTP/1.1";
        }

        std::cout << "Requested: " << request
            << ", route: " << uri
            << ", with version = " << version
            << std::endl;

        std::string data;

        if (request != "GET")
        {
            std::cerr << "Incorrect request!" << std::endl;

            Response res(version, HttpCode::METHOD_NOT_ALLOWED);
            res.AddData(
                MimeType::TEXT_PLAIN,
                "Method not allowed. Only GET is supported.\n"
            );
            data = res.Serialize();
        }
        else
        {
            // Отбрасываем query string: /file.txt?x=1 -> /file.txt
            std::string pathPart = uri;
            const size_t queryPos = pathPart.find('?');
            if (queryPos != std::string::npos)
            {
                pathPart.resize(queryPos);
            }

            bool fileIsValid = false;
            std::filesystem::path fullPath;

            if (!pathPart.empty() && pathPart.front() == '/')
            {
                const std::filesystem::path root =
                    GetExecutableDirectory();

                const std::filesystem::path relative =
                    pathPart.substr(1);

                fullPath = (root / relative).lexically_normal();

                std::error_code ec;

                fileIsValid =
                    IsSafeRelativePath(relative) &&
                    IsSupportedTextFile(fullPath) &&
                    std::filesystem::exists(fullPath, ec) &&
                    !ec &&
                    std::filesystem::is_regular_file(fullPath, ec) &&
                    !ec;
            }

            if (!fileIsValid)
            {
                Response res(version, HttpCode::NOT_FOUND);
                res.AddData(
                    MimeType::TEXT_PLAIN,
                    "File not found: " + pathPart + "\n"
                );
                data = res.Serialize();
            }
            else
            {
                std::ifstream file(fullPath, std::ios::binary);

                if (!file)
                {
                    Response res(version, HttpCode::NOT_FOUND);
                    res.AddData(
                        MimeType::TEXT_PLAIN,
                        "File not found or cannot be read: " +
                        pathPart + "\n"
                    );
                    data = res.Serialize();
                }
                else
                {
                    std::ostringstream content;
                    content << file.rdbuf();

                    Response res(version, HttpCode::OK);
                    res.AddData(
                        MimeType::TEXT_PLAIN,
                        content.str()
                    );
                    data = res.Serialize();
                }
            }
        }

        size_t totalSent = 0;

        while (totalSent < data.size())
        {
            ssize_t bytes = send(
                client,
                data.c_str() + totalSent,
                static_cast<netsize_t>(data.size() - totalSent),
                0
            );

            if (bytes <= 0)
            {
                std::cerr << "Error sending response: "
                    << std::strerror(errno) << std::endl;
                break;
            }

            totalSent += static_cast<size_t>(bytes);
        }

        close(client);
    }

    close(sock);

    Cleanup();
    return 0;
}