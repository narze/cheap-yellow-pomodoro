import { describe, expect, it } from 'vitest'
import { DEFAULT_CONFIG, initialState, reduce, type Config } from './pomodoro'

const cfg: Config = { ...DEFAULT_CONFIG, focus: 3, short: 1, long: 2, rounds: 2 }

describe('reduce', () => {
  it('starts IDLE and stopped', () => {
    expect(initialState()).toMatchObject({ phase: 'IDLE', running: false, round: 1 })
  })

  it('START twice does not restart the timer', () => {
    let s = reduce(initialState(), 'START', 0, cfg)
    s = reduce(s, 'START', 1000, cfg)
    expect(s.endsAt).toBe(3000)
  })

  it('PAUSE in IDLE is a no-op', () => {
    const s = initialState()
    expect(reduce(s, 'PAUSE', 5, cfg)).toEqual(s)
  })

  it('TICK in IDLE is a no-op', () => {
    const s = initialState()
    expect(reduce(s, 'TICK', 99999, cfg)).toEqual(s)
  })

  it('is pure: input state is not mutated', () => {
    const s = initialState()
    const copy = { ...s }
    reduce(s, 'START', 0, cfg)
    expect(s).toEqual(copy)
  })

  it('late tick carries the overshoot into the next phase', () => {
    let s = reduce(initialState(), 'START', 0, cfg)
    s = reduce(s, 'TICK', 3500, cfg)
    expect(s).toMatchObject({ phase: 'SHORT_BREAK', running: true, endsAt: 4000 })
  })
})

describe('focusDone', () => {
  it('survives RESET and the end of the long break', () => {
    let s = reduce(initialState(), 'START', 0, cfg)
    s = reduce(s, 'TICK', 3000, cfg)
    expect(s.focusDone).toBe(1)
    expect(reduce(s, 'RESET', 3100, cfg).focusDone).toBe(1)
    s = reduce(s, 'TICK', 3000 + 1000 + 3000 + 2000, cfg) // through round 2 and the long break
    expect(s).toMatchObject({ phase: 'IDLE', focusDone: 2 })
  })

  it('does not count a skipped focus phase', () => {
    let s = reduce(initialState(), 'START', 0, cfg)
    s = reduce(s, 'SKIP', 500, cfg)
    expect(s).toMatchObject({ phase: 'SHORT_BREAK', focusDone: 0 })
  })
})
