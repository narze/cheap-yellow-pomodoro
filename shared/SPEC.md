# Pomodoro behavior contract

This file is the single source of truth for the web PoC (`web/`) and the firmware (`firmware/`).
Both sides run the same scenario files in `shared/scenarios/`. If a scenario fails on one side only, that side has a bug.

## Config (seconds)

`focus` (default 1500), `short` (default 300), `long` (default 900), `rounds` (default 4),
`autoBreak` (default true), `autoFocus` (default true).

## State

`phase` (`IDLE`, `FOCUS`, `SHORT_BREAK`, `LONG_BREAK`), `running`, `round` (1..rounds),
`endsAt` (only while running), `remaining` (only while paused).

## Events

| Event   | Behavior |
|---------|----------|
| `START` | `IDLE`: go to `FOCUS`, running, at the round that `IDLE` holds (round 1 unless rounds were kept by `RESET`; see below). Paused: resume (`endsAt = now + remaining`). Running: no-op. |
| `PAUSE` | Running: store `remaining`, stop. Otherwise no-op. |
| `RESET` | Stop and go to `IDLE`. The finished rounds stay: `IDLE` keeps `round = completed + 1`, so the next `START` goes on with the next round (the dots stay filled). `RESET` in `IDLE` clears them (round 1). After a long break the cycle is over, so `RESET` there gives round 1. If `rounds` was lowered below the kept round, the cycle starts over at round 1. |
| `SKIP`  | `IDLE`: no-op. Otherwise end the current phase now and enter the next phase. The running flag does not change. A paused phase stays paused with its full duration. |
| `TICK`  | While running and `now >= endsAt`, enter the next phase. The next `endsAt` is the old `endsAt` plus the new duration (no drift, a late tick loses no time). Repeat while still expired. If the new phase is not allowed to start by itself (see Auto start), it enters paused with its full duration and waits for `START`. |

Every event first applies `TICK(now)`.

## Phase transitions

- `FOCUS` -> `LONG_BREAK` if `round == rounds`, else `SHORT_BREAK`.
- `SHORT_BREAK` -> `FOCUS`, `round + 1`.
- `LONG_BREAK` -> `IDLE`, round 1, stopped.
- A skipped `FOCUS` counts as a completed round.

## Auto start

- `autoBreak`: when a `FOCUS` phase ends by itself, the break (short or long) starts at once. If false, the break waits paused with its full duration until `START`.
- `autoFocus`: when a `SHORT_BREAK` ends by itself, the next `FOCUS` starts at once. If false, it waits paused with its full duration until `START`.
- The end of a `LONG_BREAK` always goes to `IDLE`. `SKIP` keeps the running flag as before and ignores these settings.
- A pomodoro still counts when its `FOCUS` ends by itself, even if the break waits.

## View

| Field          | Rule |
|----------------|------|
| `remainingMs`  | `IDLE`: focus duration. Running: `endsAt - now`. Paused: `remaining`. |
| `totalMs`      | Duration of the current phase (focus duration in `IDLE`). |
| `timeText`     | `MM:SS` of `ceil(remainingMs / 1000)` seconds. |
| `label`        | `READY`, `FOCUS`, `SHORT BREAK`, `LONG BREAK`. |
| `completed`    | `IDLE`: round - 1 (0 when round is above `rounds`). `FOCUS`: round - 1. `SHORT_BREAK`: round. `LONG_BREAK`: rounds. |
| `toggleLabel`  | Running: `PAUSE`. `IDLE`: `START`. Paused with the full duration left (a phase that waits for `START`): `START`. Paused with less left: `RESUME`. |
| `led`          | `IDLE`: `off`. `FOCUS`: `red`. Breaks: `green`. |
| `pomodoros`    | Number of `FOCUS` phases that ended by themselves (timer expiry) since the app started. `SKIP` and `RESET` do not count, and `RESET` does not clear it. |

The toggle button sends `START` when its label is `START` or `RESUME`, and `PAUSE` when its label is `PAUSE`.

## Settings screen

The app has two screens: `timer` and `settings`. The app starts on `timer`.

| Action | Behavior |
|--------|----------|
| `SETTINGS` (gear button) | Only on `timer` and only in phase `IDLE`: open `settings`. Otherwise no-op. The gear is only visible in `IDLE`. |
| `BACK` | On `settings`: go to `timer` and save the config. Otherwise no-op. |
| `FOCUS_INC` / `FOCUS_DEC` | On `settings` only. Focus minutes +5 / -5, range 5 to 90. |
| `SHORT_INC` / `SHORT_DEC` | Short break minutes +1 / -1, range 1 to 30. |
| `LONG_INC` / `LONG_DEC` | Long break minutes +5 / -5, range 5 to 60. |
| `ROUNDS_INC` / `ROUNDS_DEC` | Rounds +1 / -1, range 1 to 8. |
| `AUTO_BREAK_TOGGLE` / `AUTO_FOCUS_TOGGLE` | Switch `autoBreak` / `autoFocus` on or off. On `settings` only. |

A value stops at its limit (no error, no wrap). Timer events are no-ops on `settings`.
The new config is used at once (the `IDLE` time text shows the new focus time).

View fields for settings: `screen` (`timer` or `settings`), `focusMin`, `shortMin`, `longMin`, `roundsTotal`, `autoBreak`, `autoFocus`.

## Statistics (firmware only)

The firmware keeps the `pomodoros` count per day (7 days, in flash) and shows it on a stats screen (STATS button in `IDLE`).
The web PoC has no stats screen. Only the `pomodoros` counter above is shared.

## Scenario files

```jsonc
{
  "name": "text",
  "config": { "focus": 3, "short": 1, "long": 2, "rounds": 2, "autoBreak": false }, // optional, the flags are optional too
  "steps": [
    { "at": 0, "event": "START", "expect": { "phase": "FOCUS" } },
    { "at": 0, "action": "SETTINGS", "expect": { "screen": "settings" } }
  ]
}
```

- `at` is the absolute time in ms. It never decreases between steps.
- Use multiples of 250 ms for `at`. The web UI ticks every 250 ms.
- A step may have `event` (a timer event) or `action` (a settings action), plus `expect`. `expect` is checked after the event or action.
- `expect` holds a subset of the view fields, plus `phase`, `running`, `round`.
- Time starts at 0. The app starts in `IDLE`.

`layout.json` holds the 320x240 screen geometry, including the gear, the back button and the adjust buttons. The web UI draws from it. The firmware hit-test uses the same values, and a firmware test checks this.
