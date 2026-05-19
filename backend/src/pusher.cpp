#include "pusher.h"
#include "utils.hpp"

#include <atomic>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <iomanip>
#include <iostream>
#include <pthread.h>
#include <stdexcept>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace
{
/// Возвращает строковое представление статуса процесса
const char *process_state_str(ProcessState s)
{
    switch (s)
    {
    case ProcessState::Running:
        return "R (Running)";
    case ProcessState::Sleeping:
        return "S (Sleeping)";
    case ProcessState::DiskSleep:
        return "D (Disk sleep)";
    case ProcessState::Zombie:
        return "Z (Zombie)";
    case ProcessState::Stopped:
        return "T (Stopped)";
    default:
        return "? (Unknown)";
    }
}

/// Форматирует разделитель секции
void print_section(std::ostream &out, const char *title)
{
    out << "\n\033[1;36m══════ " << title << " ══════\033[0m\n";
}

/// Форматирует поле «ключ: значение».
template <typename T> void print_field(std::ostream &out, const char *key, T value, const char *unit = "")
{
    out << "  \033[0;33m" << std::left << std::setw(24) << key << "\033[0m" << value << unit << '\n';
}

} // namespace

void LogPusher::push(const SystemSnapshot &snap) const
{
    std::ostringstream buf;

    buf << "\033[2J\033[H"; // очистить терминал, курсор в начало

    // ── Система ─────────────────────────────────────────────────────────────
    print_section(buf, "System");
    print_field(buf, "Hostname:", snap.static_info.system.hostname);
    print_field(buf, "OS:", snap.static_info.system.os_name);
    print_field(buf, "Kernel:", snap.static_info.system.kernel_version);
    print_field(buf, "Arch:", snap.static_info.system.architecture);

    // ── CPU ──────────────────────────────────────────────────────────────────
    print_section(buf, "CPU");
    print_field(buf, "Model:", snap.static_info.cpu.model_name);
    print_field(buf, "Cores:", snap.static_info.cpu.core_count);
    print_field(buf, "Logical:", snap.static_info.cpu.logical_count);
    print_field(buf, "Total usage:", snap.cpu.total_usage_percent, " %");
    print_field(buf, "Temperature:", snap.cpu.temperature_celsius, " °C");

    buf << "\n  Per-core:\n";
    for (uint32_t i = 0; i < snap.cpu.core_count; ++i)
    {
        const auto &c = snap.cpu.cores[i];
        buf << "    cpu" << std::setw(3) << std::left << i << "  " << std::fixed << std::setprecision(1) << std::setw(6)
            << c.usage_percent << " %"
            << "   " << std::setw(8) << c.frequency_mhz << " MHz\n";
    }

    // ── Память ───────────────────────────────────────────────────────────────
    print_section(buf, "Memory");
    print_field(buf, "RAM total:", snap.static_info.mem.ram_total_mb, " MB");
    print_field(buf, "RAM used:", snap.mem.ram_used_mb, " MB");
    print_field(buf, "RAM avail:", snap.mem.ram_available_mb, " MB");
    print_field(buf, "Swap total:", snap.static_info.mem.swap_total_mb, " MB");
    print_field(buf, "Swap used:", snap.mem.swap_used_mb, " MB");

    // ── Диски ────────────────────────────────────────────────────────────────
    print_section(buf, "Disk");
    for (uint32_t i = 0; i < snap.disk.device_count; ++i)
    {
        const auto &si = snap.static_info.disk.devices[i];
        const auto &di = snap.disk.devices[i];
        buf << "  [" << si.device_name << "] " << si.mount_point << '\n';
        buf << "    Total: " << std::fixed << std::setprecision(1) << si.total_gb << " GB"
            << "   Used: " << di.used_gb << " GB"
            << "   Free: " << di.free_gb << " GB"
            << "   Fill: " << di.usage_percent << " %\n";
        buf << "    Read: " << di.read_rate_kbps << " KB/s"
            << "   Write: " << di.write_rate_kbps << " KB/s\n";
    }

    // ── Сеть ─────────────────────────────────────────────────────────────────
    print_section(buf, "Network");
    for (uint32_t i = 0; i < snap.net.iface_count; ++i)
    {
        const auto &iface = snap.net.ifaces[i];
        buf << "  [" << iface.name << "]\n";
        buf << "    RX: " << std::fixed << std::setprecision(1) << iface.rx_rate_kbps
            << " KB/s  total: " << iface.rx_total_mb << " MB\n";
        buf << "    TX: " << iface.tx_rate_kbps << " KB/s  total: " << iface.tx_total_mb << " MB\n";
    }

    // ── Процессы ─────────────────────────────────────────────────────────────
    print_section(buf, "Processes");
    buf << "  Total: " << snap.processes.process_count << '\n';
    buf << "\n  " << std::left << std::setw(7) << "PID" << std::setw(18) << "Name" << std::setw(10) << "State"
        << std::setw(9) << "CPU%" << std::setw(10) << "RSS MB" << std::setw(8) << "MEM%" << std::setw(14) << "User"
        << "Cmdline\n";
    buf << "  " << std::string(100, '-') << '\n';

    for (uint32_t i = 0; i < snap.processes.process_count; ++i)
    {
        const auto &p = snap.processes.entries[i];
        buf << "  " << std::left << std::setw(7) << p.pid << std::setw(18) << p.name << std::setw(10)
            << process_state_str(p.state) << std::setw(9) << std::fixed << std::setprecision(1) << p.cpu_percent
            << std::setw(10) << p.ram_rss_mb << std::setw(8) << p.ram_percent << std::setw(14) << p.user << '\n';
    }

    buf << '\n';
    std::cout << buf.str() << std::flush;
}

ShmPusher::ShmPusher(std::string shm_name) : shm_name(std::move(shm_name))
{
    init_shm();
}

ShmPusher::~ShmPusher()
{
    cleanup();
}

void ShmPusher::push(const SystemSnapshot &snapshot) const
{
    Utils::MutexGuard m(shm->mutex);
    shm->data = snapshot;
}

void ShmPusher::init_shm()
{
    bool needs_init = false;

    // Пробуем создать SHM эксклюзивно — тогда мы owner
    shm_fd = ::shm_open(shm_name.c_str(), O_CREAT | O_EXCL | O_RDWR, S_IRUSR | S_IWUSR);

    if (shm_fd >= 0)
    {
        // Мы первые — задаём размер и инициализируем структуру
        needs_init = true;

        if (::ftruncate(shm_fd, sizeof(SharedMemoryLayout)) == -1)
        {
            ::close(shm_fd);
            ::shm_unlink(shm_name.c_str());
            throw std::system_error(errno, std::generic_category(), "ftruncate shm");
        }
    }
    else if (errno == EEXIST)
    {
        // SHM уже существует — подключаемся
        needs_init = false;
        shm_fd = ::shm_open(shm_name.c_str(), O_RDWR, S_IRUSR | S_IWUSR);

        if (shm_fd == -1)
            throw std::system_error(errno, std::generic_category(), "shmopen (attach)");
    }
    else
    {
        throw std::system_error(errno, std::generic_category(), "shmopen (create)");
    }

    void *ptr = ::mmap(nullptr, sizeof(SharedMemoryLayout), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);

    if (ptr == MAP_FAILED)
    {
        ::close(shm_fd);
        if (needs_init)
        {
            ::shm_unlink(shm_name.c_str());
        }
        throw std::system_error(errno, std::generic_category(), "mmap shm");
    }

    shm = static_cast<SharedMemoryLayout *>(ptr);

    if (needs_init)
    {
        // Placement-new обнуляет POD-поля и запускает конструкторы атомиков
        new (shm) SharedMemoryLayout{};

        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
        pthread_mutex_init(&shm->mutex, &attr);
        pthread_mutexattr_destroy(&attr);
    }

    // Регистрируем себя как продюсера
    shm->producer_consist.store(true);
}

void ShmPusher::cleanup()
{
    if (shm == nullptr)
    {
        return;
    }

    shm->producer_consist.store(false);

    // Если оба ушли — последний убирает за собой
    if (!shm->consumer_consist.load())
    {
        pthread_mutex_destroy(&shm->mutex);
        ::shm_unlink(shm_name.c_str());
    }
    // иначе — сервер ещё жив, он разберётся при своём cleanup()

    ::munmap(shm, sizeof(SharedMemoryLayout));
    shm = nullptr;
    ::close(shm_fd);
    shm_fd = -1;
}