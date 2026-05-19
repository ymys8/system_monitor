import {
    Chart,
    LineController,
    LineElement,
    PointElement,
    LinearScale,
    CategoryScale,
    Filler,
    Tooltip,
    Legend,
} from 'chart.js';

Chart.register(
    LineController,   // тип графика: линейный
    LineElement,      // сами линии
    PointElement,     // точки на линиях
    LinearScale,      // ось Y с числовыми значениями
    CategoryScale,    // ось X с метками (у нас пустые — только время)
    Filler,           // заливка под линией
    Tooltip,          // всплывающие подсказки при наведении
    Legend,           // легенда (подписи линий) — нужна для графика ядер
);

/** Количество точек в истории — 60 секунд */
const HISTORY_LEN = 60;

/**
 * Цвета линий для графика ядер CPU.
 * Каждое ядро получает свой цвет по индексу.
 * Если ядер больше 8 — цвета повторяются по кругу (% CORE_COLORS.length).
 */
const CORE_COLORS = [
    '#4ade80', // зелёный
    '#60a5fa', // голубой
    '#fb923c', // оранжевый
    '#c084fc', // фиолетовый
    '#f472b6', // розовый
    '#facc15', // жёлтый
    '#34d399', // бирюзовый
    '#f87171', // красный
];

function emptyHistory(): number[] {
    return new Array(HISTORY_LEN).fill(0);
}

function defaultScales() {
    return {
        y: {
            min: 0,
            max: 100,
            grid: { color: 'rgba(255, 255, 255, 0.05)' },
            ticks: {
                color: '#555',
                font: { size: 10, family: 'JetBrains Mono' },
                callback: (value: number | string) => value + '%',
            },
        },
        x: {
            display: false,
        },
    };
}

function defaultPlugins() {
    return {
        legend: { display: false },
        tooltip: {
            backgroundColor: '#1a1a1a',
            borderColor: '#2e2e2e',
            borderWidth: 1,
            titleColor: '#888',
            bodyColor: '#f0f0f0',
            titleFont: { family: 'JetBrains Mono', size: 10 },
            bodyFont: { family: 'JetBrains Mono', size: 11 },
        },
    };
}

// ГРАФИК ИСТОРИИ CPU (приоритетный блок)
export class CpuHistoryChart {
    private chart: Chart<'line', number[], string>;
    private history: number[] = emptyHistory();

    constructor(canvas: HTMLCanvasElement) {
        this.chart = new Chart(canvas, {
            type: 'line',
            data: {
                labels: new Array(HISTORY_LEN).fill(''),
                datasets: [{
                    data: this.history,
                    borderColor: '#4ade80',
                    backgroundColor: 'rgba(74, 222, 128, 0.08)',
                    borderWidth: 1.5,
                    pointRadius: 0,
                    tension: 0.4,
                    fill: true,
                }],
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                animation: { duration: 0 },
                scales: defaultScales(),
                plugins: defaultPlugins(),
            },
        });
    }

    /**
     * Добавляет новую точку в историю
     */
    update(totalUsagePercent: number): void {
        this.history.push(totalUsagePercent);
        this.history.shift();
        this.chart.update();
    }
}

// ГРАФИК ИСТОРИИ RAM (приоритетный блок)
export class RamHistoryChart {
    private chart: Chart<'line', number[], string>;
    private history: number[] = emptyHistory();

    constructor(canvas: HTMLCanvasElement) {
        this.chart = new Chart(canvas, {
            type: 'line',
            data: {
                labels: new Array(HISTORY_LEN).fill(''),
                datasets: [{
                    data: this.history,
                    borderColor: '#60a5fa',
                    backgroundColor: 'rgba(96, 165, 250, 0.08)',
                    borderWidth: 1.5,
                    pointRadius: 0,
                    tension: 0.4,
                    fill: true,
                }],
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                animation: { duration: 0 },
                scales: defaultScales(),
                plugins: defaultPlugins(),
            },
        });
    }

    update(ramPercent: number): void {
        this.history.push(ramPercent);
        this.history.shift();
        this.chart.update();
    }
}

// ГРАФИК ИСТОРИИ ДИСКА (приоритетный блок)
export class DiskHistoryChart {
    private chart: Chart<'line', number[], string>;
    private readHist: number[] = emptyHistory();
    private writeHist: number[] = emptyHistory();

    constructor(canvas: HTMLCanvasElement) {
        this.chart = new Chart(canvas, {
            type: 'line',
            data: {
                labels: new Array(HISTORY_LEN).fill(''),
                datasets: [
                    {
                        label: 'Read',
                        data: this.readHist,
                        borderColor: '#fb923c',
                        backgroundColor: 'rgba(251, 146, 60, 0.06)',
                        borderWidth: 1.5,
                        pointRadius: 0,
                        tension: 0.4,
                        fill: true,
                    },
                    {
                        label: 'Write',
                        data: this.writeHist,
                        borderColor: '#f87171',
                        backgroundColor: 'rgba(248, 113, 113, 0.04)',
                        borderWidth: 1.5,
                        pointRadius: 0,
                        tension: 0.4,
                        fill: true,
                    },
                ],
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                animation: { duration: 0 },
                scales: {
                    y: {
                        min: 0,
                        grid: { color: 'rgba(255, 255, 255, 0.05)' },
                        ticks: {
                            color: '#555',
                            font: { size: 10, family: 'JetBrains Mono' },
                            callback: (v: number | string) => v + ' KB/s',
                        },
                    },
                    x: { display: false },
                },
                plugins: {
                    legend: {
                        display: true,
                        labels: {
                            color: '#666',
                            boxWidth: 10,
                            font: { size: 10, family: 'JetBrains Mono' },
                        },
                    },
                    tooltip: defaultPlugins().tooltip,
                },
            },
        });
    }

    /** Принимает суммарные скорости по всем дискам */
    update(totalReadKbps: number, totalWriteKbps: number): void {
        this.readHist.push(totalReadKbps);
        this.readHist.shift();
        this.writeHist.push(totalWriteKbps);
        this.writeHist.shift();
        this.chart.update();
    }
}

// ГРАФИК ИСТОРИИ СЕТИ (приоритетный блок)
export class NetHistoryChart {
    private chart: Chart<'line', number[], string>;
    private rxHist: number[] = emptyHistory();
    private txHist: number[] = emptyHistory();

    constructor(canvas: HTMLCanvasElement) {
        this.chart = new Chart(canvas, {
            type: 'line',
            data: {
                labels: new Array(HISTORY_LEN).fill(''),
                datasets: [
                    {
                        label: 'RX',
                        data: this.rxHist,
                        borderColor: '#c084fc',
                        backgroundColor: 'rgba(192, 132, 252, 0.06)',
                        borderWidth: 1.5,
                        pointRadius: 0,
                        tension: 0.4,
                        fill: true,
                    },
                    {
                        label: 'TX',
                        data: this.txHist,
                        borderColor: '#818cf8',
                        backgroundColor: 'rgba(129, 140, 248, 0.04)',
                        borderWidth: 1.5,
                        pointRadius: 0,
                        tension: 0.4,
                        fill: true,
                    },
                ],
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                animation: { duration: 0 },
                scales: {
                    y: {
                        min: 0,
                        grid: { color: 'rgba(255, 255, 255, 0.05)' },
                        ticks: {
                            color: '#555',
                            font: { size: 10, family: 'JetBrains Mono' },
                            callback: (v: number | string) => v + ' KB/s',
                        },
                    },
                    x: { display: false },
                },
                plugins: {
                    legend: {
                        display: true,
                        labels: {
                            color: '#666',
                            boxWidth: 10,
                            font: { size: 10, family: 'JetBrains Mono' },
                        },
                    },
                    tooltip: defaultPlugins().tooltip,
                },
            },
        });
    }

    /** Принимает суммарные скорости по всем сетевым интерфейсам */
    update(totalRxKbps: number, totalTxKbps: number): void {
        this.rxHist.push(totalRxKbps);
        this.rxHist.shift();
        this.txHist.push(totalTxKbps);
        this.txHist.shift();
        this.chart.update();
    }
}

// ГРАФИК ПО ЯДРАМ CPU (детальная вкладка CPU)
export class CpuCoresChart {
    private chart: Chart<'line', number[], string>;
    private coreHistories: Map<number, number[]> = new Map();

    constructor(canvas: HTMLCanvasElement) {
        this.chart = new Chart(canvas, {
            type: 'line',
            data: {
                labels: new Array(HISTORY_LEN).fill(''),
                datasets: [],
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                animation: { duration: 0 },
                scales: defaultScales(),
                plugins: {
                    legend: {
                        display: true,
                        labels: {
                            color: '#666',
                            boxWidth: 10,
                            font: { size: 10, family: 'JetBrains Mono' },
                        },
                    },
                    tooltip: defaultPlugins().tooltip,
                },
            },
        });
    }

    /** Обновляет данные по каждому ядру. Принимает массив процентов загрузки. */
    update(coreUsages: number[]): void {
        // Если ядер стало больше чем dataset-ов - добавляем новые
        while (this.chart.data.datasets.length < coreUsages.length) {
            const i = this.chart.data.datasets.length;
            const color = CORE_COLORS[i % CORE_COLORS.length];
            const hist = emptyHistory();

            this.coreHistories.set(i, hist);

            this.chart.data.datasets.push({
                label: `Core ${i}`,
                data: hist,
                borderColor: color,
                backgroundColor: 'transparent',
                borderWidth: 1.5,
                pointRadius: 0,
                tension: 0.3,
                fill: false,
            });
        }

        // Обновляем историю каждого ядра
        coreUsages.forEach((usage, i) => {
            const hist = this.coreHistories.get(i);
            if (hist) {
                hist.push(usage);
                hist.shift();
            }
        });

        this.chart.update();
    }
}

// ГРАФИК ДЕТАЛЬНОЙ ВКЛАДКИ RAM
export class RamDetailChart {
    private chart: Chart<'line', number[], string>;
    private usedHist: number[] = emptyHistory();
    private totalMb: number = 0;

    constructor(canvas: HTMLCanvasElement) {
        this.chart = new Chart(canvas, {
            type: 'line',
            data: {
                labels: new Array(HISTORY_LEN).fill(''),
                datasets: [{
                    label: 'Used RAM',
                    data: this.usedHist,
                    borderColor: '#60a5fa',
                    backgroundColor: 'rgba(96, 165, 250, 0.10)',
                    borderWidth: 1.5,
                    pointRadius: 0,
                    tension: 0.4,
                    fill: true,
                }],
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                animation: { duration: 0 },
                scales: {
                    y: {
                        min: 0,
                        grid: { color: 'rgba(255, 255, 255, 0.05)' },
                        ticks: {
                            color: '#555',
                            font: { size: 10, family: 'JetBrains Mono' },
                            callback: (v: number | string) => {
                                const mb = Number(v);
                                return mb >= 1024 ? (mb / 1024).toFixed(1) + ' GB' : mb + ' MB';
                            },
                        },
                    },
                    x: { display: false },
                },
                plugins: defaultPlugins(),
            },
        });
    }

    update(usedMb: number, totalMb: number): void {
        if (totalMb !== this.totalMb) {
            this.totalMb = totalMb;
            const yScale = this.chart.options.scales?.['y'];
            if (yScale) yScale.max = totalMb;
        }

        this.usedHist.push(usedMb);
        this.usedHist.shift();
        this.chart.update();
    }
}