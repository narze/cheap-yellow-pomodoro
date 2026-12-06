import { expect, test } from '@playwright/test'
import layout from '../../shared/layout.json' with { type: 'json' }

test('screen is exactly 320x240 and buttons match shared layout', async ({ page }) => {
  await page.goto('/')
  const screen = page.getByTestId('screen')
  const box = await screen.boundingBox()
  expect(box).not.toBeNull()
  expect(box!.width).toBe(layout.screen.w)
  expect(box!.height).toBe(layout.screen.h)

  for (const [name, rect] of Object.entries(layout.buttons)) {
    const b = await page.getByTestId(name).boundingBox()
    expect(b, name).not.toBeNull()
    expect(b!.x - box!.x, `${name} x`).toBe(rect.x)
    expect(b!.y - box!.y, `${name} y`).toBe(rect.y)
    expect(b!.width, `${name} w`).toBe(rect.w)
    expect(b!.height, `${name} h`).toBe(rect.h)
  }
})

test('the widest time text fits inside the ring and is centered', async ({ page }) => {
  await page.goto('/?focus=5999')
  const screen = (await page.getByTestId('screen').boundingBox())!
  const time = (await page.getByTestId('time').boundingBox())!
  const inner = 2 * (layout.ring.r - layout.ring.stroke / 2)
  expect(time.width).toBeLessThanOrEqual(inner - 8)
  expect(time.x - screen.x + time.width / 2).toBeCloseTo(layout.ring.cx, 0)
  expect(time.y - screen.y + time.height / 2).toBeCloseTo(layout.ring.cy, 0)
})

type Rect = { x: number; y: number; w: number; h: number }

async function expectRect(page: import('@playwright/test').Page, id: string, want: Rect) {
  const screen = (await page.getByTestId('screen').boundingBox())!
  const b = await page.getByTestId(id).boundingBox()
  expect(b, id).not.toBeNull()
  expect({ x: b!.x - screen.x, y: b!.y - screen.y, w: b!.width, h: b!.height }, id).toEqual(want)
}

test('gear button matches the shared layout and shows only in IDLE', async ({ page }) => {
  await page.goto('/')
  await expectRect(page, 'settings', layout.gear)
  await page.getByTestId('toggle').click()
  await expect(page.getByTestId('settings')).toHaveCount(0)
})

test('settings screen buttons match the shared layout', async ({ page }) => {
  await page.goto('/')
  await page.getByTestId('settings').click()
  await expectRect(page, 'back', layout.back)
  for (const [key, pair] of Object.entries(layout.adjust)) {
    await expectRect(page, `${key}-minus`, pair.minus)
    await expectRect(page, `${key}-plus`, pair.plus)
  }
  await expectRect(page, 'auto-break', layout.auto.break)
  await expectRect(page, 'auto-focus', layout.auto.focus)
})

test('the auto start buttons show their state and no row overlaps the BACK button', async ({ page }) => {
  await page.goto('/')
  await page.getByTestId('settings').click()
  await expect(page.getByTestId('auto-break')).toHaveText('BREAK ON')
  await expect(page.getByTestId('auto-focus')).toHaveText('FOCUS ON')
  await page.getByTestId('auto-break').click()
  await expect(page.getByTestId('auto-break')).toHaveText('BREAK OFF')
  await expect(page.getByTestId('auto-focus')).toHaveText('FOCUS ON')
  const lowest = layout.auto.break.y + layout.auto.break.h
  expect(lowest).toBeLessThan(layout.back.y)
})

test('auto start settings are saved and survive a reload', async ({ page }) => {
  await page.goto('/')
  await page.getByTestId('settings').click()
  await page.getByTestId('auto-focus').click()
  await page.getByTestId('back').click()
  await page.reload()
  await page.getByTestId('settings').click()
  await expect(page.getByTestId('auto-focus')).toHaveText('FOCUS OFF')
  await expect(page.getByTestId('auto-break')).toHaveText('BREAK ON')
})

test('settings are saved and survive a reload', async ({ page }) => {
  await page.goto('/')
  await page.getByTestId('settings').click()
  await page.getByTestId('focus-plus').click()
  await page.getByTestId('rounds-minus').click()
  await page.getByTestId('back').click()
  await expect(page.getByTestId('time')).toHaveText('30:00')

  await page.reload()
  await expect(page.getByTestId('time')).toHaveText('30:00')
  await expect(page.getByTestId('screen')).toHaveAttribute('data-rounds-total', '3')
})
