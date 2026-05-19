#pragma once

#include <cstdint>
#include <ctime>
#include <mutex>
#include <string>
#include <atomic>

/// Максимальное количество логических ядер CPU
inline constexpr size_t MAX_CPU_CORES = 256;
/// Максимальное количество процессов
inline constexpr size_t MAX_PROCESSES = 1024;
/// Максимальное количество сетевых интерфейсов
inline constexpr size_t MAX_NET_IFACES = 16;
/// Максимальное количество дисковых устройств
inline constexpr size_t MAX_DISK_DEVS = 16;
/// Максимальная длина строки с названием модели процессора
inline constexpr size_t CPU_MODEL_LEN = 128;
/// Максимальная длина строки с именем процесса
inline constexpr size_t PROC_NAME_LEN = 64;
/// Максимальная длина строки с именем владельца процесса
inline constexpr size_t PROC_USER_LEN = 64;
/// Максимальная длина строки с именем сетевого интерфейса
inline constexpr size_t IFACE_NAME_LEN = 32;
/// Максимальная длина строки с именем дискового устройства
inline constexpr size_t DISK_NAME_LEN = 64;
/// Максимальная длина строки с точкой монтирования файловой системы
inline constexpr size_t MOUNT_POINT_LEN = 128;
/// Максимальная длина строки с именем хоста
inline constexpr size_t HOSTNAME_LEN = 64;
/// Максимальная длина строки с версией ядра
inline constexpr size_t KERNEL_VER_LEN = 128;
/// Максимальная длина строки с именем операционной системы
inline constexpr size_t OS_NAME_LEN = 64;
/// Максимальная длина строки с архитектурой машины
inline constexpr size_t ARCH_LEN = 32;

/// Имя разделяемой памяти для связи бекэнда и сервера
inline const std::string SHM_NAME = "/proc_metrics";

/// Общие сведения об операционной системе и хосте, не изменяющиеся во время работы
struct SystemStaticInfo
{
    char hostname[HOSTNAME_LEN];         ///< Сетевое имя хоста
    char os_name[OS_NAME_LEN];           ///< Имя операционной системы
    char kernel_version[KERNEL_VER_LEN]; ///< Версия ядра
    char architecture[ARCH_LEN];         ///< Архитектура машины
};

/// Статические характеристики процессора, не изменяющиеся во время работы
struct CpuStaticInfo
{
    char model_name[CPU_MODEL_LEN]; ///< Читаемое название модели процессора
    uint32_t core_count;            ///< Количество физических ядер
    uint32_t logical_count;         ///< Количество логических процессоров
};

/// Статические характеристики оперативной памяти
struct MemStaticInfo
{
    uint64_t ram_total_mb;  ///< Общий объём установленной RAM
    uint64_t swap_total_mb; ///< Общий объём пространства подкачки
};

/// Статические характеристики одного дискового раздела
struct DiskDevStaticInfo
{
    char device_name[DISK_NAME_LEN];   ///< Имя блочного устройства в ядре
    char mount_point[MOUNT_POINT_LEN]; ///< Точка монтирования раздела
    double total_gb;                   ///< Общая ёмкость файловой системы
};

/// Статические характеристики всех дисковых разделов
struct DiskStaticInfo
{
    DiskDevStaticInfo devices[MAX_DISK_DEVS]; ///< Массив статических характеристик разделов
    uint32_t device_count;                    ///< Количество заполненных записей
};

/// Полный набор устойчивых метрик системы, собираемых один раз при запуске
struct StaticInfo
{
    SystemStaticInfo system; ///< Общие сведения об ОС и хосте
    CpuStaticInfo cpu;       ///< Характеристики процессора
    MemStaticInfo mem;       ///< Общий объём RAM и подкачки
    DiskStaticInfo disk;     ///< Статические характеристики дисковых разделов
};

/// Снимок загрузки одного логического ядра CPU.
struct CpuCoreSnapshot
{
    float usage_percent; ///< Загрузка данного логического ядра
    float frequency_mhz; ///< Текущая рабочая частота ядра
};

/// Агрегированные метрики CPU
struct CpuMetrics
{
    float total_usage_percent;            ///< Суммарная загрузка CPU по всем ядрам
    float temperature_celsius;            ///< Температура процессора в °C
    CpuCoreSnapshot cores[MAX_CPU_CORES]; ///< Массив снимков по каждому ядру
    uint32_t core_count;                  ///< Количество заполненных записей
};

/// Снимок загрузки оперативной памяти и раздела подкачки
struct MemMetrics
{
    uint64_t ram_used_mb;      ///< Используемый объём RAM
    uint64_t ram_available_mb; ///< Доступный для новых выделений объём RAM
    uint64_t swap_used_mb;     ///< Используемый объём подкачки
};

/// Состояние процесса
enum class ProcessState : char
{
    Running = 'R',   ///< Выполняется
    Sleeping = 'S',  ///< Спит
    DiskSleep = 'D', ///< Ожидает I/O
    Zombie = 'Z',    ///< Зомби
    Stopped = 'T',   ///< Остановлен
    Unknown = '?',   ///< Состояние не удалось определить
};

/// Метрики одного процесса, снятые в конкретный момент времени.
struct ProcessEntry
{
    int32_t pid;              ///< Идентификатор процесса
    char name[PROC_NAME_LEN]; ///< Короткое имя процесса в скобках
    char user[PROC_USER_LEN]; ///< Имя владельца
    ProcessState state;       ///< Однобуквенный статус процесса, сообщаемый ядром
    float cpu_percent;        ///< Загрузка CPU процессом
    uint64_t ram_rss_mb;      ///< Resident Set Size
    float ram_percent;        ///< RSS как доля от общего объёма RAM
};

/// Снимок полной таблицы процессов на одном интервале опроса.
struct ProcessMetrics
{
    ProcessEntry entries[MAX_PROCESSES]; ///< Массив снятых записей о процессах
    uint32_t process_count;              ///< Количество заполненных записей
};

/// Метрики одного сетевого интерфейса на одном интервале опроса.
struct NetIfaceSnapshot
{
    char name[IFACE_NAME_LEN]; ///< Имя интерфейса
    float rx_rate_kbps;        ///< Текущая скорость приёма
    float tx_rate_kbps;        ///< Текущая скорость передачи
    uint64_t rx_total_mb;      ///< Суммарно принято с момента поднятия интерфейса
    uint64_t tx_total_mb;      ///< Суммарно передано с момента поднятия интерфейса
};

/// Снимок метрик всех сетевых интерфейсов на одном интервале опроса.
struct NetMetrics
{
    NetIfaceSnapshot ifaces[MAX_NET_IFACES]; ///< Массив метрик по интерфейсам
    uint32_t iface_count;                    ///< Количество заполненных метрик по интерфейсам
};

/// Динамические метрики одного блочного устройства.
struct DiskDevSnapshot
{
    float read_rate_kbps;  ///< Текущая скорость чтения
    float write_rate_kbps; ///< Текущая скорость записи
    double used_gb;        ///< Занятое место
    double free_gb;        ///< Свободное место
    float usage_percent;   ///< Заполненность файловой системы в процентах
};

/// Снимок динамических метрик всех дисковых устройств
struct DiskMetrics
{
    DiskDevSnapshot devices[MAX_DISK_DEVS]; ///< Массив метрик по устройствам
    uint32_t device_count;                  ///< Количество заполненных метрик по устройствам
};

/// Обертка над метриками для синхронизации доступа
template <typename T> struct SyncMetrics
{
    std::mutex mutex; ///< Защищает одновременный доступ к data
    T data{};         ///< Последний снимок метрик, записанный потоком сбора
};

/// Полный снимок всех метрик системы — устойчивых и изменяемых
struct SystemSnapshot
{
    StaticInfo static_info;   ///< Устойчивые метрики, собранные один раз при запуске
    CpuMetrics cpu;           ///< Динамические метрики CPU
    MemMetrics mem;           ///< Динамические метрики оперативной памяти
    ProcessMetrics processes; ///< Динамические метрики таблицы процессов
    NetMetrics net;           ///< Динамические метрики сетевых интерфейсов
    DiskMetrics disk;         ///< Динамические метрики дисковых устройств
};

/// Структура для отправки метрик на сервер
struct SharedMemoryLayout
{
    pthread_mutex_t mutex;                     ///< Межпроцессный мьютекс
    SystemSnapshot data;                       ///< Последний опубликованный снимок метрик
    std::atomic<bool> producer_consist{false}; ///< Флаг наличия продюсера у разделяемой памяти
    std::atomic<bool> consumer_consist{false};   ///< Флаг наличия потребителя (сервера) у разделяемой памяти
};
