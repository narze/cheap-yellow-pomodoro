import { expect, test, type Page } from '@playwright/test'
import { readFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'

// The remote page is a C++ raw string in the firmware. Run exactly that text here.
const header = readFileSync(fileURLToPath(new URL('../../firmware/src/remote_page.h', import.meta.url)), 'utf8')
const html = header.split('R"HTML(')[1].split(')HTML"')[0]

type Status = {
  phase: string
  running: boolean
  timeText: string
  label: string
  toggleLabel: string
  round: number
  roundsTotal: number
  completed: number
  remainingMs: number
  totalMs: number
  pomodoros: number
  screen: string
  clock: string
  hasDate: boolean
  today: number
  total: number
  week: number[]
  todayColumn: number
}

const idle: Status = {
  phase: 'IDLE', running: false, timeText: '25:00', label: 'READY', toggleLabel: 'START',
  round: 1, roundsTotal: 4, completed: 0, remainingMs: 1500000, totalMs: 1500000, pomodoros: 2, screen: 'timer',
  clock: '19:05', hasDate: true, today: 2, total: 9, week: [0, 3, 1, 2, 0, 0, 3], todayColumn: 3,
}

// Fake board: serves the page, a status that follows the commands, and records every command it gets.
async function fakeBoard(page: Page, calls: string[], status: { current: Status }) {
  await page.route('http://board.test/**', async (route) => {
    const url = new URL(route.request().url())
    if (url.pathname === '/') return route.fulfill({ contentType: 'text/html', body: html })
    if (url.pathname === '/api/status') return route.fulfill({ contentType: 'application/json', body: JSON.stringify(status.current) })
    if (url.pathname === '/api/cmd') {
      expect(route.request().method()).toBe('POST')
      const c = url.searchParams.get('c')!
      calls.push(`${c} k=${url.searchParams.get('k')}`)
      if (c === 'start') status.current = { ...status.current, phase: 'FOCUS', running: true, label: 'FOCUS', toggleLabel: 'PAUSE', timeText: '24:59', remainingMs: 1499000 }
      if (c === 'pause') status.current = { ...status.current, running: false, toggleLabel: 'RESUME' }
      return route.fulfill({ contentType: 'application/json', body: '{"ok":true}' })
    }
    return route.fulfill({ status: 404, body: '' })
  })
}

test('shows the timer and sends start then pause with the token', async ({ page }) => {
  const calls: string[] = []
  const status = { current: idle }
  await fakeBoard(page, calls, status)
  await page.goto('http://board.test/?k=abc123')

  await expect(page.getByTestId('label')).toHaveText('READY')
  await expect(page.getByTestId('time')).toHaveText('25:00')
  await expect(page.getByTestId('meta')).toHaveText('Round 1 of 4 · 2 done')
  await expect(page.getByTestId('toggle')).toHaveText('START')

  await page.getByTestId('toggle').click()
  await expect(page.getByTestId('label')).toHaveText('FOCUS')
  await expect(page.getByTestId('time')).toHaveText('24:59')
  await expect(page.getByTestId('toggle')).toHaveText('PAUSE')

  await page.getByTestId('toggle').click()
  await expect(page.getByTestId('toggle')).toHaveText('RESUME')
  expect(calls).toEqual(['start k=abc123', 'pause k=abc123'])
})

test('reset and skip send their commands', async ({ page }) => {
  const calls: string[] = []
  await fakeBoard(page, calls, { current: idle })
  await page.goto('http://board.test/?k=t')
  await page.getByTestId('skip').click()
  await page.getByTestId('reset').click()
  await expect.poll(() => calls).toEqual(['skip k=t', 'reset k=t'])
})

test('says so when the board cannot be reached', async ({ page }) => {
  await page.route('http://board.test/**', (route) => {
    const url = new URL(route.request().url())
    if (url.pathname === '/') return route.fulfill({ contentType: 'text/html', body: html })
    return route.fulfill({ status: 403, body: 'no' })
  })
  await page.goto('http://board.test/?k=wrong')
  await expect(page.getByTestId('offline')).toHaveText('Cannot reach the timer')
})

test('the layout fits a phone without sideways scrolling', async ({ page }) => {
  await page.setViewportSize({ width: 360, height: 640 })
  await fakeBoard(page, [], { current: idle })
  await page.goto('http://board.test/?k=t')
  await expect(page.getByTestId('time')).toHaveText('25:00')
  const overflow = await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth)
  expect(overflow).toBe(0)
})

test('copies the board screen: ring, round dots and phase colors', async ({ page }) => {
  const status = {
    current: {
      ...idle, phase: 'FOCUS', running: true, label: 'FOCUS', toggleLabel: 'PAUSE', timeText: '12:30',
      remainingMs: 750000, totalMs: 1500000, round: 3, completed: 2,
    } as Status,
  }
  await fakeBoard(page, [], status)
  await page.goto('http://board.test/?k=t')
  await expect(page.getByTestId('time')).toHaveText('12:30')

  // Half of the ring is left: the dash is half of the circumference (2 * pi * 62).
  const dash = await page.getByTestId('ring').getAttribute('stroke-dasharray')
  expect(parseFloat(dash!.split(' ')[0])).toBeCloseTo(Math.PI * 62, 0)

  // 4 dots, the first 2 filled (completed rounds).
  await expect(page.locator('[data-testid="dots"] circle')).toHaveCount(4)
  await expect(page.locator('[data-testid="dots"] circle.done')).toHaveCount(2)

  // Focus is orange, like the board (255, 90, 54). The label uses the accent color.
  const labelColor = await page.getByTestId('label').evaluate((el) => getComputedStyle(el).fill)
  expect(labelColor).toBe('rgb(255, 90, 54)')

  status.current = { ...status.current, phase: 'SHORT_BREAK', label: 'SHORT BREAK', timeText: '05:00', remainingMs: 300000, totalMs: 300000 }
  await expect(page.getByTestId('label')).toHaveText('SHORT BREAK')
  expect(await page.getByTestId('label').evaluate((el) => getComputedStyle(el).fill)).toBe('rgb(46, 204, 113)')
})

test('the buttons use the board geometry from shared/layout.json', async ({ page }) => {
  const layout = JSON.parse(readFileSync(fileURLToPath(new URL('../../shared/layout.json', import.meta.url)), 'utf8'))
  await fakeBoard(page, [], { current: idle })
  await page.goto('http://board.test/?k=t')
  for (const name of ['reset', 'toggle', 'skip'] as const) {
    const rect = page.getByTestId(name).locator('rect')
    const want = layout.buttons[name]
    expect([name, Number(await rect.getAttribute('x')), Number(await rect.getAttribute('y')), Number(await rect.getAttribute('width')), Number(await rect.getAttribute('height'))])
      .toEqual([name, want.x, want.y, want.w, want.h])
  }
})

test('shows the idle clock inside the ring, and hides it while a phase runs', async ({ page }) => {
  const status = { current: idle }
  await fakeBoard(page, [], status)
  await page.goto('http://board.test/?k=t')
  await expect(page.getByTestId('clock')).toHaveText('19:05')
  status.current = { ...idle, phase: 'FOCUS', running: true, label: 'FOCUS', toggleLabel: 'PAUSE', clock: '' }
  await expect(page.getByTestId('label')).toHaveText('FOCUS')
  await expect(page.getByTestId('clock')).toHaveText('')
})

test('the STATS button is only there in READY and opens the stats screen with BACK', async ({ page }) => {
  const status = { current: idle }
  await fakeBoard(page, [], status)
  await page.goto('http://board.test/?k=t')
  await expect(page.getByTestId('stats')).toBeVisible()

  await page.getByTestId('stats').click()
  await expect(page.getByTestId('stats-title')).toHaveText('TODAY')
  await expect(page.getByTestId('stats-count')).toHaveText('2')
  await expect(page.getByTestId('stats-unit')).toHaveText('pomodoros')
  await expect(page.getByTestId('time')).toBeHidden()

  // Bars: Sunday first. Height scales to the biggest count (3) with 50 px max, like the board.
  const bars = page.locator('[data-testid="stats-bars"] rect')
  await expect(bars).toHaveCount(7)
  const heights = await bars.evaluateAll((els) => els.map((e) => Number(e.getAttribute('height'))))
  expect(heights).toEqual([0, 50, 16, 33, 0, 0, 50])
  const letters = await page.locator('[data-testid="stats-days"] text').allTextContents()
  expect(letters).toEqual(['S', 'M', 'T', 'W', 'T', 'F', 'S'])
  // Today (Wednesday, column 3) is orange, the others are grey.
  const fills = await bars.evaluateAll((els) => els.map((e) => getComputedStyle(e).fill))
  expect(fills[3]).toBe('rgb(255, 90, 54)')
  expect(fills[1]).not.toBe('rgb(255, 90, 54)')

  await page.getByTestId('back').click()
  await expect(page.getByTestId('time')).toBeVisible()
  await expect(page.getByTestId('stats-title')).toBeHidden()
})

test('the stats screen shows one total when the board has no date', async ({ page }) => {
  await fakeBoard(page, [], { current: { ...idle, hasDate: false, today: 0, total: 4, week: [0, 0, 0, 0, 0, 0, 0] } })
  await page.goto('http://board.test/?k=t')
  await page.getByTestId('stats').click()
  await expect(page.getByTestId('stats-title')).toHaveText('TOTAL (NO CLOCK)')
  await expect(page.getByTestId('stats-count')).toHaveText('4')
  await expect(page.locator('[data-testid="stats-bars"] rect')).toHaveCount(0)
})

test('no STATS button while a phase runs', async ({ page }) => {
  await fakeBoard(page, [], { current: { ...idle, phase: 'FOCUS', running: true, label: 'FOCUS', toggleLabel: 'PAUSE', clock: '' } })
  await page.goto('http://board.test/?k=t')
  await expect(page.getByTestId('label')).toHaveText('FOCUS')
  await expect(page.getByTestId('stats')).toBeHidden()
})

test('STATS and BACK use the board geometry from shared/layout.json', async ({ page }) => {
  const layout = JSON.parse(readFileSync(fileURLToPath(new URL('../../shared/layout.json', import.meta.url)), 'utf8'))
  await fakeBoard(page, [], { current: idle })
  await page.goto('http://board.test/?k=t')
  const rectOf = async (id: string) => {
    const r = page.getByTestId(id).locator('rect')
    return { x: Number(await r.getAttribute('x')), y: Number(await r.getAttribute('y')), w: Number(await r.getAttribute('width')), h: Number(await r.getAttribute('height')) }
  }
  expect(await rectOf('stats')).toEqual(layout.stats)
  await page.getByTestId('stats').click()
  expect(await rectOf('back')).toEqual(layout.back)
})
