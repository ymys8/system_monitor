#include "collector.h"
#include "utils.hpp"

#include <fcntl.h>
#include <stdexcept>
#include <sys/mman.h>
#include <system_error>
#include <unistd.h>

Collector::Collector(std::string shm_name) : shm_name(std::move(shm_name)), shm_fd(-1), shm_ptr(nullptr)
{
    init_shm();
}

Collector::~Collector()
{
    cleanup();
}

void Collector::init_shm()
{
    bool needs_init = false;

    shm_fd = ::shm_open(shm_name.c_str(), O_CREAT | O_EXCL | O_RDWR, S_IRUSR | S_IWUSR);
    if (shm_fd >= 0)
    {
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
        shm_fd = ::shm_open(shm_name.c_str(), O_RDWR, S_IRUSR | S_IWUSR);
        if (shm_fd == -1)
        {
            throw std::system_error(errno, std::generic_category(), "shm_open (attach)");
        }
    }
    else
    {
        throw std::system_error(errno, std::generic_category(), "shm_open (create)");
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

    shm_ptr = static_cast<SharedMemoryLayout *>(ptr);

    if (needs_init)
    {
        new (shm_ptr) SharedMemoryLayout{};
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
        pthread_mutex_init(&shm_ptr->mutex, &attr);
        pthread_mutexattr_destroy(&attr);
    }

    shm_ptr->consumer_consist.store(true);
}

void Collector::cleanup()
{
    if (shm_ptr == nullptr)
    {
        return;
    }

    shm_ptr->consumer_consist.store(false);

    if (!shm_ptr->producer_consist.load())
    {
        pthread_mutex_destroy(&shm_ptr->mutex);
        ::shm_unlink(shm_name.c_str());
    }

    ::munmap(shm_ptr, sizeof(SharedMemoryLayout));
    shm_ptr = nullptr;
    ::close(shm_fd);
    shm_fd = -1;
}

void Collector::run(std::atomic<bool>& running)
{
    thread = std::thread([this, &running]()
    {
        while (running.load())
        {
            {
                Utils::PThreadMutex shm_mutex(shm_ptr->mutex);
                std::scoped_lock lock(snapshot.mutex, shm_mutex);
                snapshot.data = shm_ptr->data;
            }
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    });
}

SystemSnapshot Collector::getData()
{
    SystemSnapshot res;
    {
        std::scoped_lock<std::mutex> lock(snapshot.mutex);
        res = snapshot.data;
    }
    return res;
}