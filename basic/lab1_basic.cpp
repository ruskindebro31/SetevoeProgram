/*
 * Лабораторная работа №1. Базовые системные вызовы сокетов и адресация в C/C++
 * БАЗОВЫЙ уровень. Вариант 10.
 *
 * Параметры варианта:
 *   Домен      : AF_INET      (IPv4)
 *   Тип сокета : SOCK_DGRAM   (UDP, датаграммы)
 *   IP-адрес   : 10.0.0.1
 *   Порт       : 161          (SNMP)
 *
 * Задание:
 *   Создать сокет заданного типа, заполнить структуру sockaddr_in для
 *   указанного IP и порта, преобразовать порт через htons(), IP через
 *   inet_pton(), вывести дескриптор и адрес в текстовом виде.
 *   Обязательна проверка всех системных вызовов.
 *
 * Сборка:
 *   g++ -std=c++17 -Wall -Wextra -o lab1_basic lab1_basic.cpp
 */

#include <cstdint>       // uint16_t
#include <cstdio>        // printf, fprintf, perror
#include <cstdlib>       // EXIT_SUCCESS, EXIT_FAILURE
#include <cstring>       // memset
#include <cerrno>        // errno
#include <unistd.h>      // close
#include <sys/socket.h>  // socket, AF_INET, SOCK_DGRAM
#include <netinet/in.h>  // sockaddr_in, in_addr, INET_ADDRSTRLEN
#include <arpa/inet.h>   // htons, ntohs, inet_pton, inet_ntop

// Параметры варианта №10 (базовый уровень)
constexpr const char* SERVER_IP   = "10.0.0.1";
constexpr uint16_t    SERVER_PORT = 161;

int main()
{
    // ============================================================
    // ШАГ 1. Создание UDP-сокета (SOCK_DGRAM — датаграммы, без соединения)
    // ============================================================
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    printf("Сокет создан успешно. Файловый дескриптор: %d\n", sockfd);

    // ============================================================
    // ШАГ 2. Заполнение структуры адреса
    // ============================================================
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));   // обязательное обнуление!

    server_addr.sin_family = AF_INET;               // семейство IPv4
    server_addr.sin_port   = htons(SERVER_PORT);    // порт -> сетевой порядок байт

    // Преобразование IP-адреса из текстового вида в бинарный
    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
        if (errno == 0)
            fprintf(stderr, "Ошибка: неверный формат IP-адреса '%s'\n", SERVER_IP);
        else
            perror("inet_pton");
        close(sockfd);
        return EXIT_FAILURE;
    }
    printf("Адрес заполнен: %s:%u\n", SERVER_IP,
           static_cast<unsigned>(SERVER_PORT));

    // ============================================================
    // ШАГ 3. Обратное преобразование адреса в текст (проверка)
    // ============================================================
    char ip_str[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &server_addr.sin_addr, ip_str, sizeof(ip_str)) == nullptr) {
        perror("inet_ntop");
        close(sockfd);
        return EXIT_FAILURE;
    }
    printf("Проверка адреса: %s:%u\n", ip_str,
           static_cast<unsigned>(ntohs(server_addr.sin_port)));

    // ============================================================
    // ШАГ 4. Демонстрация преобразования порядка байт
    // ============================================================
    printf("\n--- Преобразование порядка байт ---\n");
    printf("Порт (десятичный):      %u\n", static_cast<unsigned>(SERVER_PORT));
    printf("Порт (hex, host):       0x%04X\n", static_cast<unsigned>(SERVER_PORT));
    // На x86 (Little-Endian) число хранится младшим байтом вперёд.
    // htons() переставляет байты так, чтобы в сети (Big-Endian) оно читалось верно.
    printf("После htons() (на x86): 0x%04X\n",
           static_cast<unsigned>(htons(SERVER_PORT)));
    printf("После ntohs() (на x86): 0x%04X\n",
           static_cast<unsigned>(ntohs(htons(SERVER_PORT))));

    // ============================================================
    // ШАГ 5. Вывод информации о сокете
    // ============================================================
    printf("\n--- Информация о сокете ---\n");
    printf("Файловый дескриптор: %d\n", sockfd);
    printf("Семейство адресов:   AF_INET (%d)\n", server_addr.sin_family);
    printf("Порт (сетевой):      0x%04X\n",
           static_cast<unsigned>(ntohs(server_addr.sin_port)));
    printf("IP-адрес:            %s\n", ip_str);

    // ============================================================
    // ШАГ 6. Закрытие сокета
    // ============================================================
    if (close(sockfd) < 0) {
        perror("close");
        return EXIT_FAILURE;
    }
    printf("\nСокет закрыт. Дескриптор %d освобождён.\n", sockfd);

    return EXIT_SUCCESS;
}
