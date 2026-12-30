# Этап 1: Сборка бинарника через Bazel
FROM ubuntu:24.04 AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    curl ca-certificates build-essential lld binutils-x86-64-linux-gnu git unzip zip \
    && rm -rf /var/lib/apt/lists/*

# Установка Bazelisk (автоматически подтянет нужную версию Bazel из проекта)
COPY bazel-bin-host /usr/local/bin/bazel
RUN chmod +x /usr/local/bin/bazel

WORKDIR /app
COPY . .

# Собираем релизный бинарник
RUN bazel build -c opt --linkopt=-fuse-ld=lld //network:chess_server

# Этап 2: Минимальный образ для запуска
FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends \
    libstdc++6 ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY --from=builder /app/bazel-bin/network/chess_server /usr/local/bin/chess_server

ENV CHESS_PORT=5555
ENV CHESS_TIME=5+0

EXPOSE 5555

ENTRYPOINT ["chess_server"]
