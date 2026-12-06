// Pure Pomodoro state machine. Mirrors firmware/lib/pomodoro_core.
// Behavior contract: shared/SPEC.md. Time is in ms; config is in seconds.

export type Phase = 'IDLE' | 'FOCUS' | 'SHORT_BREAK' | 'LONG_BREAK'
export type PomodoroEvent = 'START' | 'PAUSE' | 'RESET' | 'SKIP' | 'TICK'

export interface Config {
  focus: number
  short: number
  long: number
  rounds: number
  /** A break starts by itself when its focus phase ends. Otherwise it waits for START. */
  autoBreak: boolean
  /** The next focus starts by itself when a short break ends. Otherwise it waits for START. */
  autoFocus: boolean
}

export interface State {
  phase: Phase
  running: boolean
  round: number
  /** Valid while running. */
  endsAt: number
  /** Valid while paused. */
  remaining: number
  /** Focus phases that ended by themselves. Survives RESET and the end of the cycle. */
  focusDone: number
}

export const DEFAULT_CONFIG: Config = { focus: 1500, short: 300, long: 900, rounds: 4, autoBreak: true, autoFocus: true }

export function initialState(): State {
  return { phase: 'IDLE', running: false, round: 1, endsAt: 0, remaining: 0, focusDone: 0 }
}

// Back to IDLE and round 1, keeping the statistics counter.
function idle(state: State): State {
  return { ...initialState(), focusDone: state.focusDone }
}

/** Rounds finished so far. In IDLE `round` is the next round to play, so it is round - 1. */
export function completedRounds(state: State, config: Config): number {
  switch (state.phase) {
    case 'FOCUS':
      return state.round - 1
    case 'SHORT_BREAK':
      return state.round
    case 'LONG_BREAK':
      return config.rounds
    default:
      // A rounds setting lowered since the reset: the old rounds no longer fit, so the cycle starts over.
      return state.round > config.rounds ? 0 : state.round - 1
  }
}

// RESET: stop, but keep the finished rounds. A RESET that finds nothing to stop clears them.
function reset(state: State, config: Config): State {
  if (state.phase === 'IDLE') return idle(state)
  const done = completedRounds(state, config)
  return { ...idle(state), round: done >= config.rounds ? 1 : done + 1 }
}

export function phaseMs(phase: Phase, config: Config): number {
  switch (phase) {
    case 'SHORT_BREAK':
      return config.short * 1000
    case 'LONG_BREAK':
      return config.long * 1000
    default:
      return config.focus * 1000
  }
}

function nextPhase(state: State, config: Config): Pick<State, 'phase' | 'round'> {
  switch (state.phase) {
    case 'FOCUS':
      return { phase: state.round >= config.rounds ? 'LONG_BREAK' : 'SHORT_BREAK', round: state.round }
    case 'SHORT_BREAK':
      return { phase: 'FOCUS', round: state.round + 1 }
    default:
      return { phase: 'IDLE', round: 1 }
  }
}

function tick(state: State, now: number, config: Config): State {
  let s = state
  while (s.running && now >= s.endsAt) {
    const next = nextPhase(s, config)
    const focusDone = s.phase === 'FOCUS' ? s.focusDone + 1 : s.focusDone
    if (next.phase === 'IDLE') {
      s = idle(s)
      continue
    }
    const ms = phaseMs(next.phase, config)
    const auto = s.phase === 'FOCUS' ? config.autoBreak : config.autoFocus
    // Auto: carry the overshoot, no drift. Not auto: wait paused with the full duration.
    s = auto
      ? { ...s, ...next, focusDone, endsAt: s.endsAt + ms }
      : { ...s, ...next, focusDone, running: false, remaining: ms }
  }
  return s
}

function skip(state: State, now: number, config: Config): State {
  if (state.phase === 'IDLE') return state
  const next = nextPhase(state, config)
  if (next.phase === 'IDLE') return idle(state)
  const ms = phaseMs(next.phase, config)
  return state.running
    ? { ...state, ...next, endsAt: now + ms }
    : { ...state, ...next, remaining: ms }
}

export function reduce(state: State, event: PomodoroEvent, now: number, config: Config): State {
  const s = tick(state, now, config)
  switch (event) {
    case 'TICK':
      return s
    case 'START':
      if (s.phase === 'IDLE') {
        return {
          phase: 'FOCUS',
          running: true,
          round: completedRounds(s, config) + 1,
          endsAt: now + phaseMs('FOCUS', config),
          remaining: 0,
          focusDone: s.focusDone,
        }
      }
      return s.running ? s : { ...s, running: true, endsAt: now + s.remaining }
    case 'PAUSE':
      return s.running ? { ...s, running: false, remaining: s.endsAt - now } : s
    case 'RESET':
      return reset(s, config)
    case 'SKIP':
      return skip(s, now, config)
  }
}
