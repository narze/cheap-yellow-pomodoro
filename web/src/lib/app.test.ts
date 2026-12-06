import { describe, expect, it } from 'vitest'
import { appAction, appEvent, appView, initialApp } from './app'
import { DEFAULT_CONFIG } from './pomodoro'

describe('app model', () => {
  it('starts on the timer screen with the given config', () => {
    const app = initialApp(DEFAULT_CONFIG)
    expect(app.screen).toBe('timer')
    expect(app.config).toEqual(DEFAULT_CONFIG)
  })

  it('changes apply at once, before BACK', () => {
    let app = initialApp(DEFAULT_CONFIG)
    app = appAction(app, 'SETTINGS')
    app = appAction(app, 'FOCUS_INC')
    expect(app.config.focus).toBe(30 * 60)
  })

  it('timer events are ignored on the settings screen', () => {
    let app = initialApp(DEFAULT_CONFIG)
    app = appAction(app, 'SETTINGS')
    const after = appEvent(app, 'START', 0)
    expect(after.machine.phase).toBe('IDLE')
  })

  it('is pure: the input state is not mutated', () => {
    const app = initialApp(DEFAULT_CONFIG)
    const copy = structuredClone(app)
    appAction(app, 'SETTINGS')
    expect(app).toEqual(copy)
  })

  it('reports config minutes in the view', () => {
    const view = appView(initialApp(DEFAULT_CONFIG), 0)
    expect(view).toMatchObject({ focusMin: 25, shortMin: 5, longMin: 15, roundsTotal: 4, screen: 'timer' })
  })
})
