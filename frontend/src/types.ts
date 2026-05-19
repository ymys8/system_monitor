export interface SystemStaticInfo {
    hostname: string;
    os_name: string;
    kernel_version: string;
    architecture: string;
}

export interface CpuStaticInfo {
    model_name: string;
    core_count: number;
    logical_count: number;
}

export interface MemStaticInfo {
    ram_total_mb: number;
    swap_total_mb: number;
}

export interface DiskDevStaticInfo {
    device_name: string;
    mount_point: string;
    total_gb: number;
}

export interface StaticInfo {
    system: SystemStaticInfo;
    cpu: CpuStaticInfo;
    mem: MemStaticInfo;
    disk: DiskDevStaticInfo[];
}

export interface CpuCoreSnapshot {
    usage_percent: number;
    frequency_mhz: number;
}

export interface CpuMetrics {
    total_usage_percent: number;
    temperature_celsius: number;
    cores: CpuCoreSnapshot[];
}

export interface MemMetrics {
    ram_used_mb: number;
    ram_available_mb: number;
    swap_used_mb: number;
}

export type ProcessState = 'R' | 'S' | 'D' | 'Z' | 'T' | '?';

export interface ProcessEntry {
    pid: number;
    name: string;
    user: string;
    state: ProcessState;
    cpu_percent: number;
    ram_rss_mb: number;
    ram_percent: number;
}

export interface NetIfaceSnapshot {
    name: string;
    rx_rate_kbps: number;
    tx_rate_kbps: number;
    rx_total_mb: number;
    tx_total_mb: number;
}

export interface DiskDevSnapshot {
    read_rate_kbps: number;
    write_rate_kbps: number;
    used_gb: number;
    free_gb: number;
    usage_percent: number;
}

export interface SystemSnapshot {
    static: StaticInfo;
    cpu: CpuMetrics;
    mem: MemMetrics;
    processes: ProcessEntry[];
    net: NetIfaceSnapshot[];
    disk: DiskDevSnapshot[];
}