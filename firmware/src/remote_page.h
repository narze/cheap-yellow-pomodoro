#pragma once
// The phone remote page, served by the board at "/". Plain HTML + JS, no libraries.
// web/e2e/remote.spec.ts runs this exact text in Chromium against a fake API.
static const char kRemotePage[] = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>Pomodoro remote</title>
<style>
  :root { color-scheme: dark; --accent: #5b5b66; }
  body { margin: 0; min-height: 100vh; background: #000; color: #fff; font: 16px system-ui, sans-serif;
         display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 18px;
         padding: 16px; box-sizing: border-box; }
  body[data-phase="FOCUS"] { --accent: #ff5a36; }
  body[data-phase="SHORT_BREAK"], body[data-phase="LONG_BREAK"] { --accent: #2ecc71; }
  #label { color: var(--accent); font-weight: 700; letter-spacing: .08em; }
  #time { font-size: 72px; font-weight: 700; font-variant-numeric: tabular-nums; }
  #bar { width: min(320px, 100%); height: 8px; background: #212121; border-radius: 4px; overflow: hidden; }
  #fill { height: 100%; width: 0; background: var(--accent); transition: width .4s linear; }
  #meta { color: #9a9aa5; }
  .row { display: flex; gap: 10px; width: min(320px, 100%); }
  button { flex: 1; height: 56px; border-radius: 10px; border: 2px solid #39393f; background: #101014;
           color: #fff; font: inherit; font-weight: 600; }
  button.main { border-color: var(--accent); flex: 1.4; }
  button:active { background: #1c1c24; }
  #offline { color: #ff5a36; min-height: 1.2em; }
</style>
</head>
<body data-phase="IDLE">
  <div id="label" data-testid="label">...</div>
  <div id="time" data-testid="time">--:--</div>
  <div id="bar"><div id="fill"></div></div>
  <div id="meta" data-testid="meta"></div>
  <div class="row">
    <button data-testid="reset" onclick="send('reset')">RESET</button>
    <button class="main" id="toggle" data-testid="toggle" onclick="toggle()">START</button>
    <button data-testid="skip" onclick="send('skip')">SKIP</button>
  </div>
  <div id="offline" data-testid="offline"></div>
<script>
  var q = '?k=' + encodeURIComponent(new URLSearchParams(location.search).get('k') || '');
  var last = null;
  function $(id) { return document.getElementById(id); }
  function render(s) {
    last = s;
    document.body.dataset.phase = s.phase;
    $('label').textContent = s.label;
    $('time').textContent = s.timeText;
    $('toggle').textContent = s.toggleLabel;
    $('fill').style.width = (s.totalMs ? 100 * s.remainingMs / s.totalMs : 0) + '%';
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
  refresh();
  setInterval(refresh, 1000);
</script>
</body>
</html>
)HTML";
