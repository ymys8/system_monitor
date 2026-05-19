#pragma once

#include "collector.h"
#include "crowserver.h"

#include <atomic>
#include <string>

/// Менеджер жизненного цикла сервера, управляющий сбором и отправкой метрик
class Manager
{
public:
    /// Конструктор
    Manager(const std::string &shm_name, uint16_t port, const std::string &static_path);
    /// Деструктор.
    ~Manager();

    /// Запускает Collector и CrowServer, затем входит в цикл передачи метрик
    void run();
    /// Устанавливает флаг завершения работы всех компонентов
    void stop();

private:
    Collector collector;              ///< Компонент сбора метрик из разделяемой памяти.
    CrowServer server;                ///< Компонент HTTP и WebSocket сервера.
    std::atomic<bool> running{false}; ///< Флаг активности менеджера.
};