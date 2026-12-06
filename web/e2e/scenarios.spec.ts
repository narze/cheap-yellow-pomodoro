import { expect, test, type Page } from '@playwright/test'
import { loadScenarios, type Expect } from '../tests/scenarios'

// Runs every shared scenario through the real UI with a fake clock.
// The firmware runs the same files (firmware/test/test_e2e).

const T0 = 1_700_000_000_000

function query(config?: { focus: number; short: number; long: number; rounds: number }): string {
  if (!config) return ''
  return `?focus=${config.focus}&short=${config.short}&long=${config.long}&rounds=${config.rounds}`
}

async function readView(page: Page) {
  const screen = page.getByTestId('screen')
  return {
    phase: await screen.getAttribute('data-phase'),
    running: (await screen.getAttribute('data-running')) === 'true',
    round: Number(await screen.getAttribute('data-round')),
    completed: Number(await screen.getAttribute('data-completed')),
    remainingMs: Number(await screen.getAttribute('data-remaining-ms')),
    totalMs: Number(await screen.getAttribute('data-total-ms')),
    led: await screen.getAttribute('data-led'),
    timeText: await page.getByTestId('time').innerText(),
    label: await page.getByTestId('label').innerText(),
    toggleLabel: await page.getByTestId('toggle').innerText(),
  }
}

for (const { file, scenario } of loadScenarios()) {
  test(`${file}: ${scenario.name}`, async ({ page }) => {
    await page.clock.install({ time: T0 })
    await page.goto(`/${query(scenario.config)}`)
    await page.clock.pauseAt(T0 + 1000)
    const base = T0 + 1000
    let now = 0

    for (const [i, step] of scenario.steps.entries()) {
      await page.clock.runFor(step.at - now)
      now = step.at

      if (step.event) {
        const toggle = (await page.getByTestId('toggle').innerText()).trim()
        switch (step.event) {
          case 'START':
            expect(['START', 'RESUME'], `step ${i}: toggle label`).toContain(toggle)
            await page.getByTestId('toggle').click()
            break
          case 'PAUSE':
            expect(toggle, `step ${i}: toggle label`).toBe('PAUSE')
            await page.getByTestId('toggle').click()
            break
          case 'RESET':
            await page.getByTestId('reset').click()
            break
          case 'SKIP':
            await page.getByTestId('skip').click()
            break
        }
      }

      const view = await readView(page)
      for (const [key, want] of Object.entries(step.expect ?? {}) as [keyof Expect, unknown][]) {
        expect(view[key], `step ${i} at=${step.at} ${key}`).toEqual(want)
      }
    }
    expect(base).toBeGreaterThan(T0)
  })
}
