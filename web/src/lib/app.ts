// App model: which screen is shown, the config, and the timer state machine.
// Mirrors firmware/lib/pomodoro_core/app. Behavior contract: shared/SPEC.md.
import { reduce, initialState, type Config, type PomodoroEvent, type State } from './pomodoro'
import { buildView, type View } from './view'

export type Screen = 'timer' | 'settings'

export type Action =
  | 'SETTINGS'
  | 'BACK'
  | 'FOCUS_INC'
  | 'FOCUS_DEC'
  | 'SHORT_INC'
  | 'SHORT_DEC'
  | 'LONG_INC'
  | 'LONG_DEC'
  | 'ROUNDS_INC'
  | 'ROUNDS_DEC'
  | 'AUTO_BREAK_TOGGLE'
  | 'AUTO_FOCUS_TOGGLE'

export interface AppState {
  screen: Screen
  config: Config
  machine: State
}

export type AppView = View & {
  screen: Screen
  focusMin: number
  shortMin: number
  longMin: number
  roundsTotal: number
  autoBreak: boolean
  autoFocus: boolean
}

export function initialApp(config: Config): AppState {
  return { screen: 'timer', config, machine: initialState() }
}

export function appEvent(app: AppState, event: PomodoroEvent, now: number): AppState {
  if (app.screen !== 'timer') return app
  return { ...app, machine: reduce(app.machine, event, now, app.config) }
}

const clamp = (v: number, min: number, max: number) => Math.min(max, Math.max(min, v))

// Minutes for focus, short and long. The config stores seconds.
function adjusted(config: Config, action: Action): Config {
  switch (action) {
    case 'FOCUS_INC':
    case 'FOCUS_DEC': {
      const step = action === 'FOCUS_INC' ? 5 : -5
      return { ...config, focus: clamp(config.focus / 60 + step, 5, 90) * 60 }
    }
    case 'SHORT_INC':
    case 'SHORT_DEC': {
      const step = action === 'SHORT_INC' ? 1 : -1
      return { ...config, short: clamp(config.short / 60 + step, 1, 30) * 60 }
    }
    case 'LONG_INC':
    case 'LONG_DEC': {
      const step = action === 'LONG_INC' ? 5 : -5
      return { ...config, long: clamp(config.long / 60 + step, 5, 60) * 60 }
    }
    case 'ROUNDS_INC':
    case 'ROUNDS_DEC': {
      const step = action === 'ROUNDS_INC' ? 1 : -1
      return { ...config, rounds: clamp(config.rounds + step, 1, 8) }
    }
    case 'AUTO_BREAK_TOGGLE':
      return { ...config, autoBreak: !config.autoBreak }
    case 'AUTO_FOCUS_TOGGLE':
      return { ...config, autoFocus: !config.autoFocus }
    default:
      return config
  }
}

export function appAction(app: AppState, action: Action): AppState {
  switch (action) {
    case 'SETTINGS':
      return app.screen === 'timer' && app.machine.phase === 'IDLE' ? { ...app, screen: 'settings' } : app
    case 'BACK':
      return app.screen === 'settings' ? { ...app, screen: 'timer' } : app
    default:
      return app.screen === 'settings' ? { ...app, config: adjusted(app.config, action) } : app
  }
}

export function appView(app: AppState, now: number): AppView {
  return {
    ...buildView(app.machine, now, app.config),
    screen: app.screen,
    focusMin: Math.round(app.config.focus / 60),
    shortMin: Math.round(app.config.short / 60),
    longMin: Math.round(app.config.long / 60),
    roundsTotal: app.config.rounds,
    autoBreak: app.config.autoBreak,
    autoFocus: app.config.autoFocus,
  }
}
