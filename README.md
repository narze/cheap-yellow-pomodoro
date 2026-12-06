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

## Flash the board

```sh
~/.local/share/mise/installs/pipx-platformio/*/platformio/bin/python -m pip install intelhex   # once, esptool needs it
mise exec -- pio run -e cyd -t upload --upload-port /dev/cu.usbserial-10
mise exec -- pio device monitor -e cyd --port /dev/cu.usbserial-10      # serial log: taps, phase changes
```

The `cyd` environment in `firmware/platformio.ini` holds the pin map and the panel driver.
If the screen is white or has wrong colors, try `-DTFT_INVERSION_ON`, or `-DST7789_DRIVER` instead of `-DILI9341_2_DRIVER`.
If taps land in the wrong place, change `kRawXMin/kRawXMax/kRawYMin/kRawYMax` in `firmware/src/main.cpp`.

## Phase 2 features

- Settings screen (SET button, only in IDLE): focus, short break, long break, rounds, and two switches: BREAK (a break starts by itself after focus) and FOCUS (the next focus starts by itself after a short break). When a switch is off, the next phase waits with its full time and a START button, and the screen wakes up. Saved on BACK (browser `localStorage` on the web, flash `Preferences` on the board).
- Backlight follows the room light (LDR on pin 34), dims after 30 s without a touch, and turns off after 2 minutes if the timer is not running. A touch that wakes a dark screen does not press a button.
- No tap sound: this board has no speaker.

If the backlight level looks wrong, read the `ldr=` lines in the serial log and set `LDR_BRIGHT_RAW` and `LDR_DARK_RAW` in `firmware/src/main.cpp`.

## Daily statistics (firmware only)

- STATS button (top left, only in IDLE) opens the stats screen: pomodoros done today and a bar chart of the last 7 days. A pomodoro is a focus phase that ends by itself. SKIP and RESET do not count.
- The 7 days are saved in flash (`Preferences` key `stats`) and survive a power cycle.
- The board has no clock, so it reads the date from NTP over Wi-Fi at boot and every 12 hours (Wi-Fi is off the rest of the time). Copy `firmware/src/secrets.h.example` to `firmware/src/secrets.h` and set your 2.4 GHz network. Time zone is UTC+7 (`kTimezoneSeconds` in `main.cpp`).
- In READY the local time (HH:MM) shows small inside the ring, under the countdown. It is hidden while a phase runs and until the clock is set.
- Without `secrets.h` or without a network, the screen shows one "TOTAL (NO CLOCK)" count with no days.

## Timer survives a power cut (firmware only)

- The running timer is saved in flash (`Preferences` key `timer`) on every start, pause, reset, skip and phase change. A running phase is stored as a real end time, so it needs the clock (`secrets.h` with Wi-Fi) to continue after boot. Paused and READY timers come back without a clock.
- After boot the board waits for NTP (up to 5 minutes), then continues. A phase that ended while the power was off moves on as if the board had been on: auto start settings apply and finished focus phases count in the stats. A timer off for more than 24 hours, or one with no clock, starts in READY.
- Without Wi-Fi a running timer is saved as paused with the time left.
- Core logic is in `lib/pomodoro_core/timersave.*` and `App::snapshot` / `App::restore` (native tests).

## Phone remote (firmware only, opt-in)

- Add `#define REMOTE_TOKEN "<long random string>"` to `firmware/src/secrets.h` and flash. The board then serves a control page at `http://pomodoro.local/?k=<token>` (or its IP, printed in the serial log). Open it on a phone on the same Wi-Fi and bookmark it.
- The page copies the board screen: ring, round dots, the idle clock, and RESET, START/PAUSE and SKIP buttons. In READY a STATS button opens the same stats screen as the board (count and Sunday-first bars) with BACK. It polls once a second. Opening stats on the phone does not change the board's screen.
- API: `GET /api/status?k=T` returns JSON. `POST /api/cmd?k=T&c=start|pause|reset|skip` runs a command (same rules as the touch buttons). A wrong or missing token gets 403.
- The token is a shared secret over plain HTTP on your LAN. Do not forward the port to the internet.
- Cost: Wi-Fi stays on all the time, so the board draws more power (plan on less battery runtime). In this mode the clock comes from continuous SNTP, not the boot sync.
- Core logic is in `lib/pomodoro_core/remote.*` (native tests). The page is `firmware/src/remote_page.h`, and `web/e2e/remote.spec.ts` runs it in Chromium against a fake board.

## Not covered by tests

The display driver, the touch calibration and the RGB LED pins. Only a person with the board can check these.
`firmware/src/` is a thin shell: it feeds `App::onTouch` and `App::tick` with `millis()`, and draws `App::view()`.
