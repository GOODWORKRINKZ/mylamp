export type ShellTemplateOptions = {
  isDevServer: boolean;
  selectedScenario: string;
  scenarioOptions: string;
  starterSnippetList: string;
  helpSections: string;
  drawPageMarkup: string;
  powerControlMarkup: string;
  networkModalMarkup: string;
  firmwareModalMarkup: string;
  clockModalMarkup: string;
};

export function renderShellMarkup(options: ShellTemplateOptions): string {
  return `
    <main class="shell">
      <header class="shell__header">
        <div class="shell__brand">
          <h1 class="shell__title">Моя Лампа</h1>
          <span class="shell__subtitle">Лайвкодинг огоньков</span>
        </div>
        <div class="mode-switch" role="group" aria-label="Чем заняться">
          <button class="mode-switch__mode" type="button" data-mode="draw" aria-pressed="false">Рисовать</button>
          <button class="mode-switch__mode" type="button" data-mode="code" aria-pressed="false">Код</button>
        </div>
        <div class="shell__header-actions">
          ${options.isDevServer ? `
          <section class="dev-panel">
            <label class="dev-panel__label" for="dev-scenario-select">Сценарий</label>
            <select class="dev-panel__select" id="dev-scenario-select">${options.scenarioOptions}</select>
            <button class="dev-panel__button" id="dev-reset-button" type="button">Сброс</button>
            <p class="dev-panel__description" id="dev-scenario-description"></p>
          </section>` : ""}
          <div class="header-device-actions">
            ${options.powerControlMarkup}
            <label class="brightness-control" title="Яркость лампы">
              <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M4.93 19.07l1.41-1.41M17.66 6.34l1.41-1.41"/></svg>
              <input type="range" id="brightness-slider" class="brightness-control__slider" min="1" max="96" value="32" step="1" aria-label="Яркость лампы" />
              <span class="brightness-control__value" id="brightness-value">–</span>
            </label>
            <button class="icon-button" id="network-settings-button" type="button" aria-label="Настройка сети" title="Настройка сети"><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M1.42 9a16 16 0 0 1 21.16 0"/><path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><circle cx="12" cy="20" r="1"/></svg></button>
            <button class="icon-button" id="clock-settings-button" type="button" aria-label="Часы" title="Часы"><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="10"/><polyline points="12 6 12 12 16 14"/></svg></button>
            <button class="icon-button" id="firmware-settings-button" type="button" aria-label="Прошивка" title="Прошивка"><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"/><polyline points="7 10 12 15 17 10"/><line x1="12" y1="15" x2="12" y2="3"/></svg></button>
          </div>
        </div>
      </header>

      <div class="workspace" id="code-page">
        <section class="workspace__editor">
          <div class="editor-bar">
            <div class="editor-bar__actions">
              <button id="new-effect-button" type="button">Новый</button>
              <button id="validate-button" type="button">Проверить</button>
              <button id="run-button" type="button" title="Запустить на лампе (Ctrl+Enter)">Запустить</button>
              <button id="save-button" type="button" title="Сохранить preset (Ctrl+S)">Сохранить</button>
              <button id="share-button" type="button">Поделиться</button>
            </div>
            <label class="live-toggle" title="Live: лампа подхватывает код при каждом изменении">
              <input type="checkbox" id="live-toggle" />
              <span class="live-toggle__track"><span class="live-toggle__knob"></span></span>
              <span class="live-toggle__label">Live</span>
            </label>
            <div class="editor-bar__status" id="editor-status">Кликни в код и печатай</div>
          </div>
          <div class="editor-wrap">
            <label class="editor-surface" for="editor-code">
              <span class="editor-surface__badge">Lux</span>
              <div class="editor-container">
                <div class="editor-gutter" id="editor-gutter" aria-hidden="true"><div class="editor-gutter__line">1</div></div>
                <div class="editor-code-area">
                  <pre class="editor-highlight" id="editor-highlight" aria-hidden="true"><code id="editor-highlight-code"></code></pre>
                  <textarea
                    class="code-editor"
                    id="editor-code"
                    spellcheck="false"
                    autocapitalize="off"
                    autocomplete="off"
                    autocorrect="off"
                    placeholder="effect &quot;my_effect&quot;&#10;&#10;sprite dot {&#10;  bitmap &quot;&quot;&quot;&#10;  #&#10;  &quot;&quot;&quot;&#10;}&#10;&#10;layer paint {&#10;  use dot&#10;  color rgb(255, 120, 80)&#10;  x = 10&#10;  y = 6&#10;  scale = 2&#10;  visible = 1&#10;}"
                  ></textarea>
                </div>
              </div>
            </label>
          </div>
          <div class="error-console" id="error-console">
            <div class="error-console__header">
              <span class="error-console__title">Консоль</span>
              <span class="error-console__badge" id="diagnostics-status">Готово</span>
            </div>
            <div class="error-console__body" id="diagnostics-summary">Здесь появятся подсказки и результат проверки.</div>
          </div>
        </section>

        <aside class="workspace__sidebar">
          <section class="lamp-preview" aria-label="Превью лампы">
            <div class="lamp-preview__header">
              <span class="lamp-preview__title">Превью</span>
              <span class="lamp-preview__perf" id="preview-perf" title="FPS и время кадра на лампе">—</span>
              <div class="lamp-preview__modes" role="group" aria-label="Вид превью">
                <button type="button" class="lamp-preview__mode lamp-preview__mode--active" data-preview-mode="flat" title="Развёртка 32×16">2D</button>
                <button type="button" class="lamp-preview__mode" data-preview-mode="cylinder" title="Цилиндр: крутится сам, можно тянуть мышью">3D</button>
              </div>
            </div>
            <canvas id="lamp-preview-canvas" class="lamp-preview__canvas" width="320" height="160" aria-label="Текущий кадр лампы"></canvas>
          </section>
          <nav class="sidebar-tabs" role="tablist">
            <button class="sidebar-tab sidebar-tab--active" role="tab" aria-selected="true" data-tab="presets" type="button">Идеи</button>
            <button class="sidebar-tab" role="tab" aria-selected="false" data-tab="queue" type="button">Лампа</button>
            <button class="sidebar-tab" role="tab" aria-selected="false" data-tab="help" type="button">Справка</button>
          </nav>
          <div class="sidebar-panel sidebar-panel--active" id="tab-presets" role="tabpanel">
            <p class="sidebar-panel__hint" id="editor-hint">Выбери идею и подкрути под себя.</p>
            <ul class="item-list">${options.starterSnippetList}</ul>
            <section class="preset-library" aria-labelledby="saved-presets-title">
              <div class="preset-library__header">
                <h2 id="saved-presets-title" class="preset-library__title">Сохранённые</h2>
                <span class="preset-library__meta" id="saved-presets-meta">Загружаем...</span>
              </div>
              <div class="preset-library__list" id="saved-presets-list"></div>
            </section>
          </div>
          <div class="sidebar-panel" id="tab-queue" role="tabpanel" hidden>
            <section class="playlist-panel" aria-labelledby="playlist-runtime-title">
              <div class="playlist-panel__header">
                <h2 id="playlist-runtime-title" class="playlist-panel__title">Сейчас на лампе</h2>
                <button id="stop-playlist-button" class="playlist-panel__stop button-secondary" type="button">Остановить очередь</button>
              </div>
              <div class="key-value"><span>Сейчас включено</span><strong id="runtime-preset">-</strong></div>
              <div class="key-value"><span>Автосмена</span><strong id="runtime-autoplay">-</strong></div>
              <div class="key-value"><span>Очередь огоньков</span><strong id="runtime-playlist">-</strong></div>
              <div class="key-value"><span>Запасной режим</span><strong id="runtime-effect">-</strong></div>
            </section>
            <section class="playlist-library" aria-labelledby="saved-playlists-title">
              <div class="playlist-library__header">
                <h2 id="saved-playlists-title" class="playlist-library__title">Плейлисты</h2>
                <div class="playlist-library__header-actions">
                  <span class="playlist-library__meta" id="saved-playlists-meta">Загружаем...</span>
                  <button id="new-playlist-button" class="playlist-item__button playlist-item__button--secondary" type="button">Новый</button>
                </div>
              </div>
              <div class="playlist-editor-host" id="playlist-editor-host"></div>
              <div class="playlist-library__list" id="saved-playlists-list"></div>
            </section>
          </div>
          <div class="sidebar-panel" id="tab-help" role="tabpanel" hidden>
            ${options.helpSections}
          </div>
        </aside>
      </div>
      ${options.drawPageMarkup}

      <footer class="statusbar" aria-label="Состояние лампы">
        <div class="statusbar__item"><span>Сборка</span><strong id="statusbar-build">-</strong></div>
        <div class="statusbar__item"><span>Preset</span><strong id="statusbar-preset">-</strong></div>
        <div class="statusbar__item"><span>Автосмена</span><strong id="statusbar-autoplay">-</strong></div>
        <div class="statusbar__item"><span>Очередь</span><strong id="statusbar-playlist">-</strong></div>
        <div class="statusbar__item"><span>Сеть</span><strong id="statusbar-network">-</strong></div>
        <button class="statusbar__item statusbar__action" id="statusbar-clock-action" type="button">
          <span>Часы</span>
          <strong id="statusbar-clock">-</strong>
        </button>
        <div class="statusbar__item"><span>Сенсор</span><strong id="statusbar-sensor">-</strong></div>
        <div class="statusbar__item"><span>Темп</span><strong id="statusbar-temp">-</strong></div>
        <div class="statusbar__item"><span>Влажн</span><strong id="statusbar-humidity">-</strong></div>
      </footer>

      ${options.networkModalMarkup}
      ${options.firmwareModalMarkup}
      ${options.clockModalMarkup}
    </main>`;
}