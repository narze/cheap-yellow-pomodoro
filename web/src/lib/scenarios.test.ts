import { describe, expect, it } from 'vitest'
import { loadScenarios } from '../../tests/scenarios'
import { DEFAULT_CONFIG, initialState, reduce } from './pomodoro'
import { buildView } from './view'

describe('shared scenarios (core + view)', () => {
  const all = loadScenarios()
  it('finds scenario files', () => {
    expect(all.length).toBeGreaterThan(0)
  })

  for (const { file, scenario } of all) {
    it(`${file}: ${scenario.name}`, () => {
      const config = scenario.config ?? DEFAULT_CONFIG
      let state = initialState()
      scenario.steps.forEach((step, i) => {
        state = reduce(state, 'TICK', step.at, config)
        if (step.event) state = reduce(state, step.event, step.at, config)
        const view = buildView(state, step.at, config)
        for (const [key, want] of Object.entries(step.expect ?? {})) {
          expect(view[key as keyof typeof view], `step ${i} at=${step.at} ${key}`).toBe(want)
        }
      })
    })
  }
})
