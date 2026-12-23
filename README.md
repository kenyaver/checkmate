# Checkmate

C++ networked chess engine with an asynchronous TCP server built on **Asio**, tested with **GoogleTest**, and managed via **Bazel** (Bzlmod).

## Архитектура и папки

- `core/` — шахматная логика: доска, генератор и проверка ходов, парсинг UCI, детектор мата, пата и ничьих.
- `network/` — сетевая библиотека `server_lib` (`server_lib.hpp`, `server_lib.cpp`) и точка входа `server_main.cpp` для параллельных игровых комнат.
- `tests/` — юнит-тесты движка и сетевые интеграционные проверки `server_test.cpp` на GoogleTest.
- `main.cpp`, `BUILD.bazel`, `MODULE.bazel` — корневой бинарник и конфигурация зависимостей Bazel.

## Сборка и запуск

* Компиляция проекта: `bazel build //...`
* Прогон всех тестов: `bazel test //tests/... --test_output=errors`
* Запуск сервера (порт `5555` по умолчанию): `bazel run //network:chess_server`
* Запуск на своём порту: `bazel run //network:chess_server -- 8080`

## Текстовый протокол обмена

Обмен идёт по TCP строками UTF-8 с разделителем `\n` и лимитом буфера 512 байт.

### Команды игрока (`Client -> Server`)

* `MOVE <uci>` — отправка хода (пример: `MOVE e2e4`, превращение `MOVE e7e8q`).
* `RESIGN` — досрочная сдача в любой момент партии.
* `PING` — проверка связи с сервером (работает и в лобби, и в игре).

### Ответы сервера (`Server -> Client`)

* `WAITING_OPPONENT` — игрок поставлен в очередь ожидания соперника.
* `WELCOME white` / `WELCOME black` — назначенный цвет при старте комнаты.
* `START` — начало игры, ход белых.
* `MOVE <uci>` — подтверждение и рассылка легального хода обоим игрокам.
* `INVALID` / `NOT_YOUR_TURN` — отказ при неверном формате, нелегальном ходе или попытке походить вне очереди.
* `PONG` — ответ на `PING`.
* `OPPONENT_DISCONNECTED` — соперник закрыл соединение.
* `GAME_OVER <reason>` — финал партии (`checkmate_white`, `checkmate_black`, `stalemate`, `draw_50_moves`, `draw_insufficient_material`, `draw_threefold_repetition`, `resign_white`, `resign_black`).

## Roadmap

- [x] Движок правил в `core/` и проверка окончаний партии.
- [x] Асинхронный TCP-сервер `server_lib` с очередями отправки и асинхронным лобби.
- [x] Сетевые интеграционные тесты `server_test` на GoogleTest.
- [ ] Шахматные часы (`asio::steady_timer`) с контролем времени и инкрементом.
- [ ] Клиентское приложение (CLI / GUI) для подключения к серверу.
- [ ] Ничьи по соглашению (`DRAW_OFFER` / `DRAW_ACCEPT`), приватные комнаты и передача FEN.
