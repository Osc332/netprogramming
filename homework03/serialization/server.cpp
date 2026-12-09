#include <network_common.hpp>
#include "serialized_data.hpp"

#include <cerrno>
#include <cstring>
#include <exception>
#include <fstream>
#include <iostream>
#include <string>

int main()
{
    Startup();

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        std::cerr << "Error creating socket: " << std::strerror(errno) << std::endl;
        Cleanup();
        return 1;
    }

    const std::string address = "127.0.0.1";
    constexpr unsigned short port = 12345;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
    {
        std::cerr << "Error converting server address" << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    int rv = bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error binding socket: " << std::strerror(errno) << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    rv = listen(sock, 1);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << std::strerror(errno) << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    std::cout << "Started listening connections on "
        << address << ":" << port << std::endl;

    socket_t client = accept(sock, nullptr, nullptr);
    if (client == INVALID_SOCKET)
    {
        std::cerr << "Error accepting client: " << std::strerror(errno) << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    std::ofstream file("support_requests.log", std::ios::app);
    if (!file)
    {
        std::cerr << "Could not open support_requests.log" << std::endl;
        close(client);
        close(sock);
        Cleanup();
        return 1;
    }

    while (true)
    {
        try
        {
            Data data = Data::ReceiveFrom(client);
            SupportRequest request = SupportRequest::Deserialize(data.GetLine());

            std::cout << "=== Support request ===\n"
                << request << "\n\n";

            file << "=== Support request ===\n"
                << request << "\n\n";
            file.flush();
        }
        catch (const std::exception& e)
        {
            std::cerr << "Could not receive data: " << e.what() << std::endl;
            break;
        }
    }

    close(client);
    close(sock);
    Cleanup();
    return 0;
}