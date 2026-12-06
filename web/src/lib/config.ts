import { DEFAULT_CONFIG, type Config } from './pomodoro'

// Lets tests and demos shorten sessions: ?focus=3&short=1&long=2&rounds=2 (seconds).
export function parseConfig(search: string): Config {
  const params = new URLSearchParams(search)
  const num = (key: keyof Config, integer = false): number => {
    const raw = params.get(key)
    if (raw === null || raw.trim() === '') return DEFAULT_CONFIG[key]
    const n = Number(raw)
    return Number.isFinite(n) && n > 0 && (!integer || Number.isInteger(n)) ? n : DEFAULT_CONFIG[key]
  }
  return { focus: num('focus'), short: num('short'), long: num('long'), rounds: num('rounds', true) }
}
