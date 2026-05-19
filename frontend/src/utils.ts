import type { ProcessState } from './types';

/**
 * Форматирует мегабайты в читаемую строку.
 * Если значение >= 1024 МБ — переводит в ГБ.
 */
export function formatMb(mb: number): string {
  if (mb >= 1024) {
    return (mb / 1024).toFixed(1) + ' GB';
  }
  return mb.toFixed(0) + ' MB';
}

/**
 * Форматирует скорость в килобитах/сек в читаемую строку.
 * Переводит в MB/s если значение >= 1024.
 */
export function formatKbps(kbps: number): string {
  if (kbps >= 1024) {
    return (kbps / 1024).toFixed(1) + ' MB/s';
  }
  return kbps.toFixed(0) + ' KB/s';
}

/**
 * Форматирует гигабайты с одним знаком после запятой
 */
export function formatGb(gb: number): string {
  return gb.toFixed(1) + ' GB';
}

/**
 * Форматирует процент с одним знаком после запятой
 */
export function formatPercent(value: number): string {
  return value.toFixed(1) + '%';
}

/**
 * Форматирует частоту в МГц.
 * Если значение >= 1000 — переводит в ГГц
 */
export function formatMhz(mhz: number): string {
  if (mhz >= 1000) {
    return (mhz / 1000).toFixed(1) + ' GHz';
  }
  return mhz.toFixed(0) + ' MHz';
}

/**
 * Ограничивает число в диапазоне [min, max]
 */
export function clamp(value: number, min: number, max: number): number {
  return Math.min(Math.max(value, min), max);
}

/**
 * Определяет CSS-класс для прогресс-бара по проценту загрузки
 */
export function barColorClass(percent: number): 'usage-low' | 'usage-high' {
  return percent >= 80 ? 'usage-high' : 'usage-low';
}

/**
 * Возвращает метку и CSS-класс для отображения состояния процесса
 */
export function processStateInfo(state: ProcessState): { label: string; cssClass: string } {
  const map: Record<ProcessState, { label: string; cssClass: string }> = {
    'R': { label: 'Run',    cssClass: 'state-run'     },
    'S': { label: 'Sleep',  cssClass: 'state-sleep'   },
    'D': { label: 'Disk',   cssClass: 'state-disk'    },
    'Z': { label: 'Zombie', cssClass: 'state-zombie'  },
    'T': { label: 'Stop',   cssClass: 'state-stop'    },
    '?': { label: '?',      cssClass: 'state-unknown' },
  };

  return map[state] ?? map['?'];
}

/**
 * Вычисляет процент использования RAM
 */
export function ramPercent(usedMb: number, totalMb: number): number {
  if (totalMb === 0) return 0;
  return (usedMb / totalMb) * 100;
}

/**
 * Вычисляет максимальную скорость сети по всем интерфейсам.
 */
export function maxRate(rates: number[]): number {
  return Math.max(1, ...rates);
}