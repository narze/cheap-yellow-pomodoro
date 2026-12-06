// Derives what the screen shows from the state. Mirrors firmware/lib/pomodoro_core/view.
import { completedRounds, phaseMs, type Config, type Phase, type State } from './pomodoro'

export interface View {
  phase: Phase
  running: boolean
  round: number
  completed: number
  remainingMs: number
  totalMs: number
  timeText: string
  label: string
  toggleLabel: 'START' | 'PAUSE' | 'RESUME'
  led: 'off' | 'red' | 'green'
  pomodoros: number
}

const LABELS: Record<Phase, string> = {
  IDLE: 'READY',
  FOCUS: 'FOCUS',
  SHORT_BREAK: 'SHORT BREAK',
  LONG_BREAK: 'LONG BREAK',
}

export function formatTime(ms: number): string {
  const total = Math.ceil(Math.max(0, ms) / 1000)
  const mm = String(Math.floor(total / 60)).padStart(2, '0')
  const ss = String(total % 60).padStart(2, '0')
  return `${mm}:${ss}`
}

// A paused phase that has not started yet (full duration left) says START, one that was paused says RESUME.
function toggleLabel(state: State, totalMs: number): View['toggleLabel'] {
  if (state.running) return 'PAUSE'
  return state.phase === 'IDLE' || state.remaining === totalMs ? 'START' : 'RESUME'
}

export function buildView(state: State, now: number, config: Config): View {
  const totalMs = phaseMs(state.phase, config)
  const remainingMs =
    state.phase === 'IDLE' ? totalMs : state.running ? state.endsAt - now : state.remaining
  return {
    phase: state.phase,
    running: state.running,
    round: state.round,
    completed: completedRounds(state, config),
    remainingMs,
    totalMs,
    timeText: formatTime(remainingMs),
    label: LABELS[state.phase],
    toggleLabel: toggleLabel(state, totalMs),
    pomodoros: state.focusDone,
    led: state.phase === 'IDLE' ? 'off' : state.phase === 'FOCUS' ? 'red' : 'green',
  }
}
