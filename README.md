# System Monitor

Веб-приложение для мониторинга загрузки ресурсов Linux-ПК в реальном времени. 
Метрики собираются из `/proc` и `/sys`, передаются в HTTP/WebSocket-сервер через POSIX
shared memory и отображаются в браузере с обновлением раз в секунду.

## Метрики

- Загрузка CPU: общая и по каждому ядру, частоты, температура
- Память: RAM и swap (использовано / доступно / всего)
- Сеть: текущая и накопленная скорость по каждому интерфейсу
- Диски: использование, скорость чтения/записи
- Процессы: PID, имя, пользователь, состояние, % CPU, RAM
- Статика хоста: hostname, ОС, ядро, архитектура, модель CPU

## Архитектура

- `backend` — отдельный исполняемый файл, читает `/proc`, считает дельты
  по сети и дискам, складывает снимок в shared memory.
- `server` — HTTP/WebSocket-сервер на Crow, отдаёт статические файлы из
  `static/` и стримит снимок клиенту через WebSocket в формате JSON.
- `frontend` — TypeScript + Chart.js, собирается через Vite в `static/`,
  откуда сервер его раздаёт.

## Требования

### Системные пакеты

```bash
sudo apt update
sudo apt install -y \
    build-essential \
    cmake \
    git \
    nodejs \
    npm
```

Минимальные версии: `cmake ≥ 3.16`, компилятор с поддержкой C++17, `node ≥ 18`.

### C++ зависимости

Подтягиваются автоматически через `FetchContent` при первой сборке:

- [Crow](https://github.com/CrowCpp/Crow) — HTTP/WebSocket-фреймворк
- [Asio](https://github.com/chriskohlhoff/asio) `1.28.0`
- [nlohmann/json](https://github.com/nlohmann/json) `3.11.3`

### Frontend-зависимости

Описаны в `frontend/package.json`, устанавливаются через `npm install`:

- `typescript` — компилятор TS
- `vite` — сборщик
- `chart.js` — графики в UI

## Сборка

### 1. Frontend

Сборка фронтенда:

```bash
cd frontend
npm install
npm run build
cd ..
```

### 2. Backend + Server (C++)

Из корня репозитория:

```bash
cmake -S . -B build
cmake --build build
```

Получающиеся бинарники:

- `build/bin/backend` — сборщик метрик
- `build/bin/server` — HTTP/WebSocket-сервер

## Запуск

Нужно запустить **два процесса** в любом порядке.

В одном терминале — сборщик метрик:

```bash
./build/bin/backend
```

В другом — сервер (важно: запускать из корня репозитория, чтобы
относительный путь `./static` указывал на собранный фронтенд):

```bash
./build/bin/server
```

Откройте в браузере:

```
http://localhost:8080/
```

Корректное завершение — `Ctrl+C`.

## Структура проекта

```
.
├── CMakeLists.txt
├── README.md
│
├── common/
│   ├── CMakeLists.txt
│   └── include/
│       ├── metrics.hpp
│       └── utils.hpp
│
├── backend/
│   ├── CMakeLists.txt
│   ├── include/
│   │   ├── collectmanager.h
│   │   ├── collector.h        # парсинг /proc и /sys
│   │   └── pusher.h           # запись снимка
│   └── src/
│       ├── main.cpp
│       ├── collectmanager.cpp
│       ├── collector.cpp
│       └── pusher.cpp
│
├── server/
│   ├── CMakeLists.txt
│   ├── include/
│   │   ├── manager.h          # жизненный цикл server-процесса
│   │   ├── collector.h        # читатель снимка из SHM
│   │   └── crowserver.h       # Crow-приложение, маршруты, сериализация
│   └── src/
│       ├── main.cpp
│       ├── manager.cpp
│       ├── collector.cpp
│       └── crowserver.cpp
│
├── frontend/
│   ├── package.json
│   ├── tsconfig.json
│   ├── vite.config.ts
│   ├── index.html
│   ├── style.css
│   └── src/
│       ├── main.ts            # точка входа, инициализация
│       ├── connection.ts      # WebSocket-клиент с авто-переподключением
│       ├── renderer.ts        # обновление DOM
│       ├── charts.ts          # графики Chart.js
│       ├── types.ts           # типы снимка (зеркало C++ структур)
│       └── utils.ts           # форматирование
│
└── static/                 # собранный фронтенд
    ├── index.html
    ├── index.js
    └── index.css
```
