import type { SystemSnapshot } from './types';

/**
 * Тип колбэка для новых данных
 */
type SnapshotCallback = (snapshot: SystemSnapshot) => void;

/**
 * Тип колбэка для изменения статуса соединения
 */
type StatusCallback = (connected: boolean) => void;

/** Пауза перед попыткой переподключения (мс) */
const RECONNECT_DELAY_MS = 3000;

/**
 * Класс управления WebSocket-соединением
 */
export class MetricsConnection {

    private ws: WebSocket | null = null; // текущее соединение
    private reconnectTimer: ReturnType<typeof setTimeout> | null = null; // таймер переподключения
    private maxRxKbps: number = 1;  // максимум RX за сессию
    private maxTxKbps: number = 1;  // максимум TX за сессию

    private readonly url: string;
    private readonly onSnapshot: SnapshotCallback;
    private readonly onStatus: StatusCallback;

    constructor(url: string, onSnapshot: SnapshotCallback, onStatus: StatusCallback) {
        this.url = url;
        this.onSnapshot = onSnapshot;
        this.onStatus = onStatus;
    }

    /** Открывает WebSocket-соединение и навешивает обработчики событий */
    connect(): void {
        if (this.ws?.readyState === WebSocket.OPEN) return;

        this.ws = new WebSocket(this.url);

        this.ws.onopen = () => {
            this.onStatus(true);
            this.clearReconnectTimer();
        };

        this.ws.onmessage = (event: MessageEvent<string>) => {
            this.handleMessage(event.data);
        };

        this.ws.onclose = () => {
            this.onStatus(false);
            this.scheduleReconnect();
        };

        this.ws.onerror = () => {
            console.error('[WS] Ошибка соединения');
            this.ws?.close();
        };
    }

    /** Закрывает соединение и отменяет переподключение */
    disconnect(): void {
        this.clearReconnectTimer();
        this.ws?.close();
        this.ws = null;
    }

    /** Текущий максимум RX */
    getMaxRx(): number { return this.maxRxKbps; }

    /** Текущий максимум TX */
    getMaxTx(): number { return this.maxTxKbps; }

    /**
     * Разбирает входящую строку JSON и вызывает колбэк с данными
     */
    private handleMessage(raw: string): void {
        try {
            const snapshot = JSON.parse(raw) as SystemSnapshot;

            this.updateNetMaxima(snapshot);

            this.onSnapshot(snapshot);

        } catch (err) {
            console.error('[WS] Ошибка разбора JSON:', err);
        }
    }

    /**
     * Отслеживает максимальные скорости сети за сессию
     */
    private updateNetMaxima(snapshot: SystemSnapshot): void {
        for (const iface of snapshot.net) {
            if (iface.rx_rate_kbps > this.maxRxKbps) this.maxRxKbps = iface.rx_rate_kbps;
            if (iface.tx_rate_kbps > this.maxTxKbps) this.maxTxKbps = iface.tx_rate_kbps;
        }
    }

    /** Планирует переподключение через RECONNECT_DELAY_MS миллисекунд */
    private scheduleReconnect(): void {
        if (this.reconnectTimer !== null) return;

        this.reconnectTimer = setTimeout(() => {
            this.reconnectTimer = null;
            this.connect();
        }, RECONNECT_DELAY_MS);
    }

    /** Отменяет запланированное переподключение */
    private clearReconnectTimer(): void {
        if (this.reconnectTimer !== null) {
            clearTimeout(this.reconnectTimer);
            this.reconnectTimer = null;
        }
    }
}