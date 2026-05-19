#pragma once

#include <cstring>
#include <cstdint>
#include <stdexcept>

namespace Utils
{

/// Скопировать строку в массив char
inline void safeCopy(char* dst, size_t dst_size, const char* src)
{
    std::strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}

/// Посчитать кол-во ненулевых битов
inline uint8_t countNonZeroBits(uint64_t bits)
{
    uint8_t count = 0;
    while (bits != 0)
    {
        bits &= bits - 1;
        ++count;
    }
    return count;
}

/// RAII обертка над pthread_mutex_t
struct MutexGuard
{
    /// Конструктор
    explicit MutexGuard(pthread_mutex_t &m) : mutex(m)
    {
        if (int rc = pthread_mutex_lock(&mutex); rc != 0)
        {
            throw std::runtime_error("Ошибка блокировка мьютекса");
        }
    }
    /// Деструктор
    ~MutexGuard()
    {
        pthread_mutex_unlock(&mutex);
    }

    MutexGuard(const MutexGuard &) = delete;
    MutexGuard &operator=(const MutexGuard &) = delete;

  private:
    pthread_mutex_t &mutex;
};

/// Обёртка над pthread_mutex_t удовлетворяющая концепту Lockable
struct PThreadMutex
{
    /// Конструктор 
    explicit PThreadMutex(pthread_mutex_t& m) : mutex(m) {}

    /// Захватывает мьютекс
    void lock()
    {
        if (int rc = pthread_mutex_lock(&mutex); rc != 0)
        {
            throw std::runtime_error("Ошибка блокировки мьютекса");
        }
    }

    /// Освобождает мьютекс
    void unlock()
    {
        pthread_mutex_unlock(&mutex);
    }

    /// Пытается захватить мьютекс без блокировки
    bool try_lock()
    {
        return pthread_mutex_trylock(&mutex) == 0;
    }

  private:
    pthread_mutex_t& mutex; ///< Ссылка на межпроцессный мьютекс
};
}