import { describe, expect, it } from 'vitest'
import { loadConfig, saveConfig, type KeyValueStore } from './storage'
import { DEFAULT_CONFIG } from './pomodoro'

function fakeStore(initial: Record<string, string> = {}): KeyValueStore & { data: Record<string, string> } {
  const data = { ...initial }
  return {
    data,
    getItem: (k) => data[k] ?? null,
    setItem: (k, v) => {
      data[k] = v
    },
  }
}

describe('config storage', () => {
  it('returns defaults when nothing is stored', () => {
    expect(loadConfig('', fakeStore())).toEqual(DEFAULT_CONFIG)
  })

  it('round-trips a saved config', () => {
    const store = fakeStore()
    const config = { focus: 30 * 60, short: 4 * 60, long: 20 * 60, rounds: 3, autoBreak: false, autoFocus: true }
    saveConfig(config, store)
    expect(loadConfig('', store)).toEqual(config)
  })

  it('URL params win over the stored config', () => {
    const store = fakeStore()
    saveConfig({ ...DEFAULT_CONFIG, focus: 3000 }, store)
    expect(loadConfig('?focus=3&short=1&long=2&rounds=2', store)).toEqual({ ...DEFAULT_CONFIG, focus: 3, short: 1, long: 2, rounds: 2 })
  })

  it('a config saved before the auto start settings gets them switched on', () => {
    const old = '{"focus":1800,"short":240,"long":1200,"rounds":3}'
    expect(loadConfig('', fakeStore({ 'cyd-pomodoro-config': old }))).toEqual({
      focus: 1800, short: 240, long: 1200, rounds: 3, autoBreak: true, autoFocus: true,
    })
  })

  it('ignores corrupt stored data', () => {
    expect(loadConfig('', fakeStore({ 'cyd-pomodoro-config': '{nope' }))).toEqual(DEFAULT_CONFIG)
    expect(loadConfig('', fakeStore({ 'cyd-pomodoro-config': '{"focus":-1}' }))).toEqual(DEFAULT_CONFIG)
  })

  it('survives a store that throws', () => {
    const broken: KeyValueStore = {
      getItem: () => {
        throw new Error('blocked')
      },
      setItem: () => {
        throw new Error('blocked')
      },
    }
    expect(loadConfig('', broken)).toEqual(DEFAULT_CONFIG)
    expect(() => saveConfig(DEFAULT_CONFIG, broken)).not.toThrow()
  })
})
