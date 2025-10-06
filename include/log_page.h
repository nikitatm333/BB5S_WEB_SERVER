#ifndef LOG_PAGE_H
#define LOG_PAGE_H

const char LOG_PAGE[] PROGMEM = R"=====( 
<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Журнал UART</title>
<style>
  body{font-family:Arial,Helvetica,sans-serif;background:#f6f8fb;color:#123;margin:0;padding:12px}
  /* Сделано так же, как на главной: max-width 420px */
  .card{max-width:420px;margin:auto;background:#fff;padding:16px;border-radius:8px;box-shadow:0 6px 18px rgba(0,0,0,0.06)}
  h1{font-size:18px;margin:6px 0 12px;text-align:center}
  #logArea{width:100%;height:420px;border:1px solid #d8e2f0;border-radius:6px;padding:10px;box-sizing:border-box;background:#0b1220;color:#dff; font-family:monospace; white-space:pre; overflow:auto}
  /* колоночный контейнер, кнопки одна под другой, gap как на main (8px margin) */
  .controls{display:flex;flex-direction:column;gap:8px;margin-top:14px;align-items:center}
  /* кнопка в стиле главной страницы (full-width внутри карточки, но ограничена max-width) */
  .btn{
    width:100%;
    max-width:360px; /* внутри 420px карточки оставляет боковые отступы */
    padding:12px 14px;
    border-radius:6px;
    border:none;
    background:#007bff;
    color:#fff;
    cursor:pointer;
    font-size:15px;
    text-align:center;
    text-decoration:none;
    display:inline-block;
    box-sizing:border-box;
  }
  .btn:active{transform:translateY(1px)}
  /* ghost вариация как на главной */
  .btn.ghost{background:#e9eef7;color:#003366}
  .note{font-size:13px;color:#556;margin-top:10px;text-align:center}
  @media (max-width:480px){
    .card{padding:12px}
    .btn{max-width:100%}
  }
</style>
</head>
<body>
  <div class="card">
    <h1>Журнал UART</h1>
    <div id="logArea">Загрузка...</div>

    <div class="controls" role="group" aria-label="Управление журналом">
      <button class="btn" id="clearBtn">Очистить журнал</button>
      <a class="btn" id="downloadBtn" href="/log_download">Скачать</a>
      <a class="btn btn ghost" id="backBtn" href="/">Назад</a>
    </div>
  </div>

<script>
  const logArea = document.getElementById('logArea');
  const clearBtn = document.getElementById('clearBtn');
  const downloadBtn = document.getElementById('downloadBtn');

  let timer = null;

  async function loadLog() {
    try {
      const r = await fetch('/uart');
      if (!r.ok) throw new Error('Network');
      const txt = await r.text();
      logArea.textContent = txt || '(пусто)';
      logArea.scrollTop = logArea.scrollHeight;
    } catch (e) {
      logArea.textContent = 'Ошибка загрузки журнала';
    }
  }

  clearBtn.addEventListener('click', async () => {
    if (!confirm('Очистить журнал?')) return;
    try {
      const r = await fetch('/uart_clear', { method: 'POST' });
      if (r.ok) {
        // обновим немедленно
        await loadLog();
        alert('Журнал очищен');
      } else {
        alert('Ошибка очистки');
      }
    } catch (e) {
      alert('Ошибка сети');
    }
  });

  // Скачать — используем ссылку href="/log_download"
  // <a id="downloadBtn"> уже настроена в разметке

  // Автообновление раз в 1 секунду
  function startAuto() {
    if (timer) clearInterval(timer);
    timer = setInterval(loadLog, 1000);
  }
  startAuto();
  loadLog();
</script>
</body>
</html>
)=====";

#endif
