#include "manager.h"
#include "metrics.hpp"

#include <csignal>

namespace
{
Manager *g_manager = nullptr;

void signal_handler(int)
{
    if (g_manager)
    {
        g_manager->stop();
    }
}
} // namespace

int main()
{
    Manager manager(SHM_NAME, 8080, "./static");
    g_manager = &manager;

    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    manager.run();

    return 0;
}