import { describe, expect, it } from 'vitest'
import { formatTime } from './view'

describe('formatTime', () => {
  it.each([
    [0, '00:00'],
    [1, '00:01'],
    [999, '00:01'],
    [1000, '00:01'],
    [1001, '00:02'],
    [59_000, '00:59'],
    [60_000, '01:00'],
    [1_500_000, '25:00'],
    [1_499_750, '25:00'],
  ])('%i ms -> %s', (ms, text) => {
    expect(formatTime(ms)).toBe(text)
  })
})
