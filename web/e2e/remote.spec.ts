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
}

const idle: Status = {
  phase: 'IDLE', running: false, timeText: '25:00', label: 'READY', toggleLabel: 'START',
  round: 1, roundsTotal: 4, completed: 0, remainingMs: 1500000, totalMs: 1500000, pomodoros: 2, screen: 'timer',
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
