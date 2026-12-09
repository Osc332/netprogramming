#include <network_common.hpp>
#include <iostream>
#include <cstring>
#include <string>

int determineWinner(char player1, char player2) {
    player1 = static_cast<char>(tolower(static_cast<unsigned char>(player1)));
    player2 = static_cast<char>(tolower(static_cast<unsigned char>(player2)));

    if (player1 == player2) {
        return 0;
    }

    if ((player1 == 'r' || player1 == 'к') && (player2 == 's' || player2 == 'н')) {
        return 1;
    }
    if ((player1 == 's' || player1 == 'н') && (player2 == 'p' || player2 == 'б')) {
        return 1;
    }
    if ((player1 == 'p' || player1 == 'б') && (player2 == 'r' || player2 == 'к')) {
        return 1;
    }

    return 2;
}

std::string getResultString(int result, int playerNum) {
    if (result == 0) {
        return "Draw!";
    }
    else if (result == playerNum) {
        return "Won!";
    }
    else {
        return "Lose!";
    }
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

    std::string address = "127.0.0.1";
    short port = 12345;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    int rv = bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error binding socket: " << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }

    rv = listen(sock, 2);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Server hosted on " << address << ":" << port << std::endl;
    std::cout << "Waiting for players" << std::endl;

    socket_t client1 = accept(sock, nullptr, nullptr);
    if (client1 == INVALID_SOCKET)
    {
        std::cerr << "Error accepting player 1: " << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }
    std::cout << "Player 1 is here" << std::endl;

    socket_t client2 = accept(sock, nullptr, nullptr);
    if (client2 == INVALID_SOCKET)
    {
        std::cerr << "Error accepting player 2: " << std::strerror(errno) << std::endl;
        close(client1);
        close(sock);
        return 1;
    }
    std::cout << "Player 2 is here" << std::endl;
    std::cout << "Players is ready" << std::endl;

    char choice1[64] = { 0 };
    ssize_t bytes1 = recv(client1, choice1, sizeof(choice1) - 1, 0);
    if (bytes1 <= 0)
    {
        std::cerr << "Recive error from 1st player" << std::endl;
        close(client1);
        close(client2);
        close(sock);
        return 1;
    }
    choice1[static_cast<size_t>(bytes1)] = '\0';
    std::cout << "1st player: " << choice1 << std::endl;

    char choice2[64] = { 0 };
    ssize_t bytes2 = recv(client2, choice2, sizeof(choice2) - 1, 0);
    if (bytes2 <= 0)
    {
        std::cerr << "Recive error from 2nd player" << std::endl;
        close(client1);
        close(client2);
        close(sock);
        return 1;
    }
    choice2[static_cast<size_t>(bytes2)] = '\0';
    std::cout << "2nd player: " << choice2 << std::endl;

    int winner = determineWinner(choice1[0], choice2[0]);
    std::cout << "Result: ";
    if (winner == 0) {
        std::cout << "Draw!" << std::endl;
    }
    else if (winner == 1) {
        std::cout << "1st player won!" << std::endl;
    }
    else {
        std::cout << "2nd player won!" << std::endl;
    }

    std::string result1 = getResultString(winner, 1);
    std::string result2 = getResultString(winner, 2);

    send(client1, result1.c_str(), static_cast<netsize_t>(result1.size()), 0);
    send(client2, result2.c_str(), static_cast<netsize_t>(result2.size()), 0);

    std::cout << "Results sended to players." << std::endl;

    close(client1);
    close(client2);
    close(sock);
    Cleanup();

    return 0;
}