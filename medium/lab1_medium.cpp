/*
 * Лабораторная работа №1. Базовые системные вызовы сокетов и адресация в C/C++
 * СРЕДНИЙ уровень. Вариант 10.
 *
 * Параметры варианта:
 *   IP для bind : INADDR_ANY  (0.0.0.0 — все сетевые интерфейсы)
 *   Порт        : 7777
 *   Тип сокета  : SOCK_STREAM (TCP, потоковый)
 *
 * Задание:
 *   Добавить к базовому заданию привязку сокета к указанному локальному
 *   порту через bind(). Обработать ошибки (в том числе EADDRINUSE).
 *   Вывести список открытых дескрипторов из /proc/self/fd до и после close().
 *   Продемонстрировать, что дескриптор освобождается.
 *
 * Сборка:
 *   g++ -std=c++17 -Wall -Wextra -o lab1_medium lab1_medium.cpp
 */

#include <cstdint>        // uint16_t
#include <cstdio>         // printf, fprintf, perror, snprintf
#include <cstdlib>        // EXIT_SUCCESS, EXIT_FAILURE
#include <cstring>        // memset
#include <cerrno>         // errno
#include <unistd.h>       // close, readlink, ssize_t
#include <dirent.h>       // opendir, readdir, closedir, struct dirent
#include <sys/socket.h>   // socket, AF_INET, SOCK_STREAM
#include <netinet/in.h>   // sockaddr_in, INADDR_ANY
#include <arpa/inet.h>    // htons

// Параметры варианта №10 (средний уровень)
constexpr uint16_t SERVER_PORT = 7777;

/*
 * Выводит список открытых файловых дескрипторов процесса,
 * читая содержимое виртуальной файловой системы /proc/self/fd.
 * Это программный аналог команды: ls -la /proc/self/fd/
 */
static void print_open_fds(const char* header)
{
    printf("%s\n", header);

    DIR* dir = opendir("/proc/self/fd");
    if (dir == nullptr) {
        perror("opendir /proc/self/fd");
        return;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_name[0] == '.')   // пропускаем "." и ".."
            continue;

        char link_path[64];
        snprintf(link_path, sizeof(link_path), "/proc/self/fd/%s", entry->d_name);

        char target[256] = {};
        ssize_t n = readlink(link_path, target, sizeof(target) - 1);
        if (n >= 0)
            target[n] = '\0';

        printf("  fd %s -> %s\n", entry->d_name, (n >= 0) ? target : "?");
    }

    closedir(dir);
    printf("\n");
}

int main()
{
    // ============================================================
    // ШАГ 1. Создание TCP-сокета (SOCK_STREAM)
    // ============================================================
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    printf("Сокет создан успешно. Файловый дескриптор: %d\n", sockfd);

    // ============================================================
    // ШАГ 2. Заполнение структуры адреса (INADDR_ANY:7777)
    // ============================================================
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));   // обязательное обнуление!

    server_addr.sin_family      = AF_INET;
    server_addr.sin_port        = htons(SERVER_PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;       // слушаем все интерфейсы (0.0.0.0)

    // ============================================================
    // ШАГ 3. Привязка сокета к локальному адресу и порту (bind)
    // ============================================================
    if (bind(sockfd, reinterpret_cast<struct sockaddr*>(&server_addr),
             sizeof(server_addr)) < 0) {
        // Явная обработка ошибки EADDRINUSE (порт уже занят)
        if (errno == EADDRINUSE)
            fprintf(stderr, "bind: порт %u уже занят (EADDRINUSE)\n",
                    static_cast<unsigned>(SERVER_PORT));
        else
            perror("bind");
        close(sockfd);
        return EXIT_FAILURE;
    }
    printf("Сокет успешно привязан к 0.0.0.0:%u\n",
           static_cast<unsigned>(SERVER_PORT));

    // ============================================================
    // ШАГ 4. Список открытых дескрипторов ДО close()
    // ============================================================
    print_open_fds("--- Открытые дескрипторы ДО close() ---");

    // ============================================================
    // ШАГ 5. Демонстрация обработки EADDRINUSE
    // Пытаемся привязать второй сокет к тому же порту — ожидаемо получаем
    // EADDRINUSE, потому что первый сокет всё ещё держит порт 7777.
    // ============================================================
    printf("--- Демонстрация EADDRINUSE ---\n");
    int second_sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (second_sockfd >= 0) {
        struct sockaddr_in second_addr;
        memset(&second_addr, 0, sizeof(second_addr));
        second_addr.sin_family      = AF_INET;
        second_addr.sin_port        = htons(SERVER_PORT);
        second_addr.sin_addr.s_addr = INADDR_ANY;

        if (bind(second_sockfd, reinterpret_cast<struct sockaddr*>(&second_addr),
                 sizeof(second_addr)) < 0) {
            if (errno == EADDRINUSE)
                printf("Повторный bind() на порт %u: EADDRINUSE — порт занят (ожидаемо).\n",
                       static_cast<unsigned>(SERVER_PORT));
            else
                perror("bind (второй сокет)");
        }
        close(second_sockfd);
    }
    printf("\n");

    // ============================================================
    // ШАГ 6. Закрытие основного сокета
    // ============================================================
    if (close(sockfd) < 0) {
        perror("close");
        return EXIT_FAILURE;
    }
    printf("Сокет закрыт. Дескриптор %d освобождён.\n", sockfd);

    // ============================================================
    // ШАГ 7. Список открытых дескрипторов ПОСЛЕ close()
    // ============================================================
    print_open_fds("--- Открытые дескрипторы ПОСЛЕ close() ---");

    return EXIT_SUCCESS;
}
