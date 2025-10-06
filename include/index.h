#ifndef INDEX_H
#define INDEX_H

const char INDEX_PAGE[] PROGMEM = R"=====( 
<!DOCTYPE HTML>
<html lang="ru">
  <head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Управление АЧТ</title>
    <style>
      body { background-color: #f0f4f8; font-family: Arial, Helvetica, sans-serif; color: #002b5c; margin:0; padding:18px; }
      .container { max-width:420px; margin: auto; background: #fff; padding:16px; border-radius:10px; box-shadow:0 6px 18px rgba(0,0,0,0.08); position:relative; }
      h1 { font-size:22px; margin:10px 0 6px 0; text-align:center; }
      .macLine { text-align:center; font-size:12px; color:#004080; opacity:0.95; margin-bottom:10px; }
      label{font-weight:600; display:block; margin-bottom:6px;}
      input[type='number'], input[type='text'], input[type='password'] { width:100%; padding:10px; font-size:16px; border:1px solid #d0d7df; border-radius:6px; margin-bottom:12px; box-sizing:border-box;}
      input[type='submit']{width:100%; padding:12px; font-size:16px; color:#fff; background:#007bff; border:none; border-radius:6px; cursor:pointer; display:block; margin:8px 0;}
      .info { margin-top:12px; }
      .info .row { margin-bottom:8px; }
      .label { font-weight:700; font-size:13px; color:#003366; display:block; text-align:left; }
      .value { font-size:18px; color:#001f3a; }
      .lastSetpoint { font-family: monospace; background:#eef6ff; padding:6px 8px; border-radius:6px; display:inline-block; min-width:160px; text-align:center; }
      .note { font-size:12px; color:#445; margin-top:8px; text-align:center; }

      /* settings icon */
      #settingsBtn {
        position: absolute;
        right: 12px;
        top: 12px;
        width: 34px;
        height: 34px;
        line-height: 34px;
        text-align: center;
        border-radius: 6px;
        background: #007bff;
        color: white;
        cursor: pointer;
        font-size: 18px;
      }
      #settingsBtn:hover { background:#0056b3; }

      /* small button that looks like primary but not full width */
      .smallPrimary {
        display:block;
        width:100%;
        text-align:center;
        padding:10px;
        border-radius:6px;
        background:#007bff;
        color:white;
        text-decoration:none;
        font-size:16px;
        margin:8px 0 0 0;
        box-sizing:border-box;
      }
      .smallPrimary:hover { background:#0056b3; }

      /* modal */
      .modal-overlay { display:none; position:fixed; left:0; top:0; width:100%; height:100%; background: rgba(0,0,0,0.45); z-index:1000; align-items:center; justify-content:center; }
      .modal { background:#fff; border-radius:8px; max-width:360px; width:92%; padding:14px; box-sizing:border-box; color:#003366; }
      .modal h3 { margin:0 0 10px 0; font-size:16px; }
      .modal .actions { display:flex; gap:8px; margin-top:8px; }
      .btn { padding:8px 10px; border-radius:6px; border:none; cursor:pointer; font-size:14px; }
      .btn.primary { background:#007bff; color:#fff; flex:1; }
      .btn.ghost { background:#e9eef7; color:#003366; flex:1; }

      /* toast */
      .toast { position: fixed; left: 50%; bottom: 28px; transform: translateX(-50%) translateY(12px); background: rgba(0,0,0,0.85); color: #fff; padding: 10px 14px; border-radius: 8px; font-size: 14px; box-shadow: 0 6px 18px rgba(0,0,0,0.25); opacity: 0; pointer-events: none; transition: opacity 260ms ease, transform 260ms ease; z-index: 1100; max-width: 92%; text-align: center; }
      .toast.show { opacity: 1; transform: translateX(-50%) translateY(0); pointer-events: auto; }

      /* responsive tiny tweak */
      @media (max-width:420px) {
        .container { padding:12px; }
        h1 { font-size:20px; }
      }
    </style>

    <script>
      async function fetchJson(url) {
        try {
          const r = await fetch(url);
          if (!r.ok) return null;
          return await r.json();
        } catch (e) { return null; }
      }

      // helper: decide source from lastCmd string
      function detectSourceFromLastCmd(lastCmd, setpoint) {
        if (!lastCmd) return '?';
        const up = lastCmd.toUpperCase();
        // WEB: we set lastCommand in server as "ESP: T=..." when user sent via web
        if (up.indexOf('ESP') >= 0) return 'WEB';
        // BUT: STM sends "T=..", serial parser sets lastCmd to "STM: T=x.x" for button presses
        if (up.indexOf('STM') >= 0 && up.indexOf('T=') >= 0) return 'BUT';
        // fallback: if lastCmd contains "SP:" and equals setpoint, assume STM (BUT)
        if (up.indexOf('SP:') >= 0) {
          if (typeof setpoint !== 'undefined' && setpoint !== null) {
            // nothing heavy — just return '?' as we can't be 100% sure
            return '?';
          }
        }
        return '?';
      }

      async function updateAll() {
          const s = await fetchJson('/get_setpoint');
          if (s && typeof s.setpoint !== 'undefined') {
            const inp = document.getElementById('tempInput');
            if (document.activeElement !== inp) inp.value = parseFloat(s.setpoint).toFixed(1);

            // Используем прямой источник lastSource, если он пришёл от сервера
            let src = '?';
            if (s && typeof s.lastSource !== 'undefined' && s.lastSource) {
              src = s.lastSource;
            } else if (s && typeof s.lastCmd !== 'undefined') {
              // fallback — старая детекция (если ESP старой прошивки), оставляем для совместимости
              src = detectSourceFromLastCmd(s.lastCmd, s.setpoint);
            }
            const label = 'SP: ' + parseFloat(s.setpoint).toFixed(1) + ' (' + src + ')';
            document.getElementById('lastSetpoint').innerText = label;
          } else {
            document.getElementById('lastSetpoint').innerText = '—';
          }

          const t = await fetchJson('/get_temp');
          if (t && typeof t.temp !== 'undefined') {
            document.getElementById('currentTemp').innerText = parseFloat(t.temp).toFixed(2);
          }

          const m = await fetchJson('/get_mac');
          if (m && m.mac) {
            document.getElementById('macAddr').innerText = m.mac;
          } else {
            document.getElementById('macAddr').innerText = '(нет MAC)';
          }
        }


      async function setTemperature(e) {
        e.preventDefault();
        const val = document.getElementById('tempInput').value;
        if (!val) return;
        const payload = 'temp=' + encodeURIComponent(val);
        try {
          const r = await fetch('/set_temp', {
            method: 'POST',
            headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
            body: payload
          });
          if (r.ok) {
            // optimistic update: show WEB as source
            document.getElementById('lastSetpoint').innerText = 'SP: ' + parseFloat(val).toFixed(1) + ' (WEB)';
            setTimeout(updateAll, 500);
          } else {
            showToast('Ошибка отправки уставки');
          }
        } catch (e) {
          showToast('Ошибка сети');
        }
      }

      // ---------- settings modal logic ----------
      function openSettings() {
        const overlay = document.getElementById('settingsModal');
        overlay.style.display = 'flex';
        fetch('/get_config').then(r => r.json()).then(j => {
          if (!j) return;
          document.getElementById('cfg_ssid').value = j.ssid || '';
          document.getElementById('cfg_pass').value = j.pass || '';
        }).catch(()=>{});
      }
      function closeSettings() {
        const overlay = document.getElementById('settingsModal');
        overlay.style.display = 'none';
      }
      function showToast(text, ms = 2600) {
        let t = document.getElementById('toast');
        if (!t) {
          t = document.createElement('div');
          t.id = 'toast';
          t.className = 'toast';
          document.body.appendChild(t);
        }
        t.textContent = text;
        t.classList.add('show');
        clearTimeout(t._hideTimer);
        t._hideTimer = setTimeout(()=> { t.classList.remove('show'); }, ms);
      }

      async function saveSettings(e) {
        e && e.preventDefault();
        const ssid = document.getElementById('cfg_ssid').value.trim();
        const pass = document.getElementById('cfg_pass').value;
        if (!ssid) { showToast('SSID не может быть пустым'); return; }

        const body = 'ssid=' + encodeURIComponent(ssid) + '&pass=' + encodeURIComponent(pass);
        try {
          const r = await fetch('/set_config', {
            method: 'POST',
            headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
            body
          });
          if (r.ok) {
            showToast('Настройки сохранены. Подключитесь к новой сети: ' + ssid, 5000);
            closeSettings();
          } else {
            showToast('Ошибка сохранения настроек');
          }
        } catch (e) {
          showToast('Ошибка сети при сохранении');
        }
      }

      document.addEventListener('DOMContentLoaded', function() {
        updateAll();
        setInterval(updateAll, 1200);
      });
    </script>
  </head>
  <body>
    <div class="container">
      <div id="settingsBtn" title="Настройки точки доступа" onclick="openSettings()">🔧</div>

      <h1>Управление АЧТ</h1>
      <div class="macLine" id="macAddr">(...)</div>

      <form onsubmit="setTemperature(event)">
        <label for="tempInput">Установить температуру (°C)</label>
        <input type="number" id="tempInput" name="temp" step="0.1" min="0" max="80" required>
        <input type="submit" value="Установить">
      </form>

      <!-- Кнопка "Журнал UART" -->
      <a href="/log" class="smallPrimary" id="logBtn">Журнал UART</a>
      <!-- Кнопка "График" -->
      <a href="/graph" class="smallPrimary" id="graphBtn">График</a>

      <div class="info">
        <div class="row">
          <span class="label">Текущая температура</span>
          <span class="value" id="currentTemp">--</span> °C
        </div>
        <div class="row">
          <span class="label">Последняя уставка</span>
          <div class="lastSetpoint" id="lastSetpoint">—</div>
        </div>
      </div>

    </div>

    <!-- Settings modal -->
    <div id="settingsModal" class="modal-overlay" onclick="if(event.target.id==='settingsModal') closeSettings();">
      <div class="modal" role="dialog" aria-modal="true">
        <h3>Настройки точки доступа</h3>
        <form onsubmit="saveSettings(event)" autocomplete="off">
          <label for="cfg_ssid">SSID</label>
          <input type="text" id="cfg_ssid" name="ssid" required>
          <label for="cfg_pass">PASSWORD</label>
          <input type="password" id="cfg_pass" name="pass">
          <div class="actions">
            <button type="button" class="btn ghost" onclick="closeSettings()">Отмена</button>
            <button type="submit" class="btn primary">Сохранить</button>
          </div>
        </form>
      </div>
    </div>

    <div id="toast" class="toast" aria-live="polite" aria-atomic="true"></div>
  </body>
</html>
)=====";

#endif



