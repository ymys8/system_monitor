#include "collectmanager.h"

#include <atomic>
#include <csignal>

namespace
{
std::atomic<bool> g_shutdown{false};

void signal_handler(int /*signum*/)
{
    g_shutdown.store(true);
}
} // namespace


int main()
{
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    CollectManager manager;
    manager.run(g_shutdown);
    return 0;
}