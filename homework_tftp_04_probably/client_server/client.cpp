#include <network_common.hpp>
#include <iostream>
#include <fstream>
#include <cstring>

#pragma pack(push, 1)
struct TftpPacket {
    uint16_t opcode;
    union {
        struct {
            uint16_t pnum;
            char filedata[512];
        } block;
        char data[514];
    };
};
#pragma pack(pop)

int main() {
    Startup();
    socket_t sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET) return 1;

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(6969);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    std::string filename = "test_wrq.txt";

    // Создаем тестовый файл для отправки
    {
        std::ofstream out(filename);
        out << "Hello from TFTP Client! This is a test for WRQ.";
    }

    TftpPacket packet{};
    std::string mode = "octet";

    // Формируем WRQ пакет
    size_t offset = 0;
    strcpy_s(packet.data + offset, sizeof(packet.data) - offset, filename.c_str());
    offset += filename.size() + 1;
    strcpy_s(packet.data + offset, sizeof(packet.data) - offset, mode.c_str());
    offset += mode.size() + 1;

    packet.opcode = htons(0x0002); // WRQ

    sendto(sock, reinterpret_cast<char*>(&packet), static_cast<int>(sizeof(uint16_t) + offset), 0,
        reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr));

    std::cout << "WRQ sent. Waiting for ACK..." << std::endl;

    char buffer[1024];
    socklen_t len = sizeof(serverAddr);
    ssize_t bytes = recvfrom(sock, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr*>(&serverAddr), &len);

    if (bytes >= 4) {
        uint16_t op = ntohs(*reinterpret_cast<uint16_t*>(buffer));
        uint16_t pnum = ntohs(*reinterpret_cast<uint16_t*>(buffer + 2));

        if (op == 4 && pnum == 0) {
            std::cout << "ACK(0) received. Sending file data..." << std::endl;

            std::ifstream inFile(filename, std::ios::binary);
            uint16_t pCounter = 1;

            while (inFile) {
                TftpPacket dataPacket{};
                dataPacket.opcode = htons(0x0003); // DATA
                dataPacket.block.pnum = htons(pCounter);

                inFile.read(dataPacket.block.filedata, 512);
                std::streamsize readBytes = inFile.gcount();

                if (readBytes > 0) {
                    sendto(sock, reinterpret_cast<char*>(&dataPacket), static_cast<int>(4 + readBytes), 0,
                        reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr));

                    // Ждем ACK
                    recvfrom(sock, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr*>(&serverAddr), &len);
                    std::cout << "Packet " << pCounter << " sent." << std::endl;

                    if (readBytes < 512) break;
                }
                else break;
                pCounter++;
            }
            std::cout << "Transfer complete!" << std::endl;
        }
    }

    close(sock);
    Cleanup();
    return 0;
}