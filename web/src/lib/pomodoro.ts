// Pure Pomodoro state machine. Mirrors firmware/lib/pomodoro_core.
// Behavior contract: shared/SPEC.md. Time is in ms; config is in seconds.

export type Phase = 'IDLE' | 'FOCUS' | 'SHORT_BREAK' | 'LONG_BREAK'
export type PomodoroEvent = 'START' | 'PAUSE' | 'RESET' | 'SKIP' | 'TICK'

export interface Config {
  focus: number
  short: number
  long: number
  rounds: number
}

export interface State {
  phase: Phase
  running: boolean
  round: number
  /** Valid while running. */
  endsAt: number
  /** Valid while paused. */
  remaining: number
}

export const DEFAULT_CONFIG: Config = { focus: 1500, short: 300, long: 900, rounds: 4 }

export function initialState(): State {
  return { phase: 'IDLE', running: false, round: 1, endsAt: 0, remaining: 0 }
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
    s =
      next.phase === 'IDLE'
        ? initialState()
        : { ...s, ...next, endsAt: s.endsAt + phaseMs(next.phase, config) }
  }
  return s
}

function skip(state: State, now: number, config: Config): State {
  if (state.phase === 'IDLE') return state
  const next = nextPhase(state, config)
  if (next.phase === 'IDLE') return initialState()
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
        return { phase: 'FOCUS', running: true, round: 1, endsAt: now + phaseMs('FOCUS', config), remaining: 0 }
      }
      return s.running ? s : { ...s, running: true, endsAt: now + s.remaining }
    case 'PAUSE':
      return s.running ? { ...s, running: false, remaining: s.endsAt - now } : s
    case 'RESET':
      return initialState()
    case 'SKIP':
      return skip(s, now, config)
  }
}
