#pragma once

#include "crow.h"
#include "metrics.hpp"

#include <atomic>
#include <string>
#include <thread>

/// HTTP и WebSocket сервер для отдачи статических файлов и стриминга метрик клиенту
class CrowServer
{
public:
    /// Конструктор
    CrowServer(uint16_t port, const std::string &static_path);
    /// Деструктор.
    ~CrowServer();

    /// Запускает Crow в отдельном потоке и регистрирует маршруты
    void run();
    /// Сериализует снимок метрик в JSON и отправляет подключённому клиенту
    void broadcast(const SystemSnapshot& snapshot);

private:
    /// Регистрирует HTTP и WebSocket маршруты в приложении Crow
    void setup_routes();

    /// Сериализует снимок метрик в JSON строку.
    std::string serialize(const SystemSnapshot& snapshot);

    crow::SimpleApp app;                              ///< Экземпляр Crow приложения.
    uint16_t port;                                    ///< Порт, на котором слушает сервер.
    std::string static_path;                          ///< Путь до директории со статическими файлами.
    SyncMetrics<crow::websocket::connection*> client; ///< Текущее WebSocket соединение.
    std::thread thread;                               ///< Поток, в котором выполняется Crow.
};