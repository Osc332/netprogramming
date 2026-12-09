#include <network_common.hpp>
#include <iostream>
#include <string>
#include <cstring>
#include <exception>

void printInstructions() {
    std::cout << "\n=== RULES ===" << std::endl;
    std::cout << "PICK A SYMBOL:" << std::endl;
    std::cout << "  r - Rock" << std::endl;
    std::cout << "  s - Scrissors" << std::endl;
    std::cout << "  p - Paper" << std::endl;
    std::cout << "====================\n" << std::endl;
}

bool isValidChoice(const std::string& choice) {
    if (choice.length() != 1) {
        return false;
    }
    char c = static_cast<char>(tolower(static_cast<unsigned char>(choice[0])));
    return (c == 'r' || c == 'к' || c == 's' || c == 'н' || c == 'p' || c == 'б');
}

int main()
{
    Startup();

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        std::cerr << "Error creating socket: " << std::strerror(errno) << std::endl;
        return 1;
    }

    std::cout << "Enet IP adress [xxx.xxx.xxx.xxx:ppppp]:" << std::endl;
    std::string line;
    std::getline(std::cin, line);
    std::string address;
    short port;

    try
    {
        size_t colon = line.find(':');
        if (colon == std::string::npos)
        {
            throw std::exception{};
        }
        address = line.substr(0, colon);
        port = static_cast<short>(std::stoi(line.substr(colon + 1)));
    }
    catch (const std::exception&)
    {
        std::cerr << "Error: Incorrect IP format" << std::endl;
        close(sock);
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    int rv = connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Connetcion error: " << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "\nConnected!" << std::endl;

    printInstructions();

    std::string choice;
    while (true) {
        std::cout << "Your choice: (r/p/s): ";
        std::getline(std::cin, choice);

        if (choice == ".exit" || std::cin.eof())
        {
            std::cout << "Game canceled." << std::endl;
            close(sock);
            Cleanup();
            return 0;
        }

        if (isValidChoice(choice)) {
            break;
        }
        else {
            std::cout << "Incorrect choice" << std::endl;
        }
    }

    send(sock, choice.c_str(), static_cast<netsize_t>(choice.size()), 0);
    std::cout << "Choice sended to the server" << std::endl;

    char result[256] = { 0 };
    ssize_t bytes = recv(sock, result, sizeof(result) - 1, 0);
    if (bytes > 0)
    {
        result[static_cast<size_t>(bytes)] = '\0';
        std::cout << "\n=== Results ===" << std::endl;
        std::cout << result << std::endl;
        std::cout << "========================" << std::endl;
    }
    else
    {
        std::cerr << "Recive error" << std::endl;
    }

    close(sock);
    Cleanup();

    return 0;
}