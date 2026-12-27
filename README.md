Checkmate

C++ networked chess engine with an asynchronous TCP server built on Asio, tested with GoogleTest, and managed via Bazel (Bzlmod).

Архитектура и папки

• core/ — шахматная логика: доска, генератор и проверка ходов, парсинг UCI, детектор мата, пата и ничьих.
• network/ — сетевая библиотека server_lib (ChessServer, GameSession, PlayerConnection, ServerConfig, common) и точка входа server_main.cpp для параллельных игровых комнат с контролем времени.
• tests/ — юнит-тесты движка, конфигурации и сетевые интеграционные проверки server_test.cpp на GoogleTest.
• main.cpp, BUILD.bazel, MODULE.bazel — корневой бинарник и конфигурация зависимостей Bazel.
• Dockerfile, docker-compose.yml, .dockerignore — многоэтапная сборка и запуск сервера в Docker.

Сборка и запуск


Локально через Bazel

• Компиляция проекта: bazel build //...
• Прогон всех тестов: bazel test //tests/... --test_output=errors
• Запуск сервера (по умолчанию порт 5555 и контроль 5+0): bazel run //network:chess_server
• Запуск со своими параметрами через переменные окружения:bash
CHESS_PORT=8080 CHESS_TIME=3+2 bazel run //network:chess_server
Используйте код с осторожностью.

В Docker

• Сборка и запуск через Docker Compose: docker compose up --build -d
• Ручной запуск контейнера с настройками:bash
docker build -t checkmate-server .
docker run -d -p 8080:8080 -e CHESS_PORT=8080 -e CHESS_TIME=3+2 checkmate-server
Используйте код с осторожностью.

Переменные окружения

• CHESS_PORT — TCP-порт сервера (1..65535, по умолчанию 5555).
• CHESS_TIME — контроль времени в формате M+S (минуты + добавка в секундах за ход, например 3+2 или 10, по умолчанию 5+0).

Текстовый протокол обмена

Обмен идёт по TCP строками UTF-8 с разделителем \n и лимитом буфера 512 байт.

Команды игрока (Client -> Server)

• MOVE <uci> — отправка хода (пример: MOVE e2e4, превращение MOVE e7e8q).
• RESIGN — досрочная сдача в любой момент партии.
• PING — проверка связи с сервером (работает и в лобби, и в игре).

Ответы сервера (Server -> Client)

• WAITING_OPPONENT — игрок поставлен в очередь ожидания соперника.
• WELCOME white / WELCOME black — назначенный цвет при старте комнаты.
• TIME_CONTROL <base_ms> <inc_ms> — параметры контроля времени при старте партии в миллисекундах (например, TIME_CONTROL 180000 2000).
• START — начало игры, ход белых.
• MOVE <uci> — подтверждение и рассылка легального хода обоим игрокам.
• CLOCK <white_ms> <black_ms> — актуальный остаток времени белых и чёрных в миллисекундах (отправляется после каждого хода и при падении флага).
• INVALID / NOT_YOUR_TURN — отказ при неверном формате, нелегальном ходе или попытке походить вне очереди.
• PONG — ответ на PING.
• OPPONENT_DISCONNECTED — соперник закрыл соединение.
• GAME_OVER <reason> — финал партии (checkmate_white, checkmate_black, stalemate, draw_50_moves, draw_insufficient_material, draw_threefold_repetition, resign_white, resign_black, timeout_white, timeout_black).

Roadmap

• [x] Движок правил в core/ и проверка окончаний партии.
• [x] Асинхронный TCP-сервер server_lib с очередями отправки и асинхронным лобби.
• [x] Сетевые интеграционные тесты server_test на GoogleTest.
• [x] Шахматные часы (asio::steady_timer) с контролем времени и инкрементом.
• [ ] Клиентское приложение (CLI / GUI) для подключения к серверу.
• [ ] Ничьи по соглашению (DRAW_OFFER / DRAW_ACCEPT), приватные комнаты и передача FEN.