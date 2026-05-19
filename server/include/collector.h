#pragma once

#include "metrics.hpp"

#include <thread>
#include <atomic>

/// 
class Collector
{
public:
    /// 
    Collector(std::string shm_name);
    /// 
    ~Collector();

    ///  
    void run(std::atomic<bool>& running);

    /// 
    SystemSnapshot getData();

private:
    /// 
    void init_shm();
    /// 
    void cleanup();

    std::string shm_name;   ///<
    int shm_fd; ///<
    SharedMemoryLayout* shm_ptr;    ///<
    SyncMetrics<SystemSnapshot> snapshot;    ///<
    std::thread thread; ///< 
};