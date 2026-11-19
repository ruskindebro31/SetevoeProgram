/*
 * Лабораторная работа №1. Базовые системные вызовы сокетов и адресация в C/C++
 * ПРОДВИНУТЫЙ уровень. Вариант 10.
 *
 * Общее задание:
 *   Реализовать утилиту с аргументами командной строки:
 *       ./lab1_advanced <domain> <type> <ip> <port> [--bind]
 *   Утилита создаёт сокет, выводит дескриптор, заполняет адрес, выполняет
 *   bind() при наличии флага, выводит информацию. Обработать все ошибки.
 *   Проверить граничные случаи: неверный IP, порт > 65535, занятый порт,
 *   неверный тип сокета.
 *
 * Дополнительное требование варианта №10:
 *   Добавить обработку сигнала SIGINT для корректного закрытия сокета.
 *
 * Сборка:
 *   g++ -std=c++17 -Wall -Wextra -o lab1_advanced lab1_advanced.cpp
 *
 * Примеры запуска:
 *   ./lab1_advanced AF_INET  SOCK_DGRAM 10.0.0.1 161
 *   ./lab1_advanced AF_INET  SOCK_STREAM 0.0.0.0 7777 --bind
 *   ./lab1_advanced AF_INET6 SOCK_STREAM ::1 9000 --bind
 *   ./lab1_advanced AF_UNIX  SOCK_STREAM /tmp/my.sock --bind
 */

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <csignal>

#include <unistd.h>       // close, pause
#include <sys/socket.h>   // socket, sockaddr, sockaddr_storage, AF_*, SOCK_*
#include <sys/un.h>       // sockaddr_un
#include <netinet/in.h>   // sockaddr_in, sockaddr_in6, INET*_ADDRSTRLEN
#include <arpa/inet.h>    // htons, ntohs, inet_pton, inet_ntop

#include <iostream>
#include <string>
#include <vector>

// Глобальные переменные для обработчика сигнала.
// В обработчике можно безопасно менять только volatile sig_atomic_t.
static volatile sig_atomic_t g_got_sigint = 0;
static int g_sockfd = -1;   // закрывается в main(), а не в обработчике

// Обработчик SIGINT: только устанавливает флаг (async-signal-safe операция).
static void sigint_handler(int /*signum*/)
{
    g_got_sigint = 1;
}

// ---------------------------------------------------------------------------
// Вспомогательные функции
// ---------------------------------------------------------------------------

static void print_usage(const char* prog)
{
    std::cout << "Использование: " << prog
              << " <domain> <type> <ip> <port> [--bind]\n"
              << "  domain : AF_INET | AF_INET6 | AF_UNIX\n"
              << "  type   : SOCK_STREAM | SOCK_DGRAM\n"
              << "  ip     : IP-адрес (для AF_UNIX — путь к файлу сокета)\n"
              << "  port   : 0..65535 (для AF_UNIX игнорируется)\n"
              << "  --bind : выполнить bind() к указанному адресу\n";
}

// Преобразование строкового имени домена в константу.
static bool parse_family(const std::string& s, int& out)
{
    if (s == "AF_INET")  { out = AF_INET;  return true; }
    if (s == "AF_INET6") { out = AF_INET6; return true; }
    if (s == "AF_UNIX")  { out = AF_UNIX;  return true; }
    return false;
}

// Преобразование строкового имени типа сокета в константу.
static bool parse_type(const std::string& s, int& out)
{
    if (s == "SOCK_STREAM") { out = SOCK_STREAM; return true; }
    if (s == "SOCK_DGRAM")  { out = SOCK_DGRAM;  return true; }
    return false;
}

// Разбор порта с полной валидацией (граничный случай: порт > 65535).
static bool parse_port(const std::string& s, uint16_t& out)
{
    if (s.empty())
        return false;

    unsigned long v = 0;
    for (char c : s) {
        if (c < '0' || c > '9')
            return false;
        v = v * 10 + static_cast<unsigned long>(c - '0');
        if (v > 65535)
            return false;
    }
    out = static_cast<uint16_t>(v);
    return true;
}

// Преобразование sockaddr в человекочитаемый вид "IP:PORT" (или путь для UNIX).
static std::string addr_to_string(const struct sockaddr* sa)
{
    if (sa == nullptr)
        return "<null>";

    if (sa->sa_family == AF_INET) {
        const auto* in = reinterpret_cast<const struct sockaddr_in*>(sa);
        char ip[INET_ADDRSTRLEN] = {};
        if (inet_ntop(AF_INET, &in->sin_addr, ip, sizeof(ip)) == nullptr)
            return "<invalid>";
        return std::string(ip) + ":" + std::to_string(ntohs(in->sin_port));
    }

    if (sa->sa_family == AF_INET6) {
        const auto* in6 = reinterpret_cast<const struct sockaddr_in6*>(sa);
        char ip[INET6_ADDRSTRLEN] = {};
        if (inet_ntop(AF_INET6, &in6->sin6_addr, ip, sizeof(ip)) == nullptr)
            return "<invalid>";
        return "[" + std::string(ip) + "]:" + std::to_string(ntohs(in6->sin6_port));
    }

    if (sa->sa_family == AF_UNIX) {
        const auto* un = reinterpret_cast<const struct sockaddr_un*>(sa);
        return std::string(un->sun_path);
    }

    return "<unknown family>";
}

// ---------------------------------------------------------------------------
// Точка входа
// ---------------------------------------------------------------------------
int main(int argc, char* argv[])
{
    // ---- Разбор аргументов командной строки -------------------------------
    bool do_bind = false;
    std::vector<std::string> args;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--bind")
            do_bind = true;
        else
            args.push_back(a);
    }

    if (args.size() != 4) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    const std::string& domain_s = args[0];
    const std::string& type_s   = args[1];
    const std::string& ip_s     = args[2];
    const std::string& port_s   = args[3];

    int domain = 0;
    int type   = 0;
    uint16_t port = 0;

    if (!parse_family(domain_s, domain)) {
        std::cerr << "Ошибка: неизвестный домен '" << domain_s << "'\n";
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    if (!parse_type(type_s, type)) {   // граничный случай: неверный тип сокета
        std::cerr << "Ошибка: неизвестный тип сокета '" << type_s << "'\n";
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    if (domain != AF_UNIX && !parse_port(port_s, port)) {   // граничный случай: порт > 65535
        std::cerr << "Ошибка: некорректный порт '" << port_s
                  << "' (допустимо 0..65535)\n";
        return EXIT_FAILURE;
    }

    // ---- ШАГ 1. Создание сокета ------------------------------------------
    g_sockfd = socket(domain, type, 0);
    if (g_sockfd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    std::cout << "Сокет создан успешно. Файловый дескриптор: " << g_sockfd << "\n";

    // ---- ШАГ 2. Заполнение структуры адреса ------------------------------
    struct sockaddr_storage addr_storage;
    memset(&addr_storage, 0, sizeof(addr_storage));
    socklen_t addr_len = 0;

    if (domain == AF_INET) {
        auto* addr = reinterpret_cast<struct sockaddr_in*>(&addr_storage);
        addr->sin_family = AF_INET;
        addr->sin_port   = htons(port);

        int rc = inet_pton(AF_INET, ip_s.c_str(), &addr->sin_addr);
        if (rc == 0) {   // граничный случай: неверный IP
            std::cerr << "Ошибка: неверный формат IPv4-адреса '" << ip_s << "'\n";
            close(g_sockfd);
            return EXIT_FAILURE;
        }
        if (rc < 0) {
            perror("inet_pton");
            close(g_sockfd);
            return EXIT_FAILURE;
        }
        addr_len = sizeof(*addr);

    } else if (domain == AF_INET6) {
        auto* addr = reinterpret_cast<struct sockaddr_in6*>(&addr_storage);
        addr->sin6_family = AF_INET6;
        addr->sin6_port   = htons(port);

        int rc = inet_pton(AF_INET6, ip_s.c_str(), &addr->sin6_addr);
        if (rc == 0) {   // граничный случай: неверный IP (IPv6)
            std::cerr << "Ошибка: неверный формат IPv6-адреса '" << ip_s << "'\n";
            close(g_sockfd);
            return EXIT_FAILURE;
        }
        if (rc < 0) {
            perror("inet_pton");
            close(g_sockfd);
            return EXIT_FAILURE;
        }
        addr_len = sizeof(*addr);

    } else {   // AF_UNIX: адресом является путь к файлу сокета
        auto* addr = reinterpret_cast<struct sockaddr_un*>(&addr_storage);
        if (ip_s.empty() || ip_s.size() >= sizeof(addr->sun_path)) {
            std::cerr << "Ошибка: некорректный путь UNIX-сокета (слишком длинный или пустой)\n";
            close(g_sockfd);
            return EXIT_FAILURE;
        }
        addr->sun_family = AF_UNIX;
        std::strncpy(addr->sun_path, ip_s.c_str(), sizeof(addr->sun_path) - 1);
        addr_len = static_cast<socklen_t>(offsetof(struct sockaddr_un, sun_path)
                                          + ip_s.size() + 1);
    }

    std::cout << "Адрес заполнен: "
              << addr_to_string(reinterpret_cast<struct sockaddr*>(&addr_storage))
              << "\n";

    // ---- ШАГ 3. Привязка сокета (bind) при наличии флага -----------------
    if (do_bind) {
        if (bind(g_sockfd, reinterpret_cast<struct sockaddr*>(&addr_storage),
                 addr_len) < 0) {
            if (errno == EADDRINUSE)   // граничный случай: занятый порт
                std::cerr << "Ошибка bind(): адрес/порт уже занят (EADDRINUSE)\n";
            else
                perror("bind");
            close(g_sockfd);
            return EXIT_FAILURE;
        }

        // Уточняем фактический адрес через getsockname (важно при порте 0).
        struct sockaddr_storage bound;
        socklen_t bound_len = sizeof(bound);
        if (getsockname(g_sockfd, reinterpret_cast<struct sockaddr*>(&bound),
                        &bound_len) == 0)
            std::cout << "Сокет привязан к "
                      << addr_to_string(reinterpret_cast<struct sockaddr*>(&bound))
                      << "\n";
        else
            std::cout << "Сокет привязан (getsockname не удался)\n";
    }

    // ---- ШАГ 4. Установка обработчика сигнала SIGINT ---------------------
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;   // без SA_RESTART, чтобы pause() вернулся по сигналу

    if (sigaction(SIGINT, &sa, nullptr) < 0) {
        perror("sigaction");
        close(g_sockfd);
        return EXIT_FAILURE;
    }

    std::cout << "Сокет открыт. Нажмите Ctrl+C (SIGINT) для корректного закрытия...\n";
    while (!g_got_sigint) {
        pause();   // прерывается сигналом SIGINT
    }

    // ---- ШАГ 5. Корректное закрытие сокета после SIGINT ------------------
    std::cout << "\nПолучен SIGINT. Закрываем сокет (дескриптор "
              << g_sockfd << ")...\n";
    if (close(g_sockfd) < 0) {
        perror("close");
        return EXIT_FAILURE;
    }
    g_sockfd = -1;
    std::cout << "Сокет закрыт корректно.\n";

    return EXIT_SUCCESS;
}
