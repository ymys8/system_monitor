# Метрики системного монитора

## CPU

| Метрика | Источник | Единица | Примечание |
|---|---|---|---|
| Общая загрузка | `/proc/stat` | % | Дельта между снимками |
| Загрузка по ядрам | `/proc/stat` | % | Строки `cpu0`, `cpu1`... |
| Частота | `/proc/cpuinfo` | MHz | Поле `cpu MHz` |
| Модель процессора | `/proc/cpuinfo` | string | Поле `model name` |
| Число ядер | `/proc/cpuinfo` | шт | Поле `cpu cores` |
| Температура | `/sys/class/thermal/thermal_zone*/temp` | °C | Делить на 1000 |

---

## Память

| Метрика | Источник | Единица | Примечание |
|---|---|---|---|
| Всего RAM | `/proc/meminfo` | MB | `MemTotal` |
| Использовано RAM | `/proc/meminfo` | MB | `MemTotal - MemAvailable` |
| Доступно RAM | `/proc/meminfo` | MB | `MemAvailable` |
| Буферы | `/proc/meminfo` | MB | `Buffers` |
| Кэш | `/proc/meminfo` | MB | `Cached` |
| Всего Swap | `/proc/meminfo` | MB | `SwapTotal` |
| Использовано Swap | `/proc/meminfo` | MB | `SwapTotal - SwapFree` |

---

## Процессы

| Метрика | Источник | Единица | Примечание |
|---|---|---|---|
| PID | `/proc/<pid>/stat` | int | Первое поле |
| Имя процесса | `/proc/<pid>/stat` | string | Второе поле (в скобках) |
| Статус | `/proc/<pid>/stat` | char | R / S / D / Z / T |
| CPU % | `/proc/<pid>/stat` | % | Дельта utime+stime / дельта общего времени |
| RAM (RSS) | `/proc/<pid>/status` | MB | `VmRSS` |
| RAM % | `/proc/<pid>/status` + `/proc/meminfo` | % | VmRSS / MemTotal |
| Пользователь | `/proc/<pid>/status` + `/etc/passwd` | string | UID → имя через `getpwuid()` |
| Командная строка | `/proc/<pid>/cmdline` | string | Аргументы через `\0` |
| Общее число процессов | `/proc/` | шт | Счётчик числовых каталогов |

### Статусы процессов

| Символ | Значение |
|---|---|
| R | Running — выполняется |
| S | Sleeping — ожидает события |
| D | Disk sleep — ожидает I/O |
| Z | Zombie — завершён, не убран родителем |
| T | Stopped — остановлен сигналом |

---

## Сеть

| Метрика | Источник | Единица | Примечание |
|---|---|---|---|
| Скорость приёма (RX) | `/proc/net/dev` | KB/s | Дельта bytes по интерфейсу |
| Скорость передачи (TX) | `/proc/net/dev` | KB/s | Дельта bytes по интерфейсу |
| Суммарно принято (RX) | `/proc/net/dev` | MB | Накопленный счётчик bytes |
| Суммарно передано (TX) | `/proc/net/dev` | MB | Накопленный счётчик bytes |
| Имя интерфейса | `/proc/net/dev` | string | eth0, wlan0, lo... |

---

## Диск / I/O

| Метрика | Источник | Единица | Примечание |
|---|---|---|---|
| Скорость чтения | `/proc/diskstats` | KB/s | Дельта sectors read * 512 |
| Скорость записи | `/proc/diskstats` | KB/s | Дельта sectors written * 512 |
| Имя устройства | `/proc/diskstats` | string | sda, nvme0n1... |
| Всего на разделе | `statvfs()` | GB | `f_blocks * f_frsize` |
| Использовано | `statvfs()` | GB | `(f_blocks - f_bfree) * f_frsize` |
| Свободно | `statvfs()` | GB | `f_bavail * f_frsize` |
| Заполненность | `statvfs()` | % | Использовано / Всего |
| Точка монтирования | `/proc/mounts` | string | /, /home, /boot... |
