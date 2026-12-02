#pragma once

// ESP32 の内蔵サーバーと無料版の中継で共用する監視画面。
static const char MONITOR_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="ja">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="color-scheme" content="dark">
  <title>駐車支援システム</title>
  <style>
    :root {
      font-family: "Hiragino Sans", "Yu Gothic UI", Meiryo, sans-serif;
      color: #eff4f7;
      background: #11161b;
      color-scheme: dark;
    }
    * { box-sizing: border-box; }
    body { margin: 0; min-width: 260px; }
    main { max-width: 978px; margin: 0 auto; padding: clamp(24px, 7vw, 72px) 24px; }
    header {
      display: flex;
      align-items: center;
      justify-content: space-between;
      flex-wrap: wrap;
      gap: 16px;
      padding-bottom: 22px;
      border-bottom: 1px solid #35434c;
      margin-bottom: 22px;
    }
    h1 { margin: 0; font-size: clamp(1.45rem, 4vw, 2.1rem); letter-spacing: .055em; }
    .connection {
      display: inline-flex;
      align-items: center;
      gap: 8px;
      padding: 7px 12px;
      border: 1px solid #35434c;
      border-radius: 999px;
      color: #b5c3cc;
      font-size: .82rem;
    }
    .dot { width: 8px; height: 8px; border-radius: 50%; background: #8b9aa4; }
    .connection[data-online="true"] .dot { background: #64efbe; }
    .connection[data-online="true"] strong { color: #64efbe; }
    .dashboard {
      --signal: #bdcbd3;
      display: grid;
      grid-template-columns: minmax(0, 1.16fr) minmax(0, 1fr);
      gap: 16px;
    }
    .dashboard[data-state="safe"] { --signal: #64efbe; }
    .dashboard[data-state="danger"] { --signal: #ff817c; }
    .scene, .readout {
      margin: 0;
      border: 1px solid #35434c;
      border-radius: 18px;
      background: #1a222a;
    }
    .scene {
      display: grid;
      place-items: center;
      overflow: hidden;
      background: radial-gradient(ellipse at 50% 54%, #26323b, #151d24 74%);
    }
    .scene svg { display: block; width: 100%; max-width: 440px; height: auto; }
    #range { stroke: var(--signal); }
    .readout { padding: clamp(18px, 4vw, 32px); display: flex; flex-direction: column; justify-content: center; }
    h2 { margin: 0; font-size: 1rem; font-weight: 600; color: #b5c3cc; }
    .distance { display: flex; gap: 10px; align-items: baseline; color: var(--signal); margin: 4px 0 10px; }
    .number { font-size: clamp(3.5rem, 8vw, 5.4rem); line-height: 1.06; font-weight: 700; font-variant-numeric: tabular-nums; }
    .unit { font-size: 1.3rem; }
    .state {
      display: inline-block;
      padding: 5px 13px;
      margin: 0 0 19px;
      border: 1px solid currentColor;
      border-radius: 6px;
      color: var(--signal);
      font-weight: 700;
      font-size: .92rem;
    }
    dl { margin: 0; }
    dl div { display: flex; justify-content: space-between; gap: 10px; padding: 12px 0; border-top: 1px solid #35434c; }
    dt { color: #b5c3cc; }
    dd { margin: 0; font-weight: 650; }
    dd[data-active="true"] { color: var(--signal); }
    @media (max-width: 640px) {
      main { padding-inline: 16px; }
      .dashboard { grid-template-columns: 1fr; }
      .scene svg { max-width: 330px; }
    }
  </style>
</head>
<body>
  <main>
    <header>
      <h1>駐車支援システム</h1>
      <div class="connection" id="connection" data-online="false" aria-live="polite">
        <span class="dot" aria-hidden="true"></span>
        <span>通信状態</span>
        <strong id="connection-value">未接続</strong>
      </div>
    </header>

    <div class="dashboard" id="dashboard" data-state="offline">
      <figure class="scene">
        <svg viewBox="0 0 440 382" role="img" aria-label="車両と後方の障害物の俯瞰図">
          <defs>
            <pattern id="grid" width="20" height="20" patternUnits="userSpaceOnUse">
              <path d="M20 0H0v20" fill="none" stroke="#34434d" stroke-width=".65"/>
            </pattern>
            <linearGradient id="body" x2="0" y2="1">
              <stop stop-color="#d3e1e6"/>
              <stop offset="1" stop-color="#748a9b"/>
            </linearGradient>
            <pattern id="wall" width="14" height="14" patternTransform="rotate(35)" patternUnits="userSpaceOnUse">
              <rect width="14" height="14" fill="#2b373f"/>
              <path d="M0 0v14" stroke="#465762" stroke-width="6"/>
            </pattern>
          </defs>
          <rect x="0" y="0" width="440" height="382" fill="url(#grid)"/>
          <path d="M118 28v329m204-329v329" stroke="#53636d" stroke-dasharray="5 8"/>
          <path d="M220 206v137" stroke="#6a7880" stroke-width="1" stroke-dasharray="4 7"/>
          <g aria-hidden="true">
            <rect x="166" y="69" width="13" height="30" rx="4" fill="#11171c"/>
            <rect x="261" y="69" width="13" height="30" rx="4" fill="#11171c"/>
            <rect x="166" y="153" width="13" height="32" rx="4" fill="#11171c"/>
            <rect x="261" y="153" width="13" height="32" rx="4" fill="#11171c"/>
            <rect x="159" y="103" width="17" height="7" rx="3" fill="#9facb7"/>
            <rect x="264" y="103" width="17" height="7" rx="3" fill="#9facb7"/>
            <path d="M196 39c-13 3-23 16-23 33v104c0 18 10 28 27 30h40c17-2 27-12 27-30V72c0-17-10-30-23-33-15-4-33-4-48 0Z" fill="url(#body)" stroke="#e1ebef" stroke-width="1.6"/>
            <path d="M190 95c8-8 52-8 60 0l-8 19c-13-4-31-4-44 0Z" fill="#24343f"/>
            <path d="M199 119q21-5 42 0v30q-21 4-42 0Z" fill="#aabac3" stroke="#8195a4"/>
            <path d="M192 172l7-18q21 5 42 0l7 18q-28 7-56 0Z" fill="#24343f"/>
            <path d="M187 106v54l6-13v-30zm66 0v54l-6-13v-30z" fill="#344853"/>
            <path d="m182 66 13-7m63 7-13-7" stroke="#f6ffff" stroke-width="3" stroke-linecap="round"/>
            <path d="m184 184 15 5m57-5-15 5" stroke="#982d33" stroke-width="4" stroke-linecap="round"/>
          </g>
          <g id="range" fill="none" stroke-linecap="round">
            <path d="M202 221q18 9 36 0" stroke-width="2.5"/>
            <path d="M188 232q32 20 64 0" stroke-width="2" opacity=".68"/>
          </g>
          <g id="obstacle" transform="translate(0 318)">
            <rect x="131" y="0" width="178" height="24" rx="4" fill="url(#wall)" stroke="#697a83"/>
          </g>
        </svg>
      </figure>

      <section class="readout" aria-labelledby="distance-label">
        <div>
          <h2 id="distance-label">障害物までの距離</h2>
          <p class="distance"><span class="number" id="distance">—</span><span class="unit">cm</span></p>
          <p class="state" id="state" aria-live="polite">判定不能</p>
        </div>
        <dl>
          <div><dt>LEDランプ</dt><dd id="led">—</dd></div>
          <div><dt>警報ブザー</dt><dd id="buzzer">—</dd></div>
        </dl>
      </section>
    </div>
  </main>
  <script>
    const dashboard = document.getElementById('dashboard');
    const connection = document.getElementById('connection');
    const connectionValue = document.getElementById('connection-value');
    const distance = document.getElementById('distance');
    const state = document.getElementById('state');
    const led = document.getElementById('led');
    const buzzer = document.getElementById('buzzer');
    const obstacle = document.getElementById('obstacle');
    const stateLabels = { safe: '安全', danger: '危険', invalid: '測定不能' };

    function setText(element, value) {
      if (element.textContent !== value) element.textContent = value;
    }

    function render(data) {
      dashboard.dataset.state = data ? data.state : 'offline';
      connection.dataset.online = String(Boolean(data));
      setText(connectionValue, data ? '接続中' : '未接続');
      setText(distance, data?.distanceCm == null ? '—' : String(data.distanceCm));
      setText(state, data ? stateLabels[data.state] : '判定不能');
      setText(led, data ? (data.led ? '点灯' : '消灯') : '—');
      setText(buzzer, data ? (data.buzzer ? '作動中' : '停止中') : '—');
      led.dataset.active = String(data?.led === true);
      buzzer.dataset.active = String(data?.buzzer === true);
      // 障害物の位置は画面用の目安。距離と判定は ESP32 の値をそのまま表示する。
      const wallY = data?.distanceCm == null ? 318 : 247 + Math.min(data.distanceCm, 100) * 0.86;
      obstacle.setAttribute('transform', `translate(0 ${wallY})`);
    }

    async function pollStatus() {
      const controller = new AbortController();
      const timeout = setTimeout(() => controller.abort(), 1800);
      try {
        const response = await fetch('/api/status', { cache: 'no-store', signal: controller.signal });
        if (!response.ok) throw new Error();
        const data = await response.json();
        if (!Object.hasOwn(stateLabels, data.state)) throw new Error();
        render(data);
      } catch {
        render(null);
      } finally {
        clearTimeout(timeout);
        setTimeout(pollStatus, 700);
      }
    }

    pollStatus();
  </script>
</body>
</html>
)HTML";
