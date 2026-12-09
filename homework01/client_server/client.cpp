#include "tcp_client.hpp"

#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

int main()
{
    try
    {
        std::cout << "Enter IP-address to connect to [xxx.xxx.xxx.xxx:ppppp]:\n";

        std::string line;
        std::getline(std::cin, line);

        const std::size_t colon = line.find(':');
        if (colon == std::string::npos)
        {
            throw std::runtime_error("Wrong IP address format");
        }

        const std::string host = line.substr(0, colon);
        const unsigned long port_value = std::stoul(line.substr(colon + 1));

        if (port_value > 65535)
        {
            throw std::runtime_error("Wrong port value");
        }

        TcpClient client(host, static_cast<std::uint16_t>(port_value));
        std::cout << "Connected, start writing messages!\n";

        const std::string greeting = client.receive();
        if (!greeting.empty())
        {
            std::cout << greeting;
        }

        while (std::getline(std::cin, line))
        {
            if (line == ".exit")
            {
                break;
            }

            client.send(line);
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Client error: " << e.what() << '\n';
        return 1;
    }

    return 0;
}