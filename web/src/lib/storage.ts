import { parseConfig } from './config'
import { DEFAULT_CONFIG, type Config } from './pomodoro'

export interface KeyValueStore {
  getItem(key: string): string | null
  setItem(key: string, value: string): void
}

const KEY = 'cyd-pomodoro-config'
const NUMBERS = ['focus', 'short', 'long', 'rounds'] as const
const PARAMS = [...NUMBERS, 'autoBreak', 'autoFocus']

function valid(value: unknown): value is Config {
  if (typeof value !== 'object' || value === null) return false
  const v = value as Record<string, unknown>
  return NUMBERS.every((k) => typeof v[k] === 'number' && Number.isFinite(v[k]) && (v[k] as number) > 0)
}

// URL params (for tests and demos) win, then the saved config, then the defaults.
export function loadConfig(search: string, store: KeyValueStore): Config {
  const params = new URLSearchParams(search)
  if (PARAMS.some((k) => params.has(k))) return parseConfig(search)
  try {
    const raw = store.getItem(KEY)
    if (raw) {
      const parsed: unknown = JSON.parse(raw)
      if (valid(parsed)) {
        // Configs saved before the auto start settings existed have no flags: they default to on.
        const p = parsed as Config
        return {
          focus: p.focus,
          short: p.short,
          long: p.long,
          rounds: p.rounds,
          autoBreak: typeof p.autoBreak === 'boolean' ? p.autoBreak : DEFAULT_CONFIG.autoBreak,
          autoFocus: typeof p.autoFocus === 'boolean' ? p.autoFocus : DEFAULT_CONFIG.autoFocus,
        }
      }
    }
  } catch {
    // blocked storage or bad JSON: fall through to the defaults
  }
  return DEFAULT_CONFIG
}

export function saveConfig(config: Config, store: KeyValueStore): void {
  try {
    store.setItem(KEY, JSON.stringify(config))
  } catch {
    // saving is a convenience only
  }
}
