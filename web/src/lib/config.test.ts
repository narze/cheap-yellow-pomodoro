import { describe, expect, it } from 'vitest'
import { parseConfig } from './config'
import { DEFAULT_CONFIG } from './pomodoro'

describe('parseConfig', () => {
  it('returns defaults for an empty query', () => {
    expect(parseConfig('')).toEqual(DEFAULT_CONFIG)
  })

  it('reads all four values', () => {
    expect(parseConfig('?focus=3&short=1&long=2&rounds=2')).toEqual({ ...DEFAULT_CONFIG, focus: 3, short: 1, long: 2, rounds: 2 })
  })

  it('reads the auto start flags', () => {
    expect(parseConfig('?autoBreak=0&autoFocus=false')).toMatchObject({ autoBreak: false, autoFocus: false })
    expect(parseConfig('?autoBreak=1&autoFocus=true')).toMatchObject({ autoBreak: true, autoFocus: true })
    expect(parseConfig('?autoBreak=maybe')).toMatchObject({ autoBreak: true })
  })

  it('ignores invalid values', () => {
    expect(parseConfig('?focus=abc&short=-1&long=0&rounds=1.5')).toEqual(DEFAULT_CONFIG)
  })
})
