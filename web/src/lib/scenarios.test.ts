import { describe, expect, it } from 'vitest'
import { loadScenarios } from '../../tests/scenarios'
import { appAction, appEvent, appView, initialApp, type Action } from './app'
import { DEFAULT_CONFIG } from './pomodoro'

describe('shared scenarios (app model + view)', () => {
  const all = loadScenarios()
  it('finds scenario files', () => {
    expect(all.length).toBeGreaterThan(0)
  })

  for (const { file, scenario } of all) {
    it(`${file}: ${scenario.name}`, () => {
      let app = initialApp({ ...DEFAULT_CONFIG, ...scenario.config })
      scenario.steps.forEach((step, i) => {
        app = appEvent(app, 'TICK', step.at)
        if (step.event) app = appEvent(app, step.event, step.at)
        if (step.action) app = appAction(app, step.action as Action)
        const view = appView(app, step.at)
        for (const [key, want] of Object.entries(step.expect ?? {})) {
          expect(view[key as keyof typeof view], `step ${i} at=${step.at} ${key}`).toBe(want)
        }
      })
    })
  }
})
