<script lang="ts">
  import layout from '../../shared/layout.json'
  import { parseConfig } from './lib/config'
  import { initialState, reduce, type PomodoroEvent } from './lib/pomodoro'
  import { buildView } from './lib/view'

  const config = parseConfig(location.search)
  const { cx, cy, r: RADIUS, stroke } = layout.ring
  const CIRCUMFERENCE = 2 * Math.PI * RADIUS
  const COLORS = { off: '#5b5b66', red: '#ff5a36', green: '#2ecc71' }

  let machine = $state(initialState())
  let now = $state(Date.now())

  const view = $derived(buildView(machine, now, config))
  const progress = $derived(view.totalMs > 0 ? view.remainingMs / view.totalMs : 0)
  const accent = $derived(COLORS[view.led])

  function send(event: PomodoroEvent) {
    now = Date.now()
    machine = reduce(machine, event, now, config)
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
</script>

<main
  class="screen"
  data-testid="screen"
  data-phase={view.phase}
  data-running={view.running}
  data-round={view.round}
  data-completed={view.completed}
  data-remaining-ms={view.remainingMs}
  data-total-ms={view.totalMs}
  data-led={view.led}
  style:width="{layout.screen.w}px"
  style:height="{layout.screen.h}px"
  style:--accent={accent}
>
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
    {#each { length: config.rounds } as _, i}
      {@const x = 160 + (i - (config.rounds - 1) / 2) * 18}
      <circle cx={x} cy="176" r="5" class="dot" class:filled={i < view.completed} />
    {/each}
  </svg>

  <div class="time" data-testid="time" style:left="{cx}px" style:top="{cy}px">{view.timeText}</div>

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
  button:active {
    background: #26262c;
  }
</style>
