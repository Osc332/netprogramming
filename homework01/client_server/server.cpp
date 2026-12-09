#include "tcp_server.hpp"

#include <exception>
#include <iostream>
#include <string>

int main()
{
    try
    {
        TcpServer server(12345, "127.0.0.1");
        std::cout << "Server started on 127.0.0.1:12345\n";

        server.accept();
        std::cout << "Client connected\n";

        server.send("Hello from server\n");

        while (true)
        {
            std::string message = server.receive();
            if (message.empty())
            {
                break;
            }

            std::cout << "Received: " << message << '\n';
            server.send("Echo: " + message + "\n");
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Server error: " << e.what() << '\n';
        return 1;
    }

    return 0;
}