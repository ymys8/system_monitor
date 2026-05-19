#include "manager.h"

Manager::Manager(const std::string & shm_name, uint16_t port, const std::string & static_path)
    : collector(shm_name), server(port, static_path), running(false)
{
}

Manager::~Manager()
{
    stop();
}

void Manager::run()
{
    running.store(true);
    collector.run(running);
    server.run();

    while (running.load())
    {
        server.broadcast(collector.getData());
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void Manager::stop()
{
    running.store(false);
}