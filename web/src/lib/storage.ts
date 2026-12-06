import { parseConfig } from './config'
import { DEFAULT_CONFIG, type Config } from './pomodoro'

export interface KeyValueStore {
  getItem(key: string): string | null
  setItem(key: string, value: string): void
}

const KEY = 'cyd-pomodoro-config'
const FIELDS: (keyof Config)[] = ['focus', 'short', 'long', 'rounds']

function valid(value: unknown): value is Config {
  if (typeof value !== 'object' || value === null) return false
  const v = value as Record<string, unknown>
  return FIELDS.every((k) => typeof v[k] === 'number' && Number.isFinite(v[k]) && (v[k] as number) > 0)
}

// URL params (for tests and demos) win, then the saved config, then the defaults.
export function loadConfig(search: string, store: KeyValueStore): Config {
  const params = new URLSearchParams(search)
  if (FIELDS.some((k) => params.has(k))) return parseConfig(search)
  try {
    const raw = store.getItem(KEY)
    if (raw) {
      const parsed: unknown = JSON.parse(raw)
      if (valid(parsed)) return { focus: parsed.focus, short: parsed.short, long: parsed.long, rounds: parsed.rounds }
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
