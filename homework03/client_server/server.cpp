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
};
#pragma pack(pop)
int main()
{
Startup();
 socket_t sock = socket(AF_INET, SOCK_DGRAM, 0);
 if (sock == -1)
 {
     std::cerr << "Error creating socket: " << std::strerror( errno ) << std::endl;
     return 1;
 }
 std::string address = "127.0.0.1";
 short port = 6969;
 sockaddr_in addr{};
 addr.sin_family = AF_INET;
 addr.sin_port = htons(port);
 addr.sin_addr.s_addr = INADDR_ANY;
 int rv = bind(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
 if (rv == -1)
 {
     std::cerr << "Error binding socket: " << std::strerror( errno ) << std::endl;
     close(sock);
     return 1;
 }
 std::cout << "Started listening connections on " << address << ":" << port << std::endl;
 pollfd pfd{ .fd = sock, .events = POLLIN, .revents = 0 };
 TftpPacket packet{};
 while (poll(&pfd, 1, -1) > 0)
 {
     sockaddr_in clientAddress{};
     socklen_t clientLength = sizeof(sockaddr_in);
     ssize_t bytes = recvfrom(sock, &packet, static_cast<netsize_t>(sizeof(packet)), 0,
                              reinterpret_cast<sockaddr*>(&clientAddress), &clientLength);
     if (bytes <= 0)
     {
         break;
     }
     packet.opcode = ntohs(packet.opcode);
     using namespace TftpCode;
     switch (packet.opcode)
     {
     case RRQ:
         {
             // Достаем имя файла из пакета
             std::filesystem::path filePath = packet.data;
             if (filePath.is_absolute())
             {
                 std::cerr << "File path " << filePath << " is absolute, continue..." << std::endl;
                 continue;
             }
             filePath = std::filesystem::path( FILES_PATH ) / filePath;
             std::ifstream file(filePath, std::ios::binary);
             if (!file.is_open())
             {
                 std::cerr << "File " << filePath << " is inaccessible or does not exist!" << std::endl;
                 continue;
             }
             uint16_t pnum = 0;
             while (!file.eof())
             {
                 packet.opcode = htons(DATA);
                 packet.block.pnum = htons(++pnum);
                 file.read(packet.block.filedata, sizeof(packet.block.filedata));
                 size_t plen = sizeof(packet.opcode) + sizeof(packet.block.pnum) + file.gcount();
                 bytes = sendto(sock, &packet, plen, 0,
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
                 bytes = recvfrom(sock, &packet, static_cast<netsize_t>(sizeof(packet)), 0, nullptr, nullptr);
                 if (ntohs(packet.opcode) == ERROR)
                 {
                     std::cerr << "Error occurred: " << packet.data << std::endl;
                     break;
                 }
             }
             std::cout << "File " << filePath << " successfully transfered!" << std::endl;
         }
         break;
     case WRQ:
         {
             std::filesystem::path filePath = packet.data;
             if (filePath.is_absolute())
             {
                 std::cerr << "File path " << filePath << " is absolute, continue..." << std::endl;
                 continue;
             }
             filePath = std::filesystem::path( FILES_PATH ) / filePath;
             packet.opcode = htons(ACK);
             packet.block.pnum = htons(0);
             size_t ackSize = sizeof(packet.opcode) + sizeof(packet.block.pnum);
             bytes = sendto(sock, &packet, ackSize, 0,
                            reinterpret_cast<sockaddr*>(&clientAddress), sizeof(clientAddress));
             if (bytes < static_cast<ssize_t>(ackSize))
             {
                 if (bytes == -1)
                 {
                     std::cerr << "Error sending ACK: " << std::strerror(errno) << std::endl;
                 }
                 else
                 {
                     std::cerr << "ACK sent incompletely." << std::endl;
                 }
                 continue;
             }
             
             std::cout << "Received WRQ for file: " << filePath << std::endl;
             std::ofstream file(filePath, std::ios::binary | std::ios::app);
             if (!file.is_open())
             {
                 std::cerr << "Cannot open file " << filePath << " for writing!" << std::endl;
                 continue;
             }

             uint16_t expectedPnum = 1;
             bool transferComplete = false;
             
             while (!transferComplete)
             {
                 bytes = recvfrom(sock, &packet, static_cast<netsize_t>(sizeof(packet)), 0,
                                  reinterpret_cast<sockaddr*>(&clientAddress), &clientLength);
                 if (bytes <= 0)
                 {
                     std::cerr << "Error receiving data or connection closed." << std::endl;
                     break;
                 }

                 uint16_t receivedOpcode = ntohs(packet.opcode);

                 if (receivedOpcode != DATA)
                 {
                     std::cerr << "Expected DATA packet, got opcode: 0x" << std::hex << receivedOpcode << std::dec << std::endl;
                     break;
                 }

                 uint16_t receivedPnum = ntohs(packet.block.pnum);

                 size_t dataLength = bytes - sizeof(packet.opcode) - sizeof(packet.block.pnum);

                 file.write(packet.block.filedata, dataLength);
                 if (!file.good())
                 {
                     std::cerr << "Error writing to file!" << std::endl;
                     break;
                 }

                 packet.opcode = htons(ACK);
                 packet.block.pnum = htons(receivedPnum);
                 size_t ackSize = sizeof(packet.opcode) + sizeof(packet.block.pnum);
                 bytes = sendto(sock, &packet, ackSize, 0,
                                reinterpret_cast<sockaddr*>(&clientAddress), sizeof(clientAddress));
                 if (bytes < static_cast<ssize_t>(ackSize))
                 {
                     std::cerr << "Error sending ACK." << std::endl;
                     break;
                 }

                 if (dataLength < 512)
                 {
                     transferComplete = true;
                     std::cout << "File " << filePath << " successfully received! (" 
                               << receivedPnum << " packets)" << std::endl;
                 }
                 
                 expectedPnum++;
             }
             
             file.close();
         }
         break;
     default:
         std::cerr << std::hex << "Incorrect opcode = 0x" << packet.opcode << std::dec << std::endl;
         break;
     }
 }
 close(sock);
 Cleanup();
 return 0;
}