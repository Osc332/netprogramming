// Реализация сервера для игры "Камень-Ножницы-Бумага"
// Сервер ожидает подключения двух игроков, получает их выборы,
// определяет победителя и отправляет результаты обоим игрокам
#include <network_common.hpp>
#include <iostream>
#include <cstring>
#include <string>

// Функция для определения победителя
// Возвращает: 0 - ничья, 1 - игрок 1 победил, 2 - игрок 2 победил
int determineWinner(char player1, char player2) {
    // Приводим к нижнему регистру для удобства
    player1 = tolower(player1);
    player2 = tolower(player2);
    
    // Ничья
    if (player1 == player2) {
        return 0;
    }
    
    // Камень (r/к) бьет ножницы (s/н)
    // Ножницы (s/н) бьют бумагу (p/б)
    // Бумага (p/б) бьет камень (r/к)
    
    if ((player1 == 'r' || player1 == 'к') && (player2 == 's' || player2 == 'н')) {
        return 1;
    }
    if ((player1 == 's' || player1 == 'н') && (player2 == 'p' || player2 == 'б')) {
        return 1;
    }
    if ((player1 == 'p' || player1 == 'б') && (player2 == 'r' || player2 == 'к')) {
        return 1;
    }
    
    // Если ни одно из условий не выполнено, значит победил игрок 2
    return 2;
}

// Функция для получения строки результата
std::string getResultString(int result, int playerNum) {
    if (result == 0) {
        return "Ничья!";
    } else if (result == playerNum) {
        return "Вы выиграли!";
    } else {
        return "Вы проиграли!";
    }
}

int main()
{
    Startup();
    
    // Создаем файловый дескриптор сокета
    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        std::cerr << "Error creating socket: " << std::strerror(errno) << std::endl;
        return 1;
    }
    
    // Задаем адрес сервера
    std::string address = "127.0.0.1";
    short port = 12345;
    
    // Преобразуем адрес к нужному внутреннему представлению
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);
    
    // Закрепляем сокет сервера за переданным адресом
    int rv = bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error binding socket: " << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }
    
    // Прослушиваем сокет (максимум 2 ожидающих подключения для двух игроков)
    rv = listen(sock, 2);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }
    
    std::cout << "Сервер запущен на " << address << ":" << port << std::endl;
    std::cout << "Ожидание подключения игроков..." << std::endl;
    
    // Принимаем подключение первого игрока
    socket_t client1 = accept(sock, nullptr, nullptr);
    if (client1 == INVALID_SOCKET)
    {
        std::cerr << "Error accepting player 1: " << std::strerror(errno) << std::endl;
        close(sock);
        return 1;
    }
    std::cout << "Игрок 1 подключился!" << std::endl;
    
    // Принимаем подключение второго игрока
    socket_t client2 = accept(sock, nullptr, nullptr);
    if (client2 == INVALID_SOCKET)
    {
        std::cerr << "Error accepting player 2: " << std::strerror(errno) << std::endl;
        close(client1);
        close(sock);
        return 1;
    }
    std::cout << "Игрок 2 подключился!" << std::endl;
    std::cout << "Оба игрока подключены. Ожидание выборов..." << std::endl;
    
    // Получаем выбор от первого игрока
    char choice1[64] = {0};
    ssize_t bytes1 = recv(client1, choice1, sizeof(choice1) - 1, 0);
    if (bytes1 <= 0)
    {
        std::cerr << "Ошибка получения данных от игрока 1" << std::endl;
        close(client1);
        close(client2);
        close(sock);
        return 1;
    }
    choice1[bytes1] = '\0';
    std::cout << "Игрок 1 выбрал: " << choice1 << std::endl;
    
    // Получаем выбор от второго игрока
    char choice2[64] = {0};
    ssize_t bytes2 = recv(client2, choice2, sizeof(choice2) - 1, 0);
    if (bytes2 <= 0)
    {
        std::cerr << "Ошибка получения данных от игрока 2" << std::endl;
        close(client1);
        close(client2);
        close(sock);
        return 1;
    }
    choice2[bytes2] = '\0';
    std::cout << "Игрок 2 выбрал: " << choice2 << std::endl;
    
    // Определяем победителя
    int winner = determineWinner(choice1[0], choice2[0]);
    std::cout << "Результат: ";
    if (winner == 0) {
        std::cout << "Ничья!" << std::endl;
    } else if (winner == 1) {
        std::cout << "Победил Игрок 1!" << std::endl;
    } else {
        std::cout << "Победил Игрок 2!" << std::endl;
    }
    
    // Отправляем результаты обоим игрокам
    std::string result1 = getResultString(winner, 1);
    std::string result2 = getResultString(winner, 2);
    
    send(client1, result1.c_str(), static_cast<netsize_t>(result1.size()), 0);
    send(client2, result2.c_str(), static_cast<netsize_t>(result2.size()), 0);
    
    std::cout << "Результаты отправлены игрокам." << std::endl;
    
    // Закрываем соединения
    close(client1);
    close(client2);
    close(sock);
    Cleanup();
    
    return 0;
}