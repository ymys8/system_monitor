#include "collectmanager.h"
#include "metrics.hpp"
#include "utils.hpp"

#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <filesystem>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

CollectManager::CollectManager()
{
    static_info = collect_static_info();
    initCollectors();
    pusher = std::make_unique<ShmPusher>(SHM_NAME);
}

void CollectManager::initCollectors()
{
    collectors.push_back(std::make_unique<CPUCollector>(cpu_metrics));
    collectors.push_back(std::make_unique<RAMCollector>(ram_metrics));
    collectors.push_back(std::make_unique<ProcessesCollector>(proc_metrics));
    collectors.push_back(std::make_unique<NetCollector>(net_metrics));
    collectors.push_back(std::make_unique<DiskCollector>(disk_metrics, static_info.disk));
}

void CollectManager::run(const std::atomic<bool> &shutdown)
{
    SystemSnapshot snapshot{};
    snapshot.static_info = static_info;

    for (const auto& collector : collectors)
    {
        collector->start();
    }

    // Чтобы получить данные с непустой дельтой
    std::this_thread::sleep_for(1s);

    while (!shutdown.load())
    {
        snapshot.cpu = lock_and_get<SyncMetrics<CpuMetrics>, CpuMetrics>(cpu_metrics);
        snapshot.mem = lock_and_get<SyncMetrics<MemMetrics>, MemMetrics>(ram_metrics);
        snapshot.processes = lock_and_get<SyncMetrics<ProcessMetrics>, ProcessMetrics>(proc_metrics);
        snapshot.net = lock_and_get<SyncMetrics<NetMetrics>, NetMetrics>(net_metrics);
        snapshot.disk = lock_and_get<SyncMetrics<DiskMetrics>, DiskMetrics>(disk_metrics);
        pusher->push(snapshot);
        std::this_thread::sleep_for(1s);
    }

    // Чтобы не словить гонку данных при вызова деструктора менеджера
    for (const auto &collector : collectors)
    {
        collector->stop();
    }
}

StaticInfo CollectManager::collect_static_info() const
{
    StaticInfo result{};
    result.system = collect_system_static();
    result.cpu = collect_cpu_static();
    result.mem = collect_mem_static();
    result.disk = collect_disk_static();
    return result;
}

SystemStaticInfo CollectManager::collect_system_static() const
{
    SystemStaticInfo info{};

    char hostname_buf[HOSTNAME_LEN]{};
    if (gethostname(hostname_buf, sizeof(hostname_buf)) == 0)
    {
        Utils::safeCopy(info.hostname, sizeof(info.hostname), hostname_buf);
    }

    utsname uts{};
    if (uname(&uts) == 0)
    {
        Utils::safeCopy(info.os_name, sizeof(info.os_name), uts.sysname);
        Utils::safeCopy(info.kernel_version, sizeof(info.kernel_version), uts.release);
        Utils::safeCopy(info.architecture, sizeof(info.architecture), uts.machine);
    }

    return info;
}

CpuStaticInfo CollectManager::collect_cpu_static() const
{
    CpuStaticInfo info{};

    std::ifstream file("/proc/cpuinfo");
    if (!file.is_open())
    {
        return info;
    }

    bool model_found = false;
    uint32_t logical_count = 0;
    uint32_t cores_per_socket = 0;
    uint64_t physical_id_mask = 0;

    for (std::string line; std::getline(file, line);)
    {
        const auto colon = line.find(':');
        if (colon == std::string::npos)
        {
            continue;
        }

        std::string_view key(line.data(), colon);
        std::string_view val(line.data() + colon + 2);

        while (!key.empty() && key.back() == '\t')
        {
            key.remove_suffix(1);
        }

        if (!model_found && key == "model name")
        {
            Utils::safeCopy(info.model_name, sizeof(info.model_name), val.data());
            model_found = true;
        }
        else if (key == "processor")
        {
            ++logical_count;
        }
        else if (key == "cpu cores")
        {
            cores_per_socket = static_cast<uint32_t>(std::stoul(std::string(val)));
        }
        else if (key == "physical id")
        {
            const uint32_t id = static_cast<uint32_t>(std::stoul(std::string(val)));
            if (id < 64)
            {
                physical_id_mask |= (uint64_t{1} << id);
            }
        }
    }

    uint8_t physical_ids = Utils::countNonZeroBits(physical_id_mask);
    info.logical_count = logical_count;
    info.core_count = (physical_ids > 0 && cores_per_socket > 0) ? physical_ids * cores_per_socket : logical_count;

    return info;
}

MemStaticInfo CollectManager::collect_mem_static() const
{
    MemStaticInfo info{};

    std::ifstream file("/proc/meminfo");
    if (!file.is_open())
    {
        return info;
    }

    for (std::string line; std::getline(file, line);)
    {
        std::istringstream ss(line);
        std::string key;
        uint64_t value_kb = 0;

        ss >> key >> value_kb;

        if (key == "MemTotal:")
        {
            info.ram_total_mb = value_kb / 1024;
        }
        else if (key == "SwapTotal:")
        {
            info.swap_total_mb = value_kb / 1024;
        }

        if (info.ram_total_mb && info.swap_total_mb)
        {
            break;
        }
    }

    return info;
}

DiskStaticInfo CollectManager::collect_disk_static() const
{
    DiskStaticInfo info{};

    std::ifstream mounts("/proc/mounts");
    if (!mounts.is_open())
    {
        return info;
    }

    for (std::string line; std::getline(mounts, line);)
    {
        if (info.device_count >= MAX_DISK_DEVS)
        {
            break;
        }

        std::istringstream ss(line);
        std::string device, mount_point, fstype;
        ss >> device >> mount_point >> fstype;

        if (fstype == "tmpfs" || fstype == "devtmpfs" || fstype == "sysfs" || fstype == "proc" || fstype == "cgroup" ||
            fstype == "cgroup2" || fstype == "devpts" || fstype == "hugetlbfs" || fstype == "mqueue" ||
            fstype == "pstore" || fstype == "securityfs" || fstype == "squashfs")
        {
            continue;
        }

        if (device.empty() || device.front() != '/')
        {
            continue;
        }

        struct statvfs vfs{};
        if (statvfs(mount_point.c_str(), &vfs) != 0)
        {
            continue;
        }

        DiskDevStaticInfo &dev = info.devices[info.device_count];
        Utils::safeCopy(dev.device_name, sizeof(dev.device_name), fs::path(device).filename().string().c_str());
        Utils::safeCopy(dev.mount_point, sizeof(dev.mount_point), mount_point.c_str());
        dev.total_gb =
            static_cast<double>(vfs.f_blocks) * static_cast<double>(vfs.f_frsize) / (1024.0 * 1024.0 * 1024.0);

        ++info.device_count;
    }

    return info;
}