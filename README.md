# CYD Pomodoro

Pomodoro timer for the Cheap Yellow Display (ESP32-2432S028R). See `CYD-Pomodoro-HANDOFF.md` for the hardware plan.

- `web/` - Svelte 5 PoC of the logic and the 320x240 UI.
- `firmware/` - C++ core (no Arduino dependency), the app layer, and native tests.
- `shared/` - `SPEC.md` (behavior contract), `layout.json` (screen geometry), `scenarios/*.json` (test scenarios).

## Test

```sh
mise install
(cd web && pnpm install && pnpm exec playwright install chromium)
mise run test        # web (unit + Playwright E2E) and firmware (native + touch E2E)
mise run dev         # open the PoC
```

## How E2E works on both sides

Every file in `shared/scenarios/` runs four times:

| Where | Layer | Input |
|-------|-------|-------|
| `web/src/lib/scenarios.test.ts` | core + view | events |
| `web/e2e/scenarios.spec.ts` | real UI in Chromium, fake clock | button clicks |
| `firmware/test/test_scenarios` | core + view | events |
| `firmware/test/test_e2e` | app layer | touch taps at pixel coordinates |

A behavior change goes in `shared/SPEC.md` and a scenario first. Then both sides must pass.

## Not covered yet

Real hardware: the display driver, XPT2046 touch, RGB LED pins and the `esp32dev` build (Phase 0 and 1 in the handoff). The firmware shell must only feed `App::onTouch` and `App::tick` with `millis()`, and draw `App::view()`.
