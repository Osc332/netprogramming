// Сервер-арбитр для игры "крестики-нолики" по UDP.
// Принимает двух клиентов, рассылает им состояние поля и проверяет ходы.
#include <network_common.hpp>
#include <iostream>
#include <cstring>
#include <cstdio>
#include <string>
#include <array>

enum class Cell { Empty, X, O };

struct GameState {
    std::array<std::array<Cell, 3>, 3> field{};
    int currentPlayer = 0; // 0 - X, 1 - O
    bool gameOver = false;

    GameState() {
        for (auto& row : field)
            for (auto& c : row)
                c = Cell::Empty;
    }

    bool makeMove(int r, int c, char player) {
        if (r < 0 || r > 2 || c < 0 || c > 2) return false;
        if (field[r][c] != Cell::Empty) return false;
        field[r][c] = (player == 'X') ? Cell::X : Cell::O;
        return true;
    }

    char checkWinner() const {
        for (int i = 0; i < 3; ++i) {
            if (field[i][0] != Cell::Empty &&
                field[i][0] == field[i][1] && field[i][1] == field[i][2])
                return field[i][0] == Cell::X ? 'X' : 'O';
            if (field[0][i] != Cell::Empty &&
                field[0][i] == field[1][i] && field[1][i] == field[2][i])
                return field[0][i] == Cell::X ? 'X' : 'O';
        }
        if (field[0][0] != Cell::Empty &&
            field[0][0] == field[1][1] && field[1][1] == field[2][2])
            return field[0][0] == Cell::X ? 'X' : 'O';
        if (field[0][2] != Cell::Empty &&
            field[0][2] == field[1][1] && field[1][1] == field[2][0])
            return field[0][2] == Cell::X ? 'X' : 'O';

        bool full = true;
        for (auto& row : field)
            for (auto& c : row)
                if (c == Cell::Empty) full = false;
        if (full) return 'D';
        return 0;
    }

    std::string fieldToString() const {
        std::string s = "field";
        for (int i = 0; i < 3; ++i) {
            s += ' ';
            for (int j = 0; j < 3; ++j) {
                char c = '.';
                if (field[i][j] == Cell::X) c = 'X';
                else if (field[i][j] == Cell::O) c = 'O';
                s += c;
            }
        }
        return s;
    }
};

void sendTo(socket_t sock, const std::string& msg, const sockaddr_in& addr) {
    sendto(sock, msg.c_str(), static_cast<netsize_t>(msg.size()), 0,
           reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
}

std::string recvFrom(socket_t sock, sockaddr_in& addr) {
    char buf[256];
    socklen_t addrLen = sizeof(addr);
    ssize_t bytes = recvfrom(sock, buf, sizeof(buf) - 1, 0,
                             reinterpret_cast<sockaddr*>(&addr), &addrLen);
    if (bytes <= 0) return "";
    buf[bytes] = '\0';
    return std::string(buf, bytes);
}

bool sameAddr(const sockaddr_in& a, const sockaddr_in& b) {
    return a.sin_addr.s_addr == b.sin_addr.s_addr &&
           a.sin_port == b.sin_port;
}

int main() {
    Startup();

    socket_t sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET) {
        std::cerr << "Error creating socket: " << std::strerror(errno) << std::endl;
        return 1;
    }

    short port = 12345;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1) {
        std::cerr << "Error binding socket: " << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Server listening on 0.0.0.0:" << port << std::endl;
    std::cout << "Waiting for players..." << std::endl;

    sockaddr_in clients[2]{};

    // Ждём первого клиента (он же X)
    std::string msg = recvFrom(sock, clients[0]);
    while (msg != "hello") {
        msg = recvFrom(sock, clients[0]);
    }
    std::cout << "Player 1 (X) connected." << std::endl;
    sendTo(sock, "wait", clients[0]);

    // Ждём второго клиента (он же O)
    while (true) {
        sockaddr_in tempAddr{};
        msg = recvFrom(sock, tempAddr);
        if (msg == "hello" && !sameAddr(tempAddr, clients[0])) {
            clients[1] = tempAddr;
            break;
        }
        // Игнорируем повторные hello от первого клиента
        sendTo(sock, "wait", tempAddr);
    }
    std::cout << "Player 2 (O) connected. Starting game..." << std::endl;

    GameState game;
    sendTo(sock, "start X", clients[0]);
    sendTo(sock, "start O", clients[1]);

    while (!game.gameOver) {
        int cur = game.currentPlayer;
        char playerChar = (cur == 0) ? 'X' : 'O';

        // Запрашиваем ход у текущего игрока
        sendTo(sock, "your_turn " + game.fieldToString(), clients[cur]);

        // Ждём корректного хода именно от текущего игрока
        while (true) {
            sockaddr_in fromAddr{};
            std::string moveMsg = recvFrom(sock, fromAddr);

            if (!sameAddr(fromAddr, clients[cur])) {
                sendTo(sock, "not_your_turn", fromAddr);
                continue;
            }

            int r = -1, c = -1;
            if (std::sscanf(moveMsg.c_str(), "move %d %d", &r, &c) != 2) {
                sendTo(sock, "invalid_move", clients[cur]);
                sendTo(sock, "your_turn " + game.fieldToString(), clients[cur]);
                continue;
            }

            if (!game.makeMove(r, c, playerChar)) {
                sendTo(sock, "invalid_move", clients[cur]);
                sendTo(sock, "your_turn " + game.fieldToString(), clients[cur]);
                continue;
            }

            // Ход принят — рассылаем обновлённое поле обоим
            std::string fieldMsg = game.fieldToString();
            sendTo(sock, fieldMsg, clients[0]);
            sendTo(sock, fieldMsg, clients[1]);
            break;
        }

        char winner = game.checkWinner();
        if (winner != 0) {
            game.gameOver = true;
            if (winner == 'D') {
                sendTo(sock, "draw", clients[0]);
                sendTo(sock, "draw", clients[1]);
                std::cout << "Draw!" << std::endl;
            } else {
                int winnerIdx = (winner == 'X') ? 0 : 1;
                sendTo(sock, "win",  clients[winnerIdx]);
                sendTo(sock, "lose", clients[1 - winnerIdx]);
                std::cout << "Player " << winner << " wins!" << std::endl;
            }
            break;
        }

        game.currentPlayer = 1 - game.currentPlayer;
    }

    close(sock);
    Cleanup();
    return 0;
}