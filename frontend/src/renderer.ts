import type { SystemSnapshot, ProcessEntry, DiskDevSnapshot, NetIfaceSnapshot } from './types';
import {
    formatMb,
    formatKbps,
    formatGb,
    formatPercent,
    formatMhz,
    clamp,
    barColorClass,
    processStateInfo,
    ramPercent,
} from './utils';
import {
    CpuHistoryChart,
    RamHistoryChart,
    DiskHistoryChart,
    NetHistoryChart,
    CpuCoresChart,
    RamDetailChart,
} from './charts';


/**
 * Находит элемент по id. Бросает ошибку если не найден
 */
function el(id: string): HTMLElement {
    const element = document.getElementById(id);
    if (!element) throw new Error(`Элемент #${id} не найден в DOM`);
    return element;
}

/**
 * Находит canvas-элемент по id и возвращает с правильным типом
 */
function canvas(id: string): HTMLCanvasElement {
    return el(id) as HTMLCanvasElement;
}

/**
 * Устанавливает текстовое содержимое элемента
 */
function setText(id: string, value: string): void {
    el(id).textContent = value;
}

/**
 * Обновляет прогресс-бар: ширина + цветовой класс + текст поверх.
 *
 * @param barId   - id внутреннего div (заполненная часть)
 * @param labelId - id span с текстом процента
 * @param percent - значение от 0 до 100
 * @param label   - текст для отображения (если не передан — форматируем percent)
 */
function setBar(barId: string, labelId: string, percent: number, label?: string): void {
    const bar = el(barId);
    const clamped = clamp(percent, 0, 100);

    bar.style.width = clamped + '%';

    // Убираем старый класс цвета и ставим новый
    bar.classList.remove('usage-low', 'usage-high');
    bar.classList.add(barColorClass(percent));

    // Текст поверх бара
    setText(labelId, label ?? formatPercent(percent));
}

// Типы для сортировки таблицы процессов
type SortKey = 'pid' | 'name' | 'user' | 'state' | 'cpu_percent' | 'ram_rss_mb' | 'ram_percent';
type SortDir = 'asc' | 'desc';

// ГЛАВНЫЙ КЛАСС РЕНДЕРЕРА
export class Renderer {

    // Графики
    private cpuHistoryChart: CpuHistoryChart;
    private ramHistoryChart: RamHistoryChart;
    private diskHistoryChart: DiskHistoryChart;
    private netHistoryChart: NetHistoryChart;
    private cpuCoresChart: CpuCoresChart;
    private ramDetailChart: RamDetailChart;

    // Состояние таблицы процессов
    private sortKey: SortKey = 'cpu_percent'; // колонка сортировки по умолчанию
    private sortDir: SortDir = 'desc';        // направление: сначала самые загруженные
    private lastProcesses: ProcessEntry[] = [];     // последний список — для пересортировки

    // Состояние вкладок
    private activeTab: string = 'cpu'; // активная вкладка по умолчанию

    // Флаг первого рендера
    // Статическую информацию (hostname, модель CPU) рисуем только один раз
    private firstRender: boolean = true;

    // Максимумы для баров сети
    private maxRxKbps: number = 1;
    private maxTxKbps: number = 1;

    // Мапы для детальных графиков дисков и сети
    private diskCharts: Map<string, Chart> = new Map();
    private netCharts: Map<string, Chart> = new Map();

    constructor() {
        this.cpuHistoryChart = new CpuHistoryChart(canvas('cpu-history-canvas'));
        this.ramHistoryChart = new RamHistoryChart(canvas('ram-history-canvas'));
        this.diskHistoryChart = new DiskHistoryChart(canvas('disk-history-canvas'));
        this.netHistoryChart = new NetHistoryChart(canvas('net-history-canvas'));
        this.cpuCoresChart = new CpuCoresChart(canvas('cpu-cores-canvas'));
        this.ramDetailChart = new RamDetailChart(canvas('ram-detail-canvas'));

        this.setupTabs();
        this.setupTableSort();
    }

    /**
     * Главная точка входа
     */
    update(snapshot: SystemSnapshot, maxRxKbps: number, maxTxKbps: number): void {
        this.maxRxKbps = maxRxKbps;
        this.maxTxKbps = maxTxKbps;

        if (this.firstRender) {
            this.renderStaticInfo(snapshot);
            this.firstRender = false;
        }

        this.renderCpuPriority(snapshot);
        this.renderRamPriority(snapshot);
        this.renderDiskPriority(snapshot);
        this.renderNetPriority(snapshot);

        this.lastProcesses = snapshot.processes;
        this.renderProcessTable();

        this.renderCpuDetail(snapshot);
        this.renderMemDetail(snapshot);
        this.renderDiskDetail(snapshot);
        this.renderNetDetail(snapshot);
    }

    /** Обновляет индикатор соединения в шапке */
    setConnected(connected: boolean): void {
        const dot = el('connection-dot');
        const label = el('connection-label');

        dot.className = 'conn-dot ' + (connected ? 'conn-ok' : 'conn-lost');
        label.textContent = connected ? 'Connected' : 'Reconnecting...';
    }

    /** Заполняет шапку и детальную вкладку CPU данными которые не меняются */
    private renderStaticInfo(s: SystemSnapshot): void {
        setText('info-hostname', s.static.system.hostname);
        setText('info-os', s.static.system.os_name);
        setText('info-kernel', s.static.system.kernel_version);
        setText('info-arch', s.static.system.architecture);
        setText('info-cpu-model', s.static.cpu.model_name);
        setText('info-cpu-cores', `${s.static.cpu.core_count}C / ${s.static.cpu.logical_count}T`);

        // Детальная вкладка CPU
        setText('detail-cpu-model', s.static.cpu.model_name);
        setText('detail-cpu-cores', `${s.static.cpu.core_count} / ${s.static.cpu.logical_count}`);

        // Детальная вкладка Memory
        setText('detail-ram-total', formatMb(s.static.mem.ram_total_mb));
        setText('detail-swap-total', formatMb(s.static.mem.swap_total_mb));
    }

    // Приоритетный блок: CPU
    private renderCpuPriority(s: SystemSnapshot): void {
        const usage = s.cpu.total_usage_percent;
        const temp = s.cpu.temperature_celsius;

        setText('cpu-usage-value', formatPercent(usage));
        setText('cpu-temp-value', temp > 0 ? temp.toFixed(1) + '°C' : 'N/A');
        setBar('cpu-usage-bar', 'cpu-bar-label', usage);

        this.cpuHistoryChart.update(usage);
    }

    // Приоритетный блок: RAM
    private renderRamPriority(s: SystemSnapshot): void {
        const totalMb = s.static.mem.ram_total_mb;
        const usedMb = s.mem.ram_used_mb;
        const pct = ramPercent(usedMb, totalMb);

        setText('ram-used-value', formatMb(usedMb));
        setText('ram-total-label', formatMb(totalMb));
        setBar('ram-bar', 'ram-bar-label', pct);

        this.ramHistoryChart.update(pct);
    }

    // Приоритетный блок: Диск
    private renderDiskPriority(s: SystemSnapshot): void {
        if (s.disk.length === 0) return;

        // Суммируем скорости по всем разделам
        let totalReadKbps = 0;
        let totalWriteKbps = 0;
        let totalUsedGb = 0;
        let totalGb = 0;

        s.disk.forEach((dev, i) => {
            totalReadKbps += dev.read_rate_kbps;
            totalWriteKbps += dev.write_rate_kbps;
            totalUsedGb += dev.used_gb;
            totalGb += s.static.disk[i]?.total_gb ?? 0;
        });

        // Текст в шапке карточки — суммарные скорости
        setText('disk-rw-value',
            `↓ ${formatKbps(totalReadKbps)}  ↑ ${formatKbps(totalWriteKbps)}`
        );

        // Прогресс-бар
        const avgUsagePct = totalGb > 0 ? (totalUsedGb / totalGb) * 100 : 0;
        setBar('disk-bar', 'disk-bar-label', avgUsagePct);

        this.diskHistoryChart.update(totalReadKbps, totalWriteKbps);
    }

    // Приоритетный блок: Сеть
    private renderNetPriority(s: SystemSnapshot): void {
        if (s.net.length === 0) return;

        // Суммируем трафик по всем интерфейсам
        let totalRxKbps = 0;
        let totalTxKbps = 0;

        for (const iface of s.net) {
            totalRxKbps += iface.rx_rate_kbps;
            totalTxKbps += iface.tx_rate_kbps;
        }

        setText('net-rx-value', formatKbps(totalRxKbps));
        setText('net-tx-value', formatKbps(totalTxKbps));

        // Бары сети
        const rxPct = clamp((totalRxKbps / this.maxRxKbps) * 100, 0, 100);
        const txPct = clamp((totalTxKbps / this.maxTxKbps) * 100, 0, 100);

        setBar('net-rx-bar', 'net-rx-bar-label', rxPct, formatKbps(totalRxKbps));
        setBar('net-tx-bar', 'net-tx-bar-label', txPct, formatKbps(totalTxKbps));

        this.netHistoryChart.update(totalRxKbps, totalTxKbps);
    }

    // Таблица процессов

    /**
     * Устанавливает обработчики кликов на заголовки таблицы.
     */
    private setupTableSort(): void {
        document.querySelectorAll<HTMLElement>('.sortable').forEach(th => {
            th.addEventListener('click', () => {
                const key = th.dataset['key'] as SortKey;

                if (this.sortKey === key) {
                    this.sortDir = this.sortDir === 'desc' ? 'asc' : 'desc';
                } else {
                    this.sortKey = key;
                    this.sortDir = 'desc';
                }

                this.updateSortIndicators();
                this.renderProcessTable();
            });
        });
    }

    /** Обновляет визуальные стрелки на заголовках таблицы */
    private updateSortIndicators(): void {
        document.querySelectorAll<HTMLElement>('.sortable').forEach(th => {
            th.classList.remove('sort-active', 'sort-asc', 'sort-desc');

            if (th.dataset['key'] === this.sortKey) {
                th.classList.add('sort-active');
                th.classList.add(this.sortDir === 'asc' ? 'sort-asc' : 'sort-desc');
            }
        });
    }

    /** Сортирует и отрисовывает топ-10 процессов */
    private renderProcessTable(): void {
        const tbody = el('proc-tbody');

        // Обновляем счётчик всех процессов
        setText('proc-total-count', String(this.lastProcesses.length));

        // Сортируем копию массива
        const sorted = [...this.lastProcesses].sort((a, b) => {
            const valA = a[this.sortKey];
            const valB = b[this.sortKey];

            if (typeof valA === 'number' && typeof valB === 'number') {
                return this.sortDir === 'asc' ? valA - valB : valB - valA;
            }

            // Строки — сравниваем лексикографически
            const strA = String(valA).toLowerCase();
            const strB = String(valB).toLowerCase();
            const cmp = strA.localeCompare(strB);
            return this.sortDir === 'asc' ? cmp : -cmp;
        });

        const top10 = sorted.slice(0, 10);
        tbody.innerHTML = '';

        top10.forEach(proc => {
            const stateInfo = processStateInfo(proc.state);
            const isHighCpu = proc.cpu_percent > 50;

            // Создаём строку таблицы
            const tr = document.createElement('tr');
            if (isHighCpu) tr.classList.add('proc-high-cpu');
            tr.innerHTML = `
                <td>${proc.pid}</td>
                <td class="col-name"></td>
                <td>${proc.user}</td>
                <td><span class="state-badge ${stateInfo.cssClass}">${stateInfo.label}</span></td>
                <td>${formatPercent(proc.cpu_percent)}</td>
                <td>${formatMb(proc.ram_rss_mb)}</td>
                <td>${formatPercent(proc.ram_percent)}</td>
            `;

            const nameCell = tr.querySelector('.col-name');
            if (nameCell) nameCell.textContent = proc.name;

            tbody.appendChild(tr);
        });
    }

    // Детальные вкладки

    /** Обновляет детальную вкладку CPU */
    private renderCpuDetail(s: SystemSnapshot): void {
        setText('detail-cpu-usage', formatPercent(s.cpu.total_usage_percent));
        setText('detail-cpu-temp',
            s.cpu.temperature_celsius > 0 ? s.cpu.temperature_celsius.toFixed(1) + '°C' : 'N/A'
        );

        this.cpuCoresChart.update(s.cpu.cores.map(c => c.usage_percent));
        this.renderCoreCards(s);
    }

    /** Создаёт или обновляет мини-карточки ядер в детальной вкладке CPU */
    private renderCoreCards(s: SystemSnapshot): void {
        const grid = el('cpu-cores-grid');

        // Создаём карточки при первом рендере или если количество ядер изменилось
        if (grid.children.length !== s.cpu.cores.length) {
            grid.innerHTML = '';

            s.cpu.cores.forEach((_, i) => {
                const card = document.createElement('div');
                card.className = 'core-card';
                card.innerHTML = `
                    <span class="core-label">Core ${i}</span>
                    <span class="core-usage" id="core-usage-${i}">—</span>
                    <span class="core-freq"  id="core-freq-${i}">—</span>
                `;
                grid.appendChild(card);
            });
        }

        s.cpu.cores.forEach((core, i) => {
            const usageEl = document.getElementById(`core-usage-${i}`);
            const freqEl = document.getElementById(`core-freq-${i}`);
            if (usageEl) usageEl.textContent = formatPercent(core.usage_percent);
            if (freqEl) freqEl.textContent = formatMhz(core.frequency_mhz);
        });
    }

    /** Обновляет детальную вкладку RAM */
    private renderMemDetail(s: SystemSnapshot): void {
        const totalMb = s.static.mem.ram_total_mb;
        const usedMb = s.mem.ram_used_mb;
        const availMb = s.mem.ram_available_mb;
        const pct = ramPercent(usedMb, totalMb);

        setText('detail-ram-used', formatMb(usedMb));
        setText('detail-ram-avail', formatMb(availMb));
        setBar('detail-ram-bar', 'detail-ram-bar-label', pct);

        const swapTotal = s.static.mem.swap_total_mb;
        const swapUsed = s.mem.swap_used_mb;
        const swapPct = ramPercent(swapUsed, swapTotal);

        setText('detail-swap-used', formatMb(swapUsed));
        setBar('detail-swap-bar', 'detail-swap-bar-label', swapPct);

        this.ramDetailChart.update(usedMb, totalMb);
    }

    /** Создаёт или обновляет карточки дисков в детальной вкладке */
    private renderDiskDetail(s: SystemSnapshot): void {
        const container = el('disk-detail-list');

        s.disk.forEach((dev, i) => {
            const staticDev = s.static.disk[i];
            if (!staticDev) return;

            const cardId = `disk-card-${i}`;

            if (!document.getElementById(cardId)) {
                container.appendChild(this.createDiskCard(cardId, staticDev.mount_point, staticDev.device_name, i));
            }

            this.updateDiskCard(i, dev, staticDev.total_gb);
        });
    }

    /** Создаёт HTML-карточку для одного дискового раздела */
    private createDiskCard(id: string, mount: string, device: string, index: number): HTMLElement {
        const card = document.createElement('div');
        card.className = 'disk-device-card';
        card.id = id;
        card.innerHTML = `
            <div class="disk-device-header">
                <span class="disk-mount">${mount}</span>
                <span class="disk-device-name">${device}</span>
            </div>
            <div class="progress-track">
                <div class="progress-bar" id="disk-bar-${index}">
                <span class="progress-label" id="disk-label-${index}">0%</span>
                </div>
            </div>
            <div class="disk-stats-row">
                <div class="disk-stat">
                <span class="stat-label">Used</span>
                <span class="stat-value small" id="disk-used-${index}">—</span>
                </div>
                <div class="disk-stat">
                <span class="stat-label">Free</span>
                <span class="stat-value small" id="disk-free-${index}">—</span>
                </div>
                <div class="disk-stat">
                <span class="stat-label">Read</span>
                <span class="stat-value small" id="disk-read-${index}">—</span>
                </div>
                <div class="disk-stat">
                <span class="stat-label">Write</span>
                <span class="stat-value small" id="disk-write-${index}">—</span>
                </div>
            </div>
        `;
        return card;
    }

    /** Обновляет данные в карточке диска */
    private updateDiskCard(index: number, dev: DiskDevSnapshot, totalGb: number): void {
        setBar(`disk-bar-${index}`, `disk-label-${index}`, dev.usage_percent);
        setText(`disk-used-${index}`, formatGb(dev.used_gb));
        setText(`disk-free-${index}`, formatGb(dev.free_gb));
        setText(`disk-read-${index}`, formatKbps(dev.read_rate_kbps));
        setText(`disk-write-${index}`, formatKbps(dev.write_rate_kbps));
    }

    /** Создаёт или обновляет карточки сетевых интерфейсов */
    private renderNetDetail(s: SystemSnapshot): void {
        const container = el('net-detail-list');

        s.net.forEach((iface, i) => {
            const cardId = `net-card-${i}`;

            if (!document.getElementById(cardId)) {
                container.appendChild(this.createNetCard(cardId, iface.name, i));
            }

            this.updateNetCard(i, iface);
        });
    }

    /** Создаёт HTML-карточку для одного сетевого интерфейса */
    private createNetCard(id: string, name: string, index: number): HTMLElement {
        const card = document.createElement('div');
        card.className = 'net-iface-card';
        card.id = id;
        card.innerHTML = `
            <div class="net-iface-header">
                <span class="net-iface-name">${name}</span>
            </div>
            <div class="net-stats-row">
                <div class="net-stat">
                <span class="stat-label">RX Rate</span>
                <span class="stat-value small" id="net-rx-rate-${index}">—</span>
                </div>
                <div class="net-stat">
                <span class="stat-label">TX Rate</span>
                <span class="stat-value small" id="net-tx-rate-${index}">—</span>
                </div>
                <div class="net-stat">
                <span class="stat-label">RX Total</span>
                <span class="stat-value small" id="net-rx-total-${index}">—</span>
                </div>
                <div class="net-stat">
                <span class="stat-label">TX Total</span>
                <span class="stat-value small" id="net-tx-total-${index}">—</span>
                </div>
            </div>
        `;
        return card;
    }

    /** Обновляет данные в карточке сетевого интерфейса */
    private updateNetCard(index: number, iface: NetIfaceSnapshot): void {
        setText(`net-rx-rate-${index}`, formatKbps(iface.rx_rate_kbps));
        setText(`net-tx-rate-${index}`, formatKbps(iface.tx_rate_kbps));
        setText(`net-rx-total-${index}`, formatMb(iface.rx_total_mb));
        setText(`net-tx-total-${index}`, formatMb(iface.tx_total_mb));
    }

    // Переключение вкладок

    /** Подвешивает обработчики кликов на кнопки табов */
    private setupTabs(): void {
        document.querySelectorAll<HTMLElement>('.tab-btn').forEach(btn => {
            btn.addEventListener('click', () => {
                const tab = btn.dataset['tab'];
                if (tab) this.switchTab(tab);
            });
        });
    }

    /**
     * Переключает активную вкладку
     */
    private switchTab(tab: string): void {
        this.activeTab = tab;

        document.querySelectorAll<HTMLElement>('.tab-btn').forEach(btn => {
            btn.classList.remove('active');
        });

        document.querySelectorAll<HTMLElement>('.tab-panel').forEach(panel => {
            panel.classList.remove('tab-panel--active');
        });

        const activeBtn = document.querySelector<HTMLElement>(`[data-tab="${tab}"]`);
        activeBtn?.classList.add('active');

        if (tab === 'all') {
            this.renderAllTab();
        }

        const activePanel = el(`tab-${tab}`);
        activePanel.classList.add('tab-panel--active');
    }

    /**
     * Наполняет вкладку "All" содержимым остальных вкладок
     */
    private renderAllTab(): void {
        const allInner = el('tab-all-inner');
        allInner.innerHTML = '';

        const tabs = ['cpu', 'memory', 'disk', 'network'];

        const grid = document.createElement('div');
        grid.className = 'all-grid';

        tabs.forEach(tabId => {
            const source = el(`tab-${tabId}`);
            const clone = source.cloneNode(true) as HTMLElement;

            clone.removeAttribute('id');
            clone.classList.add('tab-panel--active');

            if (tabId === 'disk' || tabId === 'network') {
                grid.appendChild(clone);
            } else {
                allInner.appendChild(clone);
            }
        });

        allInner.appendChild(grid);
    }
}

import type { Chart } from 'chart.js';