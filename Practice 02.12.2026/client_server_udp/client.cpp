// Клиент для игры "крестики-нолики" по UDP.
// ВАЖНО: сразу после ввода адреса отправляет "hello",
// чтобы сервер узнал наш адрес и мог слать ответы.
#include <network_common.hpp>
#include <iostream>
#include <string>
#include <cstring>
#include <exception>

void printField(const std::string& fieldStr) {
    // Формат: "field XXX XXX XXX"
    std::cout << "\n  0 1 2\n";
    for (int i = 0; i < 3; ++i) {
        std::cout << i << " ";
        for (int j = 0; j < 3; ++j) {
            std::cout << fieldStr[6 + i * 4 + j] << " ";
        }
        std::cout << "\n";
    }
    std::cout << std::endl;
}

int main() {
    Startup();

    socket_t sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET) {
        std::cerr << "Error creating socket: " << std::strerror(errno) << std::endl;
        return 1;
    }

    std::cout << "Enter server address [xxx.xxx.xxx.xxx:ppppp]: ";
    std::string line;
    std::getline(std::cin, line);

    std::string address;
    short port;
    try {
        size_t colon = line.find(':');
        if (colon == std::string::npos) throw std::exception{};
        address = line.substr(0, colon);
        port = static_cast<short>(std::stoi(line.substr(colon + 1)));
    } catch (const std::exception&) {
        std::cerr << "Error: wrong IP address format" << std::endl;
        close(sock);
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &serverAddr.sin_addr);

    // === ИСПРАВЛЕНИЕ БАГЫ ===
    // Отправляем приветственную датаграмму, чтобы сервер узнал наш адрес.
    // Без этого шага сервер ждёт от нас данных, а мы ждём от сервера — deadlock.
    std::string hello = "hello";
    sendto(sock, hello.c_str(), static_cast<netsize_t>(hello.size()), 0,
           reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr));

    std::cout << "Connecting to server..." << std::endl;

    while (true) {
        char buf[256];
        socklen_t addrLen = sizeof(serverAddr);
        ssize_t bytes = recvfrom(sock, buf, sizeof(buf) - 1, 0,
                                 reinterpret_cast<sockaddr*>(&serverAddr), &addrLen);
        if (bytes <= 0) break;
        buf[bytes] = '\0';
        std::string msg(buf, bytes);

        if (msg == "wait") {
            std::cout << "Waiting for another player..." << std::endl;
        } else if (msg.substr(0, 5) == "start") {
            std::cout << "Game started! You are '" << msg[6] << "'" << std::endl;
        } else if (msg.substr(0, 5) == "field") {
            printField(msg);
        } else if (msg.substr(0, 9) == "your_turn") {
            // Формат: "your_turn field ... ... ..."
            std::string fieldPart = msg.substr(10);
            printField(fieldPart);

            std::cout << "Your turn. Enter row and column (0-2): ";
            int r, c;
            if (!(std::cin >> r >> c)) break;
            std::cin.ignore(1000, '\n');

            std::string moveMsg = "move " + std::to_string(r) + " " + std::to_string(c);
            sendto(sock, moveMsg.c_str(), static_cast<netsize_t>(moveMsg.size()), 0,
                   reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr));
        } else if (msg == "invalid_move") {
            std::cout << "Invalid move! Try again." << std::endl;
        } else if (msg == "not_your_turn") {
            // Игнорируем — это не наш ход
        } else if (msg == "win") {
            std::cout << "You WIN! Congratulations!" << std::endl;
            break;
        } else if (msg == "lose") {
            std::cout << "You LOSE. Better luck next time!" << std::endl;
            break;
        } else if (msg == "draw") {
            std::cout << "DRAW!" << std::endl;
            break;
        }
    }

    close(sock);
    Cleanup();
    return 0;
}