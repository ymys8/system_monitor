#include "crowserver.h"

#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <unordered_map>

/**
 * Определяет MIME-тип файла по его расширению.
 *
 * Браузер использует Content-Type чтобы понять как обрабатывать файл.
 * Без правильного типа JS-файл не выполнится, CSS не применится.
 *
 * Vite кладёт файлы в assets/ с расширениями .js и .css —
 * именно для них это критично.
 */
static std::string mimeType(const std::string &path)
{
    static const std::unordered_map<std::string, std::string> types = {
        {".html", "text/html; charset=utf-8"},
        {".css",  "text/css; charset=utf-8"},
        {".js",   "application/javascript; charset=utf-8"},
        {".ico",  "image/x-icon"},
        {".png",  "image/png"},
        {".svg",  "image/svg+xml"},
        {".json", "application/json"},
        {".woff2","font/woff2"},
        {".woff", "font/woff"},
    };

    // Находим расширение файла
    auto dot = path.rfind('.');
    if (dot == std::string::npos) return "application/octet-stream";

    auto ext = path.substr(dot);
    auto it  = types.find(ext);
    return it != types.end() ? it->second : "application/octet-stream";
}

/**
 * Читает файл с диска в строку.
 * Возвращает пустую строку если файл не найден.
 */
static std::string readFile(const std::string &filepath)
{
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) return {};
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

CrowServer::CrowServer(uint16_t port, const std::string &static_path) : port(port), static_path(static_path)
{
}

CrowServer::~CrowServer()
{
    app.stop();
    if (thread.joinable())
    {
        thread.join();
    }
}

void CrowServer::run()
{
    setup_routes();
    thread = std::thread([this]() { app.port(port).multithreaded().run(); });
}

void CrowServer::broadcast(const SystemSnapshot& snapshot)
{
    std::string json = serialize(snapshot);

    {
        std::scoped_lock lock(client.mutex);
        if (client.data != nullptr)
        {
            client.data->send_text(json);
        }
    }
}

void CrowServer::setup_routes()
{
    // Корневой маршрут — отдаём index.html
    CROW_ROUTE(app, "/")([this]() {
        auto content = readFile(static_path + "/index.html");
        if (content.empty())
        {
            return crow::response(404, "index.html not found");
        }
        crow::response res(content);
        res.set_header("Content-Type", "text/html; charset=utf-8");
        return res;
    });

    // Маршрут для всех остальных файлов — JS, CSS, assets/
    // <path> захватывает всё после первого слеша, включая подпапки.
    // Запрос /assets/index-BJ9kLW65.js → path = "assets/index-BJ9kLW65.js"
    CROW_ROUTE(app, "/<path>")([this](const std::string &path) {
        auto filepath = static_path + "/" + path;
        auto content  = readFile(filepath);

        if (content.empty())
        {
            return crow::response(404, "Not found: " + path);
        }

        crow::response res(content);
        res.set_header("Content-Type", mimeType(path));
        return res;
    });

    CROW_WEBSOCKET_ROUTE(app, "/ws")
        .onopen([this](crow::websocket::connection &conn) {
            {
                std::scoped_lock lock(client.mutex);
                client.data = &conn;
            }
        })
        .onclose([this](crow::websocket::connection &, const std::string &) {
            {
                std::scoped_lock lock(client.mutex);
                client.data = nullptr;
            }
        })
        .onmessage([](crow::websocket::connection &, const std::string &, bool) {});
}

std::string CrowServer::serialize(const SystemSnapshot &snapshot)
{
    nlohmann::json j;

    // Статическая информация
    j["static"]["system"]["hostname"]       = snapshot.static_info.system.hostname;
    j["static"]["system"]["os_name"]        = snapshot.static_info.system.os_name;
    j["static"]["system"]["kernel_version"] = snapshot.static_info.system.kernel_version;
    j["static"]["system"]["architecture"]   = snapshot.static_info.system.architecture;

    j["static"]["cpu"]["model_name"]    = snapshot.static_info.cpu.model_name;
    j["static"]["cpu"]["core_count"]    = snapshot.static_info.cpu.core_count;
    j["static"]["cpu"]["logical_count"] = snapshot.static_info.cpu.logical_count;

    j["static"]["mem"]["ram_total_mb"]  = snapshot.static_info.mem.ram_total_mb;
    j["static"]["mem"]["swap_total_mb"] = snapshot.static_info.mem.swap_total_mb;

    nlohmann::json disk_static = nlohmann::json::array();
    for (uint32_t i = 0; i < snapshot.static_info.disk.device_count; ++i)
    {
        const auto &d = snapshot.static_info.disk.devices[i];
        disk_static.push_back(
            {{"device_name", d.device_name}, {"mount_point", d.mount_point}, {"total_gb", d.total_gb}});
    }
    j["static"]["disk"] = disk_static;

    // Метрики процессора
    j["cpu"]["total_usage_percent"] = snapshot.cpu.total_usage_percent;
    j["cpu"]["temperature_celsius"] = snapshot.cpu.temperature_celsius;

    nlohmann::json cores = nlohmann::json::array();
    for (uint32_t i = 0; i < snapshot.cpu.core_count; ++i)
    {
        cores.push_back({{"usage_percent", snapshot.cpu.cores[i].usage_percent},
                         {"frequency_mhz", snapshot.cpu.cores[i].frequency_mhz}});
    }
    j["cpu"]["cores"] = cores;

    // Метрики RAM
    j["mem"]["ram_used_mb"]      = snapshot.mem.ram_used_mb;
    j["mem"]["ram_available_mb"] = snapshot.mem.ram_available_mb;
    j["mem"]["swap_used_mb"]     = snapshot.mem.swap_used_mb;

    // Метрики процессов
    nlohmann::json processes = nlohmann::json::array();
    for (uint32_t i = 0; i < snapshot.processes.process_count; ++i)
    {
        const auto &p = snapshot.processes.entries[i];
        processes.push_back({{"pid",         p.pid},
                             {"name",        p.name},
                             {"user",        p.user},
                             {"state",       static_cast<char>(p.state)},
                             {"cpu_percent", p.cpu_percent},
                             {"ram_rss_mb",  p.ram_rss_mb},
                             {"ram_percent", p.ram_percent}});
    }
    j["processes"] = processes;

    // Метрики сети
    nlohmann::json ifaces = nlohmann::json::array();
    for (uint32_t i = 0; i < snapshot.net.iface_count; ++i)
    {
        const auto &n = snapshot.net.ifaces[i];
        ifaces.push_back({{"name",         n.name},
                          {"rx_rate_kbps", n.rx_rate_kbps},
                          {"tx_rate_kbps", n.tx_rate_kbps},
                          {"rx_total_mb",  n.rx_total_mb},
                          {"tx_total_mb",  n.tx_total_mb}});
    }
    j["net"] = ifaces;

    // Метрики дисков
    nlohmann::json disks = nlohmann::json::array();
    for (uint32_t i = 0; i < snapshot.disk.device_count; ++i)
    {
        const auto &d = snapshot.disk.devices[i];
        disks.push_back({{"read_rate_kbps",  d.read_rate_kbps},
                         {"write_rate_kbps", d.write_rate_kbps},
                         {"used_gb",         d.used_gb},
                         {"free_gb",         d.free_gb},
                         {"usage_percent",   d.usage_percent}});
    }
    j["disk"] = disks;

    return j.dump();
}