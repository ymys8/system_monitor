#pragma once

#include "collector.h"
#include "pusher.h"

#include <vector>

///
class CollectManager
{
  public:
    /// Конструктор
    CollectManager();
    /// Деструктор
    ~CollectManager() = default;

    /// Запустить сбор метрик
    void run(const std::atomic<bool> &shutdown);

  private:
    ///
    void initCollectors();

    ///
    StaticInfo collect_static_info() const;
    ///
    SystemStaticInfo collect_system_static() const;
    ///
    CpuStaticInfo collect_cpu_static() const;
    ///
    MemStaticInfo collect_mem_static() const;
    ///
    DiskStaticInfo collect_disk_static() const;

    /// 
    template <typename SyncMetrics, typename RawMetrics> RawMetrics lock_and_get(SyncMetrics &sync_metrics)
    {
        RawMetrics copy;
        {
            std::scoped_lock lock(sync_metrics.mutex);
            copy = sync_metrics.data;
        }
        return copy;
    }

    std::unique_ptr<IPusher> pusher; ///<
    StaticInfo static_info;          ///<

    std::vector<std::unique_ptr<IMetricsCollector>> collectors; ///<
    SyncMetrics<CpuMetrics> cpu_metrics;                        ///<
    SyncMetrics<MemMetrics> ram_metrics;                        ///<
    SyncMetrics<ProcessMetrics> proc_metrics;                   ///<
    SyncMetrics<NetMetrics> net_metrics;                        ///<
    SyncMetrics<DiskMetrics> disk_metrics;                      ///<
};