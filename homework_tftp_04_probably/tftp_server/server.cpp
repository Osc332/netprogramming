// TFTP - Trivial FTP, описан в RFC 1350
// TFTP - бинарный, формат пакета:
//
// +--------------+--------------------------------+
// | OC (2 б. BE) |          DATA (514 б.)         |
// +--------------+--------------------------------+
//
// TFTP построен поверх протокола UDP и для него выделен основной порт 69.
// Команды посылаются вместе с данными:
// 0x0001 = RRQ (Read Request) - запрос на чтение (получение файла с удаленного ресурса)
// 0x0002 = WRQ (Write Request) - запрос на запись (передача файла на удаленный ресурс)
// 0x0003 = DATA - отправляемые данные файла
// 0x0004 = ACK (Acknowledged) - подтверждение получения данных
// 0x0005 = ERROR - пакет данных, хранящий ошибочное сообщение
//
// В зависимости от OC (operational code/opcode) формат данных в пакете меняется
// 1) Для RRQ/WRQ:
// +--------------+-----------------+----+-----------------+----+
// | OC (2 б. BE) | PATH (C-string) | \0 | MODE (C-string) | \0 | ... 
// +--------------+-----------------+----+-----------------+----+
// 2) Для ERROR:
// +--------------+------------------+----+
// | OC (2 б. BE) | ERROR (C-string) | \0 |
// +--------------+------------------+----+
// 3) Для DATA:
// +--------------+--------------+---------------------------+
// | OC (2 б. BE) | PN (2 б. BE) | BYTES (512 б. или меньше) |
// +--------------+--------------+---------------------------+
//
// Здесь:
// PN (Packet Number) - номер пакета (число от 1 до 65535)
// BYTES: если пакет имеет размер меньше 512 байт (0-511), то файл кончился
// Вопрос? Каков максимальный размер может быть для переданного файла?
// 2^9 байт * 2^16 байт = 2^25 байт = 32 Мбайт
//
// 4) Для ACK
// +--------------+--------------+
// | OC (2 б. BE) | PN (2 б. BE) |
// +--------------+--------------+
// 
//
// FTP - File Transfer (Transmission) Protocol (1971 г.), описан в RFC 959
// FTP - текстовый.
// FTP построен поверх протокола TCP.
// 1) Порт команд (порт TCP = 21, все в netascii)
//    - PWD/CWD    - показать и сменить директорию
//    - RETR/STOR  - получить и загрузить файл
//    - DELE       - удалить файл
//    - RNFR/RNTO  - переименовать файл
//    - ...
// 2) Порт данных (порт TCP = 20)

#include <network_common.hpp>
#include <polling.hpp>

#include <iostream>
#include <cstring>
#undef ERROR
#include <fstream>
#include <filesystem>

namespace TftpCode
{

using Type = uint16_t;

enum : Type
{
    RRQ = 0x0001,
    WRQ = 0x0002,
    DATA = 0x0003,
    ACK = 0x0004,
    ERROR = 0x0005,
};

} // namespace TftpCode

#pragma pack(push, 1)
struct TftpPacket
{
    TftpCode::Type opcode;
    union
    {
        struct
        {
            uint16_t pnum;
            char filedata[512];
        } block;
        char data[514];
    };

    char* operator*() noexcept
    {
        return reinterpret_cast<char*>(this);
    }
};
#pragma pack(pop)

int main()
{
    Startup();

    // Создаем файловый дескриптор сокета:
    // - AF_INET означает "Address Family - internet IPv4"
    // - SOCK_STREAM - это потоковый сокет, для взаимодействия по сети будет использоваться
    //                 протокол транспортного уровня TCP (выполняется контроль передачи)
    // - 0 - протокол выбирается автоматически, однако можно указать что-либо конкретное
    socket_t sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == -1)
    {
        std::cerr << "Error creating socket: " << std::strerror(errno) << std::endl;
        return 1;
    }

    // Задаем адрес сервера, по которому будет закреплен сокет 
    // Например, 127.0.0.1:12345
    // По хорошему, этот адрес должен быть не петлей, но для теста сойдет
    std::string address = "127.0.0.1";
    short port = 6969;

    // Этими действиями мы преобразуем адрес к нужному внутреннему представлению
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    // Обратите внимание на функцию htons - она расшифровывается как
    // Host TO Network Short - перевести порядок следования байт в числе типа short из хостового в сетевой
    // Сетевой порядок следования байт - это Big Endian, а на хосте с архитектурой x86 - Little Endian.
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    // Закрепляем сокет сервера за переданным адресом
    int rv = bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error binding socket: " << std::strerror(errno) << std::endl;
        close(sock); // При любой ошибке и дальше нужно сначала закрыть сокет, а потом выйти
        return 1;
    }

    std::cout << "Started listening connections on " << address << ":" << port << std::endl;

    pollfd pfd{ .fd = sock, .events = POLLIN, .revents = 0 };

    TftpPacket packet{};
    while (poll(&pfd, 1, -1) > 0)
    {
        sockaddr_in clientAddress{};
        socklen_t clientLength = sizeof(sockaddr_in);

        // Принимаем данные с клиента с помощью recv
        // В Unix для тех же целей можно использовать read()
        ssize_t bytes = recvfrom(sock, *packet, static_cast<netsize_t>(sizeof(packet)), 0,
            reinterpret_cast<sockaddr*>(&clientAddress), &clientLength);
        if (bytes <= 0)
        {
            break;
        }

        // Читаем операционный код
        packet.opcode = ntohs(packet.opcode);
        using namespace TftpCode;
        switch (packet.opcode)
        {
            // Обрабатываем запрос на получение файла
        case RRQ:
        {
            // Достаем имя файла из пакета
            std::filesystem::path filePath = packet.data;
            if (filePath.is_absolute())
            {
                std::cerr << "File path " << filePath << " is absolute, continue..." << std::endl;
                continue;
            }

            filePath = std::filesystem::path(FILES_PATH) / filePath;

            // Открываем файл в двоичном режиме
            std::ifstream file(filePath, std::ios::binary);
            if (!file.is_open())
            {
                std::cerr << "File " << filePath << " is inaccessible or does not exist!" << std::endl;
                continue;
            }

            // Пока файл не кончился, отправляем пакеты DATA с последовательными номерами
            uint16_t pnum = 0;
            while (!file.eof())
            {
                packet.opcode = htons(DATA);
                packet.block.pnum = htons(++pnum);
                file.read(packet.block.filedata, sizeof(packet.block.filedata));

                size_t plen = sizeof(packet.opcode) + sizeof(packet.block.pnum) + file.gcount();
                bytes = sendto(sock, *packet, plen, 0,
                    reinterpret_cast<sockaddr*>(&clientAddress), sizeof(clientAddress));
                if (bytes < static_cast<ssize_t>(plen))
                {
                    if (bytes == -1)
                    {
                        std::cerr << "Error occurred: " << std::strerror(errno) << std::endl;
                    }
                    else
                    {
                        std::cerr << "Packet sent incompletely." << std::endl;
                    }
                    break;
                }

                // Обрабатываем ответ ACK на DATA (на самом деле, просто получаем, никак не обрабатывая, для простоты)
                bytes = recvfrom(sock, *packet, static_cast<netsize_t>(sizeof(packet)), 0, nullptr, nullptr);
                if (ntohs(packet.opcode) == ERROR)
                {
                    std::cerr << "Error occurred: " << packet.data << std::endl;
                    break;
                }
            }

            std::cout << "File " << filePath << " successfully transfered!" << std::endl;
        }
        break;
        // Обрабатываем запрос на отправку
        case WRQ:
        {
            // 1. Достаем имя файла из пакета (путь начинается сразу после opcode)
            std::filesystem::path filePath = packet.data;

            // Проверка на абсолютный путь для безопасности
            if (filePath.is_absolute())
            {
                std::cerr << "File path " << filePath << " is absolute, continue..." << std::endl;
                continue;
            }

            // Формируем полный путь в директории files
            filePath = std::filesystem::path(FILES_PATH) / filePath;

            std::cout << "Receiving file: " << filePath << std::endl;

            // 2. Отправляем ACK с номером пакета 0 в ответ на WRQ
            // Согласно TFTP RFC 1350, сервер подтверждает готовность к приему данных ACK(0)
            packet.opcode = htons(TftpCode::ACK);
            packet.block.pnum = htons(0);

            size_t ackSize = sizeof(packet.opcode) + sizeof(packet.block.pnum);
            bytes = sendto(sock, *packet, static_cast<netsize_t>(ackSize), 0,
                reinterpret_cast<sockaddr*>(&clientAddress), sizeof(clientAddress));

            if (bytes < static_cast<ssize_t>(ackSize))
            {
                std::cerr << "Error sending initial ACK for WRQ." << std::endl;
                continue;
            }

            // 3. Открываем файл для записи
            // std::ios::app - режим добавления (append). Если файл существует, новые данные 
            // будут дописаны в конец. Если файла нет, он будет создан.
            std::ofstream outFile(filePath, std::ios::binary | std::ios::app);
            if (!outFile.is_open())
            {
                std::cerr << "Cannot open file " << filePath << " for writing!" << std::endl;
                continue;
            }

            uint16_t lastPnum = 0;
            bool transferFinished = false;

            // 4. Цикл приема данных DATA
            while (!transferFinished)
            {
                // Ждем пакет от клиента
                // Важно: обновляем clientLength, так как recvfrom может его изменить
                clientLength = sizeof(sockaddr_in);
                bytes = recvfrom(sock, *packet, static_cast<netsize_t>(sizeof(packet)), 0,
                    reinterpret_cast<sockaddr*>(&clientAddress), &clientLength);

                if (bytes <= 0)
                {
                    std::cerr << "Connection closed or error during data reception." << std::endl;
                    break;
                }

                // Проверяем тип пакета
                uint16_t receivedOpcode = ntohs(packet.opcode);
                if (receivedOpcode != TftpCode::DATA)
                {
                    // Если пришел не DATA, возможно ошибка или разрыв соединения
                    std::cerr << "Expected DATA packet, got opcode: 0x" << std::hex << receivedOpcode << std::dec << std::endl;
                    break;
                }

                // Получаем номер пакета
                uint16_t currentPnum = ntohs(packet.block.pnum);

                // Вычисляем размер полезных данных в пакете
                // Общий размер полученного байт-стрима минус заголовок (opcode 2 байта + pnum 2 байта)
                size_t dataLen = bytes - sizeof(packet.opcode) - sizeof(packet.block.pnum);

                // Записываем данные в файл
                outFile.write(packet.block.filedata, dataLen);
                if (!outFile.good())
                {
                    std::cerr << "Error writing to file " << filePath << std::endl;
                    break;
                }

                // 5. Отправляем ACK с номером принятого пакета
                packet.opcode = htons(TftpCode::ACK);
                packet.block.pnum = htons(currentPnum);

                size_t ackRespSize = sizeof(packet.opcode) + sizeof(packet.block.pnum);
                bytes = sendto(sock, *packet, static_cast<netsize_t>(ackRespSize), 0,
                    reinterpret_cast<sockaddr*>(&clientAddress), sizeof(clientAddress));

                if (bytes < static_cast<ssize_t>(ackRespSize))
                {
                    std::cerr << "Error sending ACK for packet " << currentPnum << std::endl;
                    break;
                }

                // 6. Проверка условия окончания передачи
                // Если размер данных меньше 512 байт, это последний пакет
                if (dataLen < 512)
                {
                    transferFinished = true;
                    std::cout << "File " << filePath << " successfully received and saved." << std::endl;
                }

                lastPnum = currentPnum;
            }

            outFile.close();
        }
        break;
        }

    // Закрываем сокет, вместе с ним соединение
    close(sock);

    Cleanup();
    return 0;
    }
}