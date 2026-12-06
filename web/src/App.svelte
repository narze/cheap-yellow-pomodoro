<script lang="ts">
  import layout from '../../shared/layout.json'
  import { appAction, appEvent, appView, initialApp, type Action } from './lib/app'
  import type { PomodoroEvent } from './lib/pomodoro'
  import { loadConfig, saveConfig } from './lib/storage'

  const { cx, cy, r: RADIUS, stroke } = layout.ring
  const CIRCUMFERENCE = 2 * Math.PI * RADIUS
  const COLORS = { off: '#5b5b66', red: '#ff5a36', green: '#2ecc71' }

  function storage() {
    try {
      return window.localStorage
    } catch {
      return { getItem: () => null, setItem: () => {} }
    }
  }

  let app = $state(initialApp(loadConfig(location.search, storage())))
  let now = $state(Date.now())

  const view = $derived(appView(app, now))
  const progress = $derived(view.totalMs > 0 ? view.remainingMs / view.totalMs : 0)
  const accent = $derived(COLORS[view.led])

  function send(event: PomodoroEvent) {
    now = Date.now()
    app = appEvent(app, event, now)
  }

  function act(action: Action) {
    app = appAction(app, action)
    if (action === 'BACK') saveConfig(app.config, storage())
  }

  function toggle() {
    send(view.running ? 'PAUSE' : 'START')
  }

  $effect(() => {
    const id = setInterval(() => send('TICK'), 250)
    return () => clearInterval(id)
  })

  const buttons = [
    { id: 'reset', text: 'RESET', onclick: () => send('RESET') },
    { id: 'toggle', text: '', onclick: toggle },
    { id: 'skip', text: 'SKIP', onclick: () => send('SKIP') },
  ] as const

  const autos = [
    { id: 'auto-break', key: 'break', text: 'BREAK', action: 'AUTO_BREAK_TOGGLE', on: () => view.autoBreak },
    { id: 'auto-focus', key: 'focus', text: 'FOCUS', action: 'AUTO_FOCUS_TOGGLE', on: () => view.autoFocus },
  ] as const

  const rows = [
    { key: 'focus', title: 'Focus', value: () => `${view.focusMin} min` },
    { key: 'short', title: 'Short break', value: () => `${view.shortMin} min` },
    { key: 'long', title: 'Long break', value: () => `${view.longMin} min` },
    { key: 'rounds', title: 'Rounds', value: () => `${view.roundsTotal}` },
  ] as const
</script>

<main
  class="screen"
  data-testid="screen"
  data-screen={view.screen}
  data-phase={view.phase}
  data-running={view.running}
  data-round={view.round}
  data-completed={view.completed}
  data-remaining-ms={view.remainingMs}
  data-total-ms={view.totalMs}
  data-led={view.led}
  data-focus-min={view.focusMin}
  data-short-min={view.shortMin}
  data-long-min={view.longMin}
  data-rounds-total={view.roundsTotal}
  data-pomodoros={view.pomodoros}
  data-auto-break={view.autoBreak}
  data-auto-focus={view.autoFocus}
  style:width="{layout.screen.w}px"
  style:height="{layout.screen.h}px"
  style:--accent={accent}
>
  {#if view.screen === 'timer'}
    <div class="label" data-testid="label">{view.label}</div>

    <svg class="ring" width={layout.screen.w} height={layout.screen.h} aria-hidden="true">
      <circle {cx} {cy} r={RADIUS} class="track" stroke-width={stroke} />
      <circle
        {cx}
        {cy}
        r={RADIUS}
        class="progress"
        stroke-width={stroke}
        stroke-dasharray={CIRCUMFERENCE}
        stroke-dashoffset={CIRCUMFERENCE * (1 - progress)}
        transform="rotate(-90 {cx} {cy})"
      />
      {#each { length: view.roundsTotal } as _, i}
        {@const x = 160 + (i - (view.roundsTotal - 1) / 2) * 18}
        <circle cx={x} cy="176" r="5" class="dot" class:filled={i < view.completed} />
      {/each}
    </svg>

    <div class="time" data-testid="time" style:left="{cx}px" style:top="{cy}px">{view.timeText}</div>

    {#if view.phase === 'IDLE'}
      <button
        type="button"
        class="gear"
        data-testid="settings"
        aria-label="Settings"
        style:left="{layout.gear.x}px"
        style:top="{layout.gear.y}px"
        style:width="{layout.gear.w}px"
        style:height="{layout.gear.h}px"
        onclick={() => act('SETTINGS')}
      >
        SET
      </button>
    {/if}

    {#each buttons as b (b.id)}
      {@const r = layout.buttons[b.id]}
      <button
        type="button"
        data-testid={b.id}
        style:left="{r.x}px"
        style:top="{r.y}px"
        style:width="{r.w}px"
        style:height="{r.h}px"
        onclick={b.onclick}
      >
        {b.id === 'toggle' ? view.toggleLabel : b.text}
      </button>
    {/each}
  {:else}
    <div class="label" data-testid="settings-title">SETTINGS</div>

    {#each rows as row, i (row.key)}
      {@const pair = layout.adjust[row.key]}
      <div class="row-title" style:top="{pair.minus.y}px" style:height="{pair.minus.h}px" style:line-height="{pair.minus.h}px">{row.title}</div>
      <div
        class="row-value"
        data-testid="{row.key}-value"
        style:left="{pair.minus.x + pair.minus.w}px"
        style:width="{pair.plus.x - pair.minus.x - pair.minus.w}px"
        style:top="{pair.minus.y}px"
        style:height="{pair.minus.h}px"
        style:line-height="{pair.minus.h}px"
      >
        {row.value()}
      </div>
      {#each ['minus', 'plus'] as const as side}
        {@const r = pair[side]}
        <button
          type="button"
          data-testid="{row.key}-{side}"
          aria-label="{row.title} {side}"
          style:left="{r.x}px"
          style:top="{r.y}px"
          style:width="{r.w}px"
          style:height="{r.h}px"
          onclick={() => act(`${row.key.toUpperCase()}_${side === 'plus' ? 'INC' : 'DEC'}` as Action)}
        >
          {side === 'plus' ? '+' : '-'}
        </button>
      {/each}
    {/each}

    <div class="row-title" style:top="{layout.auto.break.y}px" style:height="{layout.auto.break.h}px" style:line-height="{layout.auto.break.h}px">Auto start</div>
    {#each autos as a (a.id)}
      {@const r = layout.auto[a.key]}
      <button
        type="button"
        data-testid={a.id}
        aria-pressed={a.on()}
        class:off={!a.on()}
        style:left="{r.x}px"
        style:top="{r.y}px"
        style:width="{r.w}px"
        style:height="{r.h}px"
        onclick={() => act(a.action)}
      >
        {a.text} {a.on() ? 'ON' : 'OFF'}
      </button>
    {/each}

    <button
      type="button"
      data-testid="back"
      style:left="{layout.back.x}px"
      style:top="{layout.back.y}px"
      style:width="{layout.back.w}px"
      style:height="{layout.back.h}px"
      style:border-color="var(--accent)"
      onclick={() => act('BACK')}
    >
      BACK
    </button>
  {/if}
</main>

<style>
  .screen {
    position: relative;
    box-sizing: border-box;
    overflow: hidden;
    background: #000;
    color: #fff;
    font-family: ui-monospace, 'SF Mono', Menlo, monospace;
    user-select: none;
  }
  .label {
    position: absolute;
    top: 6px;
    left: 0;
    right: 0;
    height: 20px;
    line-height: 20px;
    text-align: center;
    font-size: 14px;
    letter-spacing: 2px;
    color: var(--accent);
  }
  .ring {
    position: absolute;
    inset: 0;
  }
  .track {
    fill: none;
    stroke: #26262c;
  }
  .progress {
    fill: none;
    stroke: var(--accent);
    stroke-linecap: round;
  }
  .dot {
    fill: none;
    stroke: var(--accent);
    stroke-width: 1.5;
  }
  .dot.filled {
    fill: var(--accent);
  }
  .time {
    position: absolute;
    transform: translate(-50%, -50%);
    white-space: nowrap;
    line-height: 1;
    font-size: 36px;
    font-variant-numeric: tabular-nums;
  }
  button {
    position: absolute;
    box-sizing: border-box;
    padding: 0;
    border: 2px solid #3a3a44;
    border-radius: 8px;
    background: #15151a;
    color: #fff;
    font: inherit;
    font-size: 14px;
    letter-spacing: 1px;
    cursor: pointer;
  }
  button[data-testid='toggle'] {
    border-color: var(--accent);
    color: var(--accent);
  }
  button.gear {
    border-radius: 6px;
    font-size: 11px;
    color: #9a9aa6;
  }
  .row-title {
    position: absolute;
    left: 16px;
    font-size: 14px;
  }
  .row-value {
    position: absolute;
    text-align: center;
    font-size: 14px;
  }
  button.off {
    color: #9a9aa6;
  }
  .screen[data-led='off'] button[data-testid='toggle'] {
    color: #fff;
  }
  button:active {
    background: #26262c;
  }
</style>
