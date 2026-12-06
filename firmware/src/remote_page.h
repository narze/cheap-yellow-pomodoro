#pragma once
// The phone remote page, served by the board at "/". Plain HTML + SVG + JS, no libraries.
// It copies the 320x240 screen of the board: same ring, dots and buttons, same geometry and colors
// (shared/layout.json). web/e2e/remote.spec.ts runs this exact text in Chromium against a fake API.
static const char kRemotePage[] = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>Pomodoro remote</title>
<style>
  :root { color-scheme: dark; --accent: #5b5b66; --track: #212421; --fill: #101410; --edge: #3a3c3a; --hint: #9c9c9c; }
  body { margin: 0; min-height: 100vh; background: #000; color: #fff; font: 16px system-ui, sans-serif;
         display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 12px;
         padding: 16px; box-sizing: border-box; }
  body[data-phase="FOCUS"] { --accent: #ff5a36; }
  body[data-phase="SHORT_BREAK"], body[data-phase="LONG_BREAK"] { --accent: #2ecc71; }
  svg { width: min(100%, 480px, calc((100vh - 80px) * 4 / 3)); height: auto; display: block; user-select: none; -webkit-user-select: none; }
  text { font-family: system-ui, sans-serif; font-weight: 700; text-anchor: middle; dominant-baseline: central; }
  #label { fill: var(--accent); font-size: 16px; }
  #time { fill: #fff; font-size: 36px; font-variant-numeric: tabular-nums; }
  #ring-track { fill: none; stroke: var(--track); stroke-width: 8; }
  #ring-arc { fill: none; stroke: var(--accent); stroke-width: 8; transform: rotate(-90deg); transform-origin: 160px 98px;
              transition: stroke-dasharray .4s linear; }
  .dot { stroke: var(--accent); stroke-width: 1.5; fill: none; }
  .dot.done { fill: var(--accent); }
  .btn { cursor: pointer; -webkit-tap-highlight-color: transparent; }
  .btn rect { fill: var(--fill); stroke: var(--edge); stroke-width: 2; }
  .btn.main rect { stroke: var(--accent); }
  .btn text { fill: #fff; font-size: 16px; }
  .btn.main text { fill: var(--accent); }
  body[data-phase="IDLE"] .btn.main text { fill: #fff; }
  [hidden] { display: none; }
  .small text { font-size: 11px; fill: var(--hint); }
  .btn:active rect { fill: #1c211c; }
  #clock { fill: var(--hint); font-size: 16px; }
  #stats-title { fill: var(--hint); font-size: 14px; }
  #stats-count { fill: #fff; font-size: 30px; }
  #stats-unit { fill: var(--hint); font-size: 14px; }
  #stats-bars rect { fill: var(--edge); }
  #stats-bars rect.today { fill: #ff5a36; }
  #stats-bars line { stroke: var(--edge); stroke-width: 1; }
  #stats-bars text { fill: #fff; font-size: 10px; }
  #stats-days text { fill: var(--hint); font-size: 10px; }
  #stats-days text.today { fill: #fff; }
  #meta { color: var(--hint); font-size: 14px; }
  #offline { color: #ff5a36; min-height: 1.2em; font-size: 14px; }
</style>
</head>
<body data-phase="IDLE">
<svg viewBox="0 0 320 240" role="group" aria-label="Pomodoro timer">
<g id="timer-view">
  <text id="label" data-testid="label" x="160" y="16">...</text>
  <circle id="ring-track" cx="160" cy="98" r="62"/>
  <circle id="ring-arc" data-testid="ring" cx="160" cy="98" r="62" stroke-dasharray="0 390"/>
  <text id="time" data-testid="time" x="160" y="98">--:--</text>
  <text id="clock" data-testid="clock" x="160" y="126"></text>
  <g class="btn small" id="stats-btn" data-testid="stats" role="button" tabindex="0" aria-label="Stats" onclick="showStats(true)" hidden>
    <rect x="6" y="2" width="52" height="28" rx="8"/><text x="32" y="16">STATS</text>
  </g>
  <g id="dots" data-testid="dots"></g>
  <g class="btn" data-testid="reset" role="button" tabindex="0" aria-label="Reset" onclick="send('reset')">
    <rect x="10" y="190" width="90" height="40" rx="8"/><text x="55" y="210">RESET</text>
  </g>
  <g class="btn main" id="toggle-btn" data-testid="toggle" role="button" tabindex="0" onclick="toggle()">
    <rect x="110" y="190" width="100" height="40" rx="8"/><text id="toggle" x="160" y="210">START</text>
  </g>
  <g class="btn" data-testid="skip" role="button" tabindex="0" aria-label="Skip" onclick="send('skip')">
    <rect x="220" y="190" width="90" height="40" rx="8"/><text x="265" y="210">SKIP</text>
  </g>
</g>
<g id="stats-view" hidden>
  <text id="stats-title" data-testid="stats-title" x="160" y="14"></text>
  <text id="stats-count" data-testid="stats-count" x="160" y="50"></text>
  <text id="stats-unit" data-testid="stats-unit" x="160" y="80"></text>
  <g id="stats-bars" data-testid="stats-bars"></g>
  <g id="stats-days" data-testid="stats-days"></g>
  <g class="btn" data-testid="back" role="button" tabindex="0" aria-label="Back" onclick="showStats(false)">
    <rect x="110" y="190" width="100" height="40" rx="8"/><text x="160" y="210">BACK</text>
  </g>
</g>
</svg>
<div id="meta" data-testid="meta"></div>
<div id="offline" data-testid="offline"></div>
<script>
  var q = '?k=' + encodeURIComponent(new URLSearchParams(location.search).get('k') || '');
  var last = null;
  var NS = 'http://www.w3.org/2000/svg';
  var CIRC = 2 * Math.PI * 62;  // ring radius is 62: the 66 outer edge minus half the 8 px stroke
  function $(id) { return document.getElementById(id); }
  function drawDots(total, done) {
    var g = $('dots');
    g.textContent = '';
    for (var i = 0; i < total; i++) {
      var c = document.createElementNS(NS, 'circle');
      c.setAttribute('cx', 160 + (i - (total - 1) / 2) * 18);
      c.setAttribute('cy', 176);
      c.setAttribute('r', 5);
      c.setAttribute('class', i < done ? 'dot done' : 'dot');
      g.appendChild(c);
    }
  }
  var statsOpen = false;
  var DAYS = ['S', 'M', 'T', 'W', 'T', 'F', 'S'];
  function el(tag, attrs, text) {
    var e = document.createElementNS(NS, tag);
    for (var k in attrs) e.setAttribute(k, attrs[k]);
    if (text !== undefined) e.textContent = text;
    return e;
  }
  // Same geometry as the board: 7 bars 28 wide, 12 apart, baseline y=168, up to 50 px high.
  function drawStats(s) {
    $('stats-title').textContent = s.hasDate ? 'TODAY' : 'TOTAL (NO CLOCK)';
    $('stats-count').textContent = s.hasDate ? s.today : s.total;
    $('stats-unit').textContent = s.hasDate && s.today === 1 ? 'pomodoro' : 'pomodoros';
    var bars = $('stats-bars'), days = $('stats-days');
    bars.textContent = '';
    days.textContent = '';
    if (!s.hasDate) return;
    var max = Math.max.apply(null, s.week);
    for (var i = 0; i < 7; i++) {
      var x = 26 + i * 40, n = s.week[i];
      var h = n === 0 || max === 0 ? 0 : Math.max(2, Math.floor(n * 50 / max));
      bars.appendChild(el('line', { x1: x, x2: x + 28, y1: 168, y2: 168 }));
      bars.appendChild(el('rect', { x: x, y: 168 - h, width: 28, height: h, class: i === s.todayColumn ? 'today' : '' }));
      if (n > 0) bars.appendChild(el('text', { x: x + 14, y: 168 - h - 7 }, n));
      days.appendChild(el('text', { x: x + 14, y: 178, class: i === s.todayColumn ? 'today' : '' }, DAYS[i]));
    }
  }
  function showStats(open) {
    statsOpen = open;
    if (open && last) drawStats(last);
    applyView();
  }
  function applyView() {
    var idle = last && last.phase === 'IDLE';
    // SVG elements have no .hidden property: set the attribute.
    $('timer-view').toggleAttribute('hidden', statsOpen);
    $('stats-view').toggleAttribute('hidden', !statsOpen);
    $('stats-btn').toggleAttribute('hidden', !idle);
  }
  function render(s) {
    last = s;
    $('clock').textContent = s.clock || '';
    if (statsOpen) drawStats(s);
    applyView();
    document.body.dataset.phase = s.phase;
    $('label').textContent = s.label;
    $('time').textContent = s.timeText;
    $('toggle').textContent = s.toggleLabel;
    $('toggle-btn').setAttribute('aria-label', s.toggleLabel);
    var frac = s.totalMs ? Math.max(0, Math.min(1, s.remainingMs / s.totalMs)) : 0;
    $('ring-arc').setAttribute('stroke-dasharray', (frac * CIRC).toFixed(1) + ' ' + CIRC.toFixed(1));
    drawDots(s.roundsTotal, s.completed);
    $('meta').textContent = 'Round ' + s.round + ' of ' + s.roundsTotal + ' · ' + s.pomodoros + ' done';
    $('offline').textContent = '';
  }
  function refresh() {
    return fetch('/api/status' + q).then(function (r) {
      if (!r.ok) throw new Error(r.status);
      return r.json();
    }).then(render).catch(function () {
      $('offline').textContent = 'Cannot reach the timer';
    });
  }
  function send(c) {
    return fetch('/api/cmd' + q + '&c=' + c, { method: 'POST' }).then(refresh, refresh);
  }
  function toggle() { send(last && last.toggleLabel === 'PAUSE' ? 'pause' : 'start'); }
  document.addEventListener('keydown', function (e) {
    if ((e.key === 'Enter' || e.key === ' ') && e.target.getAttribute && e.target.getAttribute('role') === 'button') {
      e.preventDefault();
      e.target.dispatchEvent(new MouseEvent('click'));
    }
  });
  refresh();
  setInterval(refresh, 1000);
</script>
</body>
</html>
)HTML";
