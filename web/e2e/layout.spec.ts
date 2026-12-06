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
