# Лабораторная работа №1 — Базовые системные вызовы сокетов и адресация в C/C++

**Дисциплина:** Сетевые технологии программирования (СЕТП)  
**Вариант:** 10  
**Язык:** C++ (стандарт C++17)  
**Студент:** Рашевский Роман Романович, гр. ПИЖ-б-о-24-1  
**Проверил:** Белик А. И.  
**Репозиторий:** https://github.com/ruskindebro31/SetevoeProgram

## Цель работы

Изучить базовые системные вызовы сокетов в UNIX-подобных ОС, освоить создание
TCP- и UDP-сокетов, заполнение структур адресов и привязку сокета к локальному
адресу.

## Параметры варианта №10

| Уровень      | Домен    | Тип сокета   | IP-адрес / bind | Порт   | Доп. требование            |
|--------------|----------|--------------|-----------------|--------|----------------------------|
| Базовый      | AF_INET  | SOCK_DGRAM   | 10.0.0.1        | 161    | —                          |
| Средний      | AF_INET  | SOCK_STREAM  | INADDR_ANY      | 7777   | bind(), /proc/self/fd      |
| Продвинутый  | CLI      | CLI          | аргументы       | аргум. | обработка сигнала SIGINT   |

## Структура репозитория

```
SetevoeProgram/
├── basic/       lab1_basic.cpp    — базовый уровень (вариант 10)
├── medium/      lab1_medium.cpp   — средний уровень (вариант 10)
├── advanced/    lab1_advanced.cpp — продвинутый уровень (вариант 10)
├── report/      отчёт по лабораторной работе
├── Makefile
└── README.md
```

## Методика выполнения

### Базовый уровень — пошагово

1. Взять параметры варианта: домен `AF_INET`, тип `SOCK_DGRAM`, IP `10.0.0.1`, порт `161`.
2. Создать сокет: `int fd = socket(AF_INET, SOCK_DGRAM, 0);`
3. Обнулить структуру: `memset(&addr, 0, sizeof(addr));`
4. Заполнить поля: `addr.sin_family = AF_INET;` и `addr.sin_port = htons(161);` (сетевой порядок байт).
5. Преобразовать IP: `inet_pton(AF_INET, "10.0.0.1", &addr.sin_addr);`
6. Для проверки выполнить обратное преобразование: `inet_ntop(...)`.
7. Вывести дескриптор и адрес в текстовом виде.
8. Проверить возвращаемые значения всех вызовов (`socket`, `inet_pton`, `inet_ntop`, `close`).
9. Закрыть сокет: `close(fd);`

### Средний уровень — пошагово

1. Выполнить шаги базового уровня (тип `SOCK_STREAM`).
2. Заполнить адрес для `bind`: `sin_addr.s_addr = INADDR_ANY;`, `sin_port = htons(7777);`
3. Привязать сокет: `bind(fd, (struct sockaddr*)&addr, sizeof(addr));`
4. Обработать ошибку `EADDRINUSE` (порт занят) через `errno`.
5. Прочитать `/proc/self/fd` (аналог `ls -la /proc/self/fd`) — вывести список дескрипторов.
6. Закрыть сокет: `close(fd);`
7. Снова прочитать `/proc/self/fd` и показать, что дескриптор исчез (освобождён).

### Продвинутый уровень — пошагово

1. Разобрать аргументы: `<domain> <type> <ip> <port> [--bind]`.
2. Провалидировать домен (`AF_INET`/`AF_INET6`/`AF_UNIX`), тип (`SOCK_STREAM`/`SOCK_DGRAM`), порт (`0..65535`) и IP (`inet_pton`).
3. Создать сокет с выбранными параметрами.
4. Заполнить `sockaddr_in`/`sockaddr_in6`/`sockaddr_un`.
5. При наличии `--bind` выполнить `bind()` и обработать `EADDRINUSE`.
6. Вывести дескриптор и фактический адрес (`getsockname`).
7. Установить обработчик `SIGINT` (`sigaction`), дождаться Ctrl+C.
8. По сигналу корректно закрыть сокет и завершиться.
9. Проверить граничные случаи: неверный IP, порт > 65535, занятый порт, неверный тип.

## Сборка

Программы используют POSIX-сокеты, поэтому собираются в UNIX-подобной среде
(Linux, macOS, BSD) или в WSL 2.

```bash
# Все три программы сразу
make

# Или вручную
g++ -std=c++17 -Wall -Wextra -o lab1_basic    basic/lab1_basic.cpp
g++ -std=c++17 -Wall -Wextra -o lab1_medium   medium/lab1_medium.cpp
g++ -std=c++17 -Wall -Wextra -o lab1_advanced advanced/lab1_advanced.cpp
```

## Запуск

### Базовый уровень

```bash
./lab1_basic
```

Создаёт UDP-сокет (`SOCK_DGRAM`), заполняет адрес `10.0.0.1:161` (порт SNMP),
преобразует порт через `htons()` и IP через `inet_pton()`, выводит дескриптор и
адрес в текстовом виде.

### Средний уровень

```bash
./lab1_medium
```

Создаёт TCP-сокет (`SOCK_STREAM`), привязывает его к `INADDR_ANY:7777` через
`bind()`, обрабатывает `EADDRINUSE`, выводит список открытых дескрипторов из
`/proc/self/fd` до и после `close()`.

### Продвинутый уровень

```bash
./lab1_advanced <domain> <type> <ip> <port> [--bind]
```

Поддерживаемые домены: `AF_INET`, `AF_INET6`, `AF_UNIX`.  
Поддерживаемые типы: `SOCK_STREAM`, `SOCK_DGRAM`.

Примеры:

```bash
# UDP-сокет для 10.0.0.1:161 (без bind)
./lab1_advanced AF_INET SOCK_DGRAM 10.0.0.1 161

# TCP-сокет с привязкой к 0.0.0.0:7777
./lab1_advanced AF_INET SOCK_STREAM 0.0.0.0 7777 --bind

# IPv6
./lab1_advanced AF_INET6 SOCK_STREAM ::1 9000 --bind
```

После запуска программа ждёт нажатия **Ctrl+C** (сигнал SIGINT) и корректно
закрывает сокет — это дополнительное требование варианта №10.

Проверка граничных случаев:

```bash
./lab1_advanced AF_INET SOCK_STREAM 999.1.1.1 8080   # неверный IP → inet_pton = 0
./lab1_advanced AF_INET SOCK_STREAM 10.0.0.1 70000   # порт > 65535 → ошибка
./lab1_advanced AF_INET SOCK_RAW    10.0.0.1 8080    # неверный тип → ошибка
./lab1_advanced AF_INET SOCK_STREAM 10.0.0.1 7777 --bind   # занятый порт → EADDRINUSE
```

## Ответы на контрольные вопросы

Полные развёрнутые ответы на 15 контрольных вопросов приведены в отчёте
(`report/`).

## Кодировка и запуск в VS Code

Исходники и вывод программ — в **UTF-8**. Если в терминале кириллица
отображается «кракозябрами», значит терминал работает в cp866/cp1251
(типичная ситуация для Windows).

### Рекомендуется: терминал WSL (UTF-8 по умолчанию)

1. Установи расширение **WSL** в VS Code.
2. `Ctrl+Shift+P` → **WSL: New Window** (или **Remote-WSL: Open Folder in WSL**).
3. В терминале Ubuntu:

   ```bash
   make
   ./lab1_basic
   ```

### Если запускаешь в Windows-терминале (cmd / PowerShell)

- cmd: `chcp 65001`
- PowerShell:

  ```powershell
  chcp 65001
  [Console]::OutputEncoding = [System.Text.Encoding]::UTF8
  $OutputEncoding = [System.Text.Encoding]::UTF8
  ```

- Запускай программу **в этом же** терминале: кнопка «Run» создаёт новый
  процесс с cp866 — используй ручной запуск.
- Code Runner: `"code-runner.runInTerminal": true`.

> Программы используют POSIX-сокеты (`<sys/socket.h>`), поэтому компилируются
> только в Linux/WSL/macOS — не в нативном Windows.
> Необязательные задачи сборки можно выбрать в VS Code через
> `Terminal → Run Build Task` (файл `.vscode/tasks.json`).

## Требования к среде

- ОС: Linux / macOS / BSD или WSL 2
- Компилятор: `g++` (GCC) с поддержкой C++17
