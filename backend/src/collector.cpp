#include "collector.h"
#include "utils.hpp"

#include <algorithm>
#include <pwd.h>
#include <sstream>
#include <sys/statvfs.h>
#include <sys/types.h>

using namespace std::chrono_literals;

IMetricsCollector::IMetricsCollector(std::chrono::milliseconds interval) : _interval(interval)
{
}

IMetricsCollector::~IMetricsCollector()
{
    stop();
}

void IMetricsCollector::start()
{
    running = true;
    thread = std::thread([this]() {
        while (running)
        {
            collect();
            std::this_thread::sleep_for(_interval);
        }
    });
}

void IMetricsCollector::stop()
{
    running = false;
    if (thread.joinable())
    {
        thread.join();
    }
}

CPUCollector::CPUCollector(SyncMetrics<CpuMetrics> &metrics) : IMetricsCollector(1s), _metrics(metrics)
{
}

void CPUCollector::collect()
{
    CpuMetrics raw_metrics = collect_cpu_metrics();
    lock_and_copy(_metrics, raw_metrics);
}

CpuMetrics CPUCollector::collect_cpu_metrics()
{
    CpuMetrics metrics{};

    std::ifstream file("/proc/stat");
    if (!file.is_open())
    {
        return metrics;
    }

    uint32_t core_index = 0;

    for (std::string line; std::getline(file, line);)
    {
        // Cуммарная загрузка
        if (line.rfind("cpu ", 0) == 0)
        {
            CpuJiffies curr{};
            std::istringstream ss(line);
            std::string label;
            ss >> label >> curr.user >> curr.nice >> curr.system >> curr.idle >> curr.iowait >> curr.irq >>
                curr.softirq;

            auto delta_total = curr.total() - prev_total.total();
            auto delta_busy = curr.busy() - prev_total.busy();

            metrics.total_usage_percent =
                (delta_total > 0) ? 100.0f * static_cast<float>(delta_busy) / static_cast<float>(delta_total) : 0.0f;

            prev_total = curr;
        }
        // Загрузка по ядрам
        else if (line.rfind("cpu", 0) == 0 && core_index < MAX_CPU_CORES)
        {
            CpuJiffies curr{};
            std::istringstream ss(line);
            std::string label;
            ss >> label >> curr.user >> curr.nice >> curr.system >> curr.idle >> curr.iowait >> curr.irq >>
                curr.softirq;

            const uint64_t delta_total = curr.total() - prev_cores[core_index].total();
            const uint64_t delta_busy = curr.busy() - prev_cores[core_index].busy();

            metrics.cores[core_index].usage_percent =
                (delta_total > 0) ? 100.0f * static_cast<float>(delta_busy) / static_cast<float>(delta_total) : 0.0f;

            prev_cores[core_index] = curr;
            ++core_index;
        }
        else if (line.rfind("intr", 0) == 0)
        {
            break;
        }
    }

    metrics.core_count = core_index;

    // Частота
    std::ifstream cpuinfo("/proc/cpuinfo");
    if (cpuinfo.is_open())
    {
        uint32_t freq_index = 0;
        for (std::string line; std::getline(cpuinfo, line) && freq_index < metrics.core_count;)
        {
            if (line.rfind("cpu MHz", 0) != 0)
            {
                continue;
            }

            const auto colon = line.find(':');
            if (colon == std::string::npos)
            {
                continue;
            }

            metrics.cores[freq_index].frequency_mhz = std::stof(line.substr(colon + 2));
            ++freq_index;
        }
    }

    // Температура
    std::ifstream temp_file("/sys/class/thermal/thermal_zone0/temp");
    if (temp_file.is_open())
    {
        uint32_t raw = 0;
        temp_file >> raw;
        metrics.temperature_celsius = static_cast<float>(raw) / 1000.0f;
    }
    else
    {
        metrics.temperature_celsius = std::numeric_limits<float>::quiet_NaN();
    }

    return metrics;
}

RAMCollector::RAMCollector(SyncMetrics<MemMetrics> &metrics) : IMetricsCollector(1s), _metrics(metrics)
{
}

void RAMCollector::collect()
{
    MemMetrics raw_metrics = collect_mem_metrics();
    lock_and_copy(_metrics, raw_metrics);
}

MemMetrics RAMCollector::collect_mem_metrics() const
{
    MemMetrics metrics{};

    std::ifstream file("/proc/meminfo");
    if (!file.is_open())
    {
        return metrics;
    }

    auto memory_info = get_memory_info(file);

    metrics.ram_used_mb = (memory_info.mem_total_kb - memory_info.mem_avail_kb) / 1024;
    metrics.ram_available_mb = memory_info.mem_avail_kb / 1024;
    metrics.swap_used_mb = (memory_info.swap_total_kb - memory_info.swap_free_kb) / 1024;

    return metrics;
}

RAMCollector::MemoryInfo RAMCollector::get_memory_info(std::ifstream &file) const
{
    MemoryInfo res;

    for (std::string line; std::getline(file, line);)
    {
        std::istringstream ss(line);
        std::string key;
        uint64_t value_kb = 0;

        ss >> key >> value_kb;

        if (key == "MemTotal:")
        {
            res.mem_total_kb = value_kb;
        }
        else if (key == "MemAvailable:")
        {
            res.mem_avail_kb = value_kb;
        }
        else if (key == "SwapTotal:")
        {
            res.swap_total_kb = value_kb;
        }
        else if (key == "SwapFree:")
        {
            res.swap_free_kb = value_kb;
        }

        if (res.mem_total_kb && res.mem_avail_kb && res.swap_total_kb && res.swap_free_kb)
        {
            break;
        }
    }

    return res;
}

ProcessesCollector::ProcessesCollector(SyncMetrics<ProcessMetrics> &metrics) : IMetricsCollector(1s), _metrics(metrics)
{
}

void ProcessesCollector::collect()
{
    auto raw_metrics = collect_process_metrics();
    lock_and_copy(_metrics, raw_metrics);
}

ProcessesCollector::SupportingData ProcessesCollector::get_supporting_data()
{
    uint64_t cpu_total = 0;
    uint32_t num_cpus = 1;
    {
        std::ifstream stat("/proc/stat");
        if (stat.is_open())
        {
            std::string line;
            std::getline(stat, line);

            while (std::getline(stat, line))
            {
                if (line.rfind("cpu", 0) == 0 && line.size() > 3 && std::isdigit(line[3]))
                    ++num_cpus;
                else
                    break;
            }

            stat.clear();
            stat.seekg(0);
            std::string label;
            uint64_t user, nice, system, idle, iowait, irq, softirq;
            stat >> label >> user >> nice >> system >> idle >> iowait >> irq >> softirq;
            cpu_total = user + nice + system + idle + iowait + irq + softirq;
        }
    }
    uint64_t delta_cpu_total = cpu_total - prev_cpu_total;
    prev_cpu_total = cpu_total;

    uint64_t mem_total_kb = 0;
    {
        std::ifstream meminfo("/proc/meminfo");
        if (meminfo.is_open())
        {
            std::string key;
            meminfo >> key >> mem_total_kb;
        }
    }

    return SupportingData{delta_cpu_total, mem_total_kb, num_cpus};
}

bool ProcessesCollector::set_proc_stat_info(const fs::directory_entry &entry, const SupportingData &support_data,
                                            const ProcessMetrics &metrics, ProcessEntry &proc)
{
    std::ifstream stat(entry.path() / "stat");
    if (!stat.is_open())
    {
        return false;
    }

    std::string line;
    std::getline(stat, line);

    auto name_start = line.find('(');
    auto name_end = line.rfind(')');
    if (name_start == std::string::npos || name_end == std::string::npos)
    {
        return false;
    }
    std::string name = line.substr(name_start + 1, name_end - name_start - 1);
    Utils::safeCopy(proc.name, sizeof(proc.name), name.c_str());

    std::istringstream ss(line.substr(name_end + 2));

    char state_char;
    int32_t ppid;
    uint64_t utime, stime;

    // Поля: state ppid pgrp session tty_nr tpgid flags
    //       minflt cminflt majflt cmajflt utime stime
    // последние 9 игнорируются
    ss >> state_char >> ppid;
    for (int i = 0; i < 9; ++i)
    {
        uint64_t skip;
        ss >> skip;
    }
    ss >> utime >> stime;

    proc.state = static_cast<ProcessState>(state_char);

    uint64_t curr_jiffies = utime + stime;
    uint64_t prev_jiffies = 0;
    for (uint32_t i = 0; i < prev_process_count; ++i)
    {
        if (prev_processes[i].pid == proc.pid)
        {
            prev_jiffies = prev_processes[i].utime + prev_processes[i].stime;
            break;
        }
    }

    uint64_t delta_proc = curr_jiffies - prev_jiffies;
    uint64_t normalized_total = (support_data.num_cpus > 0) ? support_data.delta_cpu_total / support_data.num_cpus
                                                            : support_data.delta_cpu_total;
    proc.cpu_percent = (normalized_total > 0)
                           ? 100.0f * static_cast<float>(delta_proc) / static_cast<float>(normalized_total)
                           : 0.0f;

    if (metrics.process_count < MAX_PROCESSES)
    {
        prev_processes[metrics.process_count] = {proc.pid, utime, stime};
    }

    return true;
}

bool ProcessesCollector::set_proc_status_info(const fs::directory_entry &entry, uint64_t mem_total_kb,
                                              ProcessEntry &proc)
{
    std::ifstream status(entry.path() / "status");
    if (!status.is_open())
    {
        return false;
    }

    for (std::string line; std::getline(status, line);)
    {
        std::istringstream ss(line);
        std::string key;
        ss >> key;

        if (key == "VmRSS:")
        {
            uint64_t rss_kb = 0;
            ss >> rss_kb;
            proc.ram_rss_mb = rss_kb / 1024;
            proc.ram_percent =
                (mem_total_kb > 0) ? 100.0f * static_cast<float>(rss_kb) / static_cast<float>(mem_total_kb) : 0.0f;
        }
        else if (key == "Uid:")
        {
            uint32_t uid = 0;
            ss >> uid;
            passwd *pw = getpwuid(uid);
            if (pw)
            {
                Utils::safeCopy(proc.user, sizeof(proc.user), pw->pw_name);
            }
        }

        if (proc.ram_rss_mb && proc.user[0] != '\0')
        {
            break;
        }
    }

    return true;
}

ProcessMetrics ProcessesCollector::collect_process_metrics()
{
    ProcessMetrics metrics{};

    SupportingData supporting_data = get_supporting_data();

    for (const auto &entry : fs::directory_iterator("/proc"))
    {
        if (metrics.process_count >= MAX_PROCESSES)
        {
            break;
        }

        std::string filename = entry.path().filename().string();
        if (!std::all_of(filename.begin(), filename.end(), isdigit))
        {
            continue;
        }

        int32_t pid = std::stoi(filename);
        ProcessEntry proc{};
        proc.pid = pid;

        // Если не получилось считать информацию из stat, то игнорируем процесс
        if (!set_proc_stat_info(entry, supporting_data, metrics, proc))
        {
            continue;
        }

        // Если не получилось считать информацию из status, то игнорируем процесс
        if (!set_proc_status_info(entry, supporting_data.mem_total_kb, proc))
        {
            continue;
        }

        metrics.entries[metrics.process_count] = proc;
        ++metrics.process_count;
    }

    prev_process_count = metrics.process_count;

    return metrics;
}

NetCollector::NetCollector(SyncMetrics<NetMetrics> &metrics) : IMetricsCollector(1s), _metrics(metrics)
{
}

void NetCollector::collect()
{
    auto raw_metrics = collect_net_metrics();
    lock_and_copy(_metrics, raw_metrics);
}

NetMetrics NetCollector::collect_net_metrics()
{
    NetMetrics metrics{};

    // Время текущего снимка для вычисления дельты
    std::timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);

    double elapsed = static_cast<double>(now.tv_sec - prev_net_time.tv_sec) +
                     static_cast<double>(now.tv_nsec - prev_net_time.tv_nsec) / 1e9;

    prev_net_time = now;

    std::ifstream file("/proc/net/dev");
    if (!file.is_open())
    {
        return metrics;
    }

    std::string header;
    std::getline(file, header);
    std::getline(file, header);

    for (std::string line; std::getline(file, line);)
    {
        if (metrics.iface_count >= MAX_NET_IFACES)
        {
            break;
        }

        std::istringstream ss(line);
        std::string name_with_colon;
        ss >> name_with_colon;

        // Убираем двоеточие в конце имени интерфейса ("eth0:")
        if (name_with_colon.empty() || name_with_colon.back() != ':')
        {
            continue;
        }
        const std::string name = name_with_colon.substr(0, name_with_colon.size() - 1);

        // Поля /proc/net/dev после имени
        uint64_t rx_bytes, rx_packets, rx_errs, rx_drop, rx_fifo, rx_frame, rx_comp, rx_mcast;
        uint64_t tx_bytes, tx_packets, tx_errs, tx_drop, tx_fifo, tx_colls, tx_carr, tx_comp;

        ss >> rx_bytes >> rx_packets >> rx_errs >> rx_drop >> rx_fifo >> rx_frame >> rx_comp >> rx_mcast >> tx_bytes >>
            tx_packets >> tx_errs >> tx_drop >> tx_fifo >> tx_colls >> tx_carr >> tx_comp;

        NetIfaceSnapshot &iface = metrics.ifaces[metrics.iface_count];
        Utils::safeCopy(iface.name, sizeof(iface.name), name.c_str());
        iface.rx_total_mb = rx_bytes / (1024 * 1024);
        iface.tx_total_mb = tx_bytes / (1024 * 1024);

        uint64_t prev_rx = 0;
        uint64_t prev_tx = 0;
        for (uint32_t i = 0; i < prev_iface_count; ++i)
        {
            if (std::strncmp(prev_ifaces[i].name, name.c_str(), IFACE_NAME_LEN) == 0)
            {
                prev_rx = prev_ifaces[i].rx_bytes;
                prev_tx = prev_ifaces[i].tx_bytes;
                break;
            }
        }

        if (elapsed > 0.0)
        {
            iface.rx_rate_kbps = static_cast<float>(static_cast<double>(rx_bytes - prev_rx) / elapsed / 1024.0);
            iface.tx_rate_kbps = static_cast<float>(static_cast<double>(tx_bytes - prev_tx) / elapsed / 1024.0);
        }

        // Сохраняем текущий снимок для следующего вызова
        Utils::safeCopy(prev_ifaces[metrics.iface_count].name, sizeof(prev_ifaces[0].name), name.c_str());
        prev_ifaces[metrics.iface_count].rx_bytes = rx_bytes;
        prev_ifaces[metrics.iface_count].tx_bytes = tx_bytes;

        ++metrics.iface_count;
    }

    prev_iface_count = metrics.iface_count;

    return metrics;
}

DiskCollector::DiskCollector(SyncMetrics<DiskMetrics> &metrics, const DiskStaticInfo &static_info)
    : IMetricsCollector(1s), _metrics(metrics), disk_static_info(static_info)
{
}

void DiskCollector::collect()
{
    auto raw_metrics = collect_disk_metrics();
    lock_and_copy(_metrics, raw_metrics);
}

bool DiskCollector::set_info_from_diskstats(double elapsed, DiskMetrics &metrics)
{
    std::ifstream file("/proc/diskstats");
    if (!file.is_open())
    {
        return false;
    }

    for (std::string line; std::getline(file, line);)
    {
        if (metrics.device_count >= MAX_DISK_DEVS)
        {
            break;
        }

        std::istringstream ss(line);

        // Поля /proc/diskstats:
        // major minor name rd_ios rd_merges sectors_read  rd_ticks
        //                    wr_ios wr_merges sectors_written wr_ticks
        //                    in_flight io_ticks time_in_queue
        uint32_t major, minor;
        std::string name;
        uint64_t rd_ios, rd_merges, sectors_read, rd_ticks;
        uint64_t wr_ios, wr_merges, sectors_written, wr_ticks;

        ss >> major >> minor >> name >> rd_ios >> rd_merges >> sectors_read >> rd_ticks >> wr_ios >> wr_merges >>
            sectors_written >> wr_ticks;

        bool found_in_static = false;
        for (uint32_t j = 0; j < disk_static_info.device_count; ++j)
        {
            if (std::strncmp(disk_static_info.devices[j].device_name, name.c_str(), DISK_NAME_LEN) == 0)
            {
                found_in_static = true;
                break;
            }
        }
        if (!found_in_static)
        {
            continue;
        }

        // Ищем предыдущий снимок для этого устройства
        uint64_t prev_sectors_read = 0;
        uint64_t prev_sectors_written = 0;
        for (uint32_t i = 0; i < prev_disk_count; ++i)
        {
            if (std::strncmp(prev_disks[i].name, name.c_str(), DISK_NAME_LEN) == 0)
            {
                prev_sectors_read = prev_disks[i].sectors_read;
                prev_sectors_written = prev_disks[i].sectors_written;
                break;
            }
        }

        DiskDevSnapshot &dev = metrics.devices[metrics.device_count];

        if (elapsed > 0.0)
        {
            // Сектор = 512 байт; делим на 1024 чтобы получить КБ/с
            double bytes_per_sector = 512.0;
            double read_bytes =
                static_cast<double>(sectors_read - prev_sectors_read) * static_cast<double>(bytes_per_sector);
            double write_bytes =
                static_cast<double>(sectors_written - prev_sectors_written) * static_cast<double>(bytes_per_sector);

            dev.read_rate_kbps = static_cast<float>(read_bytes / elapsed / 1024.0);
            dev.write_rate_kbps = static_cast<float>(write_bytes / elapsed / 1024.0);
        }

        // Сохраняем текущий снимок для следующего вызова
        Utils::safeCopy(prev_disks[metrics.device_count].name, sizeof(prev_disks[0].name), name.c_str());
        prev_disks[metrics.device_count].sectors_read = sectors_read;
        prev_disks[metrics.device_count].sectors_written = sectors_written;

        ++metrics.device_count;
    }

    return true;
}

void DiskCollector::set_info_from_statvfs(DiskMetrics &metrics)
{
    for (uint32_t i = 0; i < disk_static_info.device_count; ++i)
    {
        struct statvfs vfs{};
        if (statvfs(disk_static_info.devices[i].mount_point, &vfs) != 0)
        {
            continue;
        }
        double total = static_cast<double>(vfs.f_blocks) * static_cast<double>(vfs.f_frsize);
        double free = static_cast<double>(vfs.f_bavail) * static_cast<double>(vfs.f_frsize);
        double used = total - static_cast<double>(vfs.f_bfree) * static_cast<double>(vfs.f_frsize);

        double gb = 1024.0 * 1024.0 * 1024.0;
        metrics.devices[i].used_gb = used / gb;
        metrics.devices[i].free_gb = free / gb;
        metrics.devices[i].usage_percent = (total > 0.0) ? static_cast<float>(used / total * 100.0) : 0.0f;
    }
}

DiskMetrics DiskCollector::collect_disk_metrics()
{
    DiskMetrics metrics{};

    // Время текущего снимка для вычисления дельты
    std::timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);

    double elapsed = static_cast<double>(now.tv_sec - prev_disk_time.tv_sec) +
                     static_cast<double>(now.tv_nsec - prev_disk_time.tv_nsec) / 1e9;

    prev_disk_time = now;

    // Чтение данных из diskstats
    if (!set_info_from_diskstats(elapsed, metrics))
    {
        return metrics;
    }

    // Сопоставляем устройства из diskstats со статической информацией о точках монтирования
    set_info_from_statvfs(metrics);

    return metrics;
}