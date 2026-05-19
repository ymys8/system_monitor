#pragma once

#include "metrics.hpp"

#include <atomic>
#include <string>

/// Интерфейс для отправки снимка системных метрик
class IPusher
{
public:
    /// Конструктор
    IPusher() = default;
    /// Деструктор
    virtual ~IPusher() = default;

    IPusher(const IPusher &) = delete;
    IPusher &operator=(const IPusher &) = delete;
    IPusher(IPusher &&) = delete;
    IPusher &operator=(IPusher &&) = delete;

    /// Отправить снимок метрик
    virtual void push(const SystemSnapshot &snapshot) const = 0;
};

/// Класс для отладки. Форматирует и выводит снимок в std::cout
class LogPusher : public IPusher
{
public:
    /// Конструктор
    LogPusher() = default;
    /// Деструктор
    ~LogPusher() override = default;

    /// Отправить снимок метрик
    void push(const SystemSnapshot &snapshot) const override;
};

/// Класс для отправки метрик на сервер через разделяемую память
class ShmPusher : public IPusher
{
public:
    /// Конструктор
    explicit ShmPusher(std::string shm_name);
    /// Деструктор
    ~ShmPusher() override;

    /// Отправить снимок метрик
    void push(const SystemSnapshot &snapshot) const override;

private:
    /// Инициализировать разделяемую память
    void init_shm();
    /// Очистить ресурсы
    void cleanup();

    std::string shm_name;             ///< Имя POSIX SHM-объекта
    int shm_fd{-1};                   ///< Файловый дескриптор SHM
    SharedMemoryLayout *shm{nullptr}; ///< Указатель на отображённый регион
};