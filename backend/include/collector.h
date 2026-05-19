#pragma once

#include "metrics.hpp"
#include <atomic>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <sys/mman.h>
#include <thread>

namespace fs = std::filesystem;

///
class IMetricsCollector
{
  public:
    /// Конструктор
    IMetricsCollector(std::chrono::milliseconds interval);
    /// Деструктор
    virtual ~IMetricsCollector();

    ///
    void start();
    ///
    void stop();

  protected:
    ///
    virtual void collect() = 0;
    ///
    template <typename SyncData, typename Rawdata> void lock_and_copy(SyncData &sync_data, const Rawdata &copy)
    {
        {
            std::scoped_lock lock(sync_data.mutex);
            sync_data.data = copy;
        }
    }

    std::atomic<bool> running{false};    ///<
    std::thread thread;                  ///<
    std::chrono::milliseconds _interval; ///<
};

///
class CPUCollector : public IMetricsCollector
{
  public:
    /// Конструктор
    explicit CPUCollector(SyncMetrics<CpuMetrics> &metrics);
    /// Деструктор
    ~CPUCollector() override = default;

  protected:
    ///
    void collect() override;

  private:
    ///
    struct CpuJiffies
    {
        uint64_t user = 0;    ///<
        uint64_t nice = 0;    ///<
        uint64_t system = 0;  ///<
        uint64_t idle = 0;    ///<
        uint64_t iowait = 0;  ///<
        uint64_t irq = 0;     ///<
        uint64_t softirq = 0; ///<

        ///
        uint64_t total() const
        {
            return user + nice + system + idle + iowait + irq + softirq;
        }
        ///
        uint64_t busy() const
        {
            return total() - idle - iowait;
        }
    };

    ///
    CpuMetrics collect_cpu_metrics();

    SyncMetrics<CpuMetrics> &_metrics;    ///<
    CpuJiffies prev_total;                // предыдущий снимок агрегированной строки "cpu"
    CpuJiffies prev_cores[MAX_CPU_CORES]; // предыдущие снимки по каждому ядру
};

///
class RAMCollector : public IMetricsCollector
{
  public:
    /// Конструктор
    explicit RAMCollector(SyncMetrics<MemMetrics> &metrics);
    /// Деструктор
    ~RAMCollector() override = default;

  protected:
    ///
    void collect() override;

  private:
    ///
    MemMetrics collect_mem_metrics() const;

    ///
    struct MemoryInfo
    {
        uint64_t mem_total_kb = 0;  ///<
        uint64_t mem_avail_kb = 0;  ///<
        uint64_t swap_total_kb = 0; ///<
        uint64_t swap_free_kb = 0;  ///<
    };
    ///
    MemoryInfo get_memory_info(std::ifstream &file) const;

    SyncMetrics<MemMetrics> &_metrics; ///<
};

///
class ProcessesCollector : public IMetricsCollector
{
  public:
    /// Конструктор
    explicit ProcessesCollector(SyncMetrics<ProcessMetrics> &metrics);
    /// Деструктор
    ~ProcessesCollector() override = default;

  protected:
    ///
    void collect() override;

  private:
    ///
    struct SupportingData
    {
        uint64_t delta_cpu_total = 0; ///<
        uint64_t mem_total_kb = 0;    ///<
        uint32_t num_cpus = 1;        ///< 
    };
    ///
    SupportingData get_supporting_data();
    ///
    bool set_proc_stat_info(const fs::directory_entry &entry, const SupportingData &support_data, const ProcessMetrics &metrics,
                            ProcessEntry &proc);
    ///
    bool set_proc_status_info(const fs::directory_entry &entry, uint64_t mem_total_kb, ProcessEntry &proc);

    ///
    struct ProcessJiffies
    {
        int32_t pid = 0;    ///<
        uint64_t utime = 0; ///< пользовательское время
        uint64_t stime = 0; ///< системное время
    };

    ///
    ProcessMetrics collect_process_metrics();

    SyncMetrics<ProcessMetrics> &_metrics;        ///<
    ProcessJiffies prev_processes[MAX_PROCESSES]; ///<
    uint32_t prev_process_count = 0;              ///<
    uint64_t prev_cpu_total = 0;                  ///<
};

///
class NetCollector : public IMetricsCollector
{
  public:
    /// Конструктор
    explicit NetCollector(SyncMetrics<NetMetrics> &metrics);
    /// Деструктор
    ~NetCollector() override = default;

  protected:
    ///
    void collect() override;

  private:
    ///
    struct NetIfaceJiffies
    {
        char name[IFACE_NAME_LEN] = {}; ///<
        uint64_t rx_bytes = 0;          ///<
        uint64_t tx_bytes = 0;          ///<
    };

    ///
    NetMetrics collect_net_metrics();

    SyncMetrics<NetMetrics> &_metrics;           ///<
    NetIfaceJiffies prev_ifaces[MAX_NET_IFACES]; ///<
    uint32_t prev_iface_count = 0;               ///<
    std::timespec prev_net_time = {};            ///<
};

///
class DiskCollector : public IMetricsCollector
{
  public:
    /// Конструктор
    explicit DiskCollector(SyncMetrics<DiskMetrics> &metrics, const DiskStaticInfo &static_info);
    /// Деструктор
    ~DiskCollector() override = default;

  protected:
    ///
    void collect() override;

  private:
    ///
    struct DiskDevJiffies
    {
        char name[DISK_NAME_LEN] = {}; ///<
        uint64_t sectors_read = 0;     ///<
        uint64_t sectors_written = 0;  ///<
    };

    ///
    bool set_info_from_diskstats(double elapsed, DiskMetrics &metrics);
    ///
    void set_info_from_statvfs(DiskMetrics &metrics);

    ///
    DiskMetrics collect_disk_metrics();

    SyncMetrics<DiskMetrics> &_metrics;       ///<
    const DiskStaticInfo disk_static_info;    ///<
    DiskDevJiffies prev_disks[MAX_DISK_DEVS]; ///<
    uint32_t prev_disk_count = 0;             ///<
    std::timespec prev_disk_time = {};        ///<
};