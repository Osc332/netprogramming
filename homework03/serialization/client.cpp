#include <network_common.hpp>
#include "serialized_data.hpp"

#include <cerrno>
#include <cmath>
#include <cstring>
#include <exception>
#include <iostream>
#include <stdexcept>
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

    std::cout << "Enter IP-address to connect to [xxx.xxx.xxx.xxx:ppppp]:" << std::endl;

    std::string line;
    if (!std::getline(std::cin, line))
    {
        close(sock);
        Cleanup();
        return 1;
    }

    std::string address;
    int port = 0;

    try
    {
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
        {
            throw std::invalid_argument("no port");
        }

        address = line.substr(0, colon);
        if (address.empty())
        {
            throw std::invalid_argument("empty address");
        }

        port = std::stoi(line.substr(colon + 1));
        if (port <= 0 || port > 65535)
        {
            throw std::invalid_argument("bad port");
        }
    }
    catch (const std::exception&)
    {
        std::cerr << "Error occured: wrong IP address format" << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(port));

    if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
    {
        std::cerr << "Error occured: wrong IP address" << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    const int rv = connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error connecting to server: " << std::strerror(errno) << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    std::cout << "Connected. Fill support request fields. "
        "Type .exit as applicant name to quit.\n";

    while (true)
    {
        std::cout << "Applicant name: ";
        if (!std::getline(std::cin, line))
        {
            break;
        }

        if (line == ".exit")
        {
            break;
        }

        if (line.empty())
        {
            std::cout << "Name cannot be empty.\n";
            continue;
        }

        SupportRequest request;
        request.applicant_name = line;

        std::cout << "Problem description: ";
        if (!std::getline(std::cin, request.problem_description))
        {
            break;
        }

        if (request.problem_description.empty())
        {
            std::cout << "Description cannot be empty.\n";
            continue;
        }

        std::cout << "Priority (1-5): ";
        if (!std::getline(std::cin, line))
        {
            break;
        }

        try
        {
            size_t used = 0;
            request.priority = std::stoi(line, &used);
            if (used != line.size() || request.priority < 1 || request.priority > 5)
            {
                throw std::invalid_argument("priority");
            }
        }
        catch (const std::exception&)
        {
            std::cout << "Invalid priority. Request cancelled.\n";
            continue;
        }

        std::cout << "Resolution time in hours (e.g. 2.5): ";
        if (!std::getline(std::cin, line))
        {
            break;
        }

        try
        {
            size_t used = 0;
            request.resolution_hours = std::stod(line, &used);
            if (used != line.size() ||
                !std::isfinite(request.resolution_hours) ||
                request.resolution_hours <= 0.0)
            {
                throw std::invalid_argument("hours");
            }
        }
        catch (const std::exception&)
        {
            std::cout << "Invalid resolution time. Request cancelled.\n";
            continue;
        }

        try
        {
            Data data(request.Serialize());
            data.SendTo(sock);
            std::cout << "Request sent.\n";
        }
        catch (const std::exception& e)
        {
            std::cerr << "Could not send data: " << e.what() << std::endl;
            break;
        }
    }

    close(sock);
    Cleanup();
    return 0;
}