import { expect, test, type Page } from '@playwright/test'
import { loadScenarios, type Expect, type Scenario } from '../tests/scenarios'

// Runs every shared scenario through the real UI with a fake clock.
// The firmware runs the same files (firmware/test/test_e2e).

const T0 = 1_700_000_000_000

function query(config?: Scenario['config']): string {
  if (!config) return ''
  const auto = (name: string, v?: boolean) => (v === undefined ? '' : `&${name}=${v ? 1 : 0}`)
  return `?focus=${config.focus}&short=${config.short}&long=${config.long}&rounds=${config.rounds}` +
    auto('autoBreak', config.autoBreak) + auto('autoFocus', config.autoFocus)
}

const TEXT_IDS: Record<string, string> = { timeText: 'time', label: 'label', toggleLabel: 'toggle' }

const ACTION_IDS: Record<string, string> = {
  SETTINGS: 'settings',
  BACK: 'back',
  FOCUS_INC: 'focus-plus',
  FOCUS_DEC: 'focus-minus',
  SHORT_INC: 'short-plus',
  SHORT_DEC: 'short-minus',
  LONG_INC: 'long-plus',
  LONG_DEC: 'long-minus',
  ROUNDS_INC: 'rounds-plus',
  ROUNDS_DEC: 'rounds-minus',
  AUTO_BREAK_TOGGLE: 'auto-break',
  AUTO_FOCUS_TOGGLE: 'auto-focus',
}

// Reads one view field from the DOM. Text fields only exist on the timer screen.
async function readField(page: Page, key: keyof Expect): Promise<unknown> {
  const screen = page.getByTestId('screen')
  const attr = async (name: string) => screen.getAttribute(name)
  switch (key) {
    case 'phase': return attr('data-phase')
    case 'running': return (await attr('data-running')) === 'true'
    case 'round': return Number(await attr('data-round'))
    case 'completed': return Number(await attr('data-completed'))
    case 'remainingMs': return Number(await attr('data-remaining-ms'))
    case 'totalMs': return Number(await attr('data-total-ms'))
    case 'led': return attr('data-led')
    case 'screen': return attr('data-screen')
    case 'focusMin': return Number(await attr('data-focus-min'))
    case 'shortMin': return Number(await attr('data-short-min'))
    case 'longMin': return Number(await attr('data-long-min'))
    case 'roundsTotal': return Number(await attr('data-rounds-total'))
    case 'pomodoros': return Number(await attr('data-pomodoros'))
    case 'autoBreak': return (await attr('data-auto-break')) === 'true'
    case 'autoFocus': return (await attr('data-auto-focus')) === 'true'
    default: return (await page.getByTestId(TEXT_IDS[key]).innerText()).trim()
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

      if (step.action) {
        const id = ACTION_IDS[step.action]
        expect(id, `step ${i}: unknown action ${step.action}`).toBeDefined()
        // Some actions are no-ops by design (e.g. the gear is hidden while the timer runs).
        const target = page.getByTestId(id)
        if ((await target.count()) > 0) await target.click()
      }

      for (const [key, want] of Object.entries(step.expect ?? {}) as [keyof Expect, unknown][]) {
        expect(await readField(page, key), `step ${i} at=${step.at} ${key}`).toEqual(want)
      }
    }
    expect(base).toBeGreaterThan(T0)
  })
}
