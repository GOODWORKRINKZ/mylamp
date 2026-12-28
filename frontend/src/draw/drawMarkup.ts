// The markup of the drawing page. Whoever draws may not read yet: every choice is a picture, the
// word is under it.

import { backdrops } from "./backdrops";
import { letterHeight } from "./letters";
import { moves, speeds } from "./moves";
import { pots } from "./paints";
import { stampPictures, stampSizes } from "./stamps";

export type Tool = "pencil" | "fill" | "eraser" | "move" | "stamp" | "word";

export const paceMost = 12;

function icon(shapes: string): string {
  return `<svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${shapes}</svg>`;
}

export const drawIcons = {
  pencil: icon(
    '<path d="M4 20l1.2-4.6L15.6 5a2 2 0 0 1 2.8 0l.6.6a2 2 0 0 1 0 2.8L8.6 18.8 4 20z"/><path d="M13.5 7.1l3.4 3.4"/>',
  ),
  fill: icon('<path d="M12 3c3.4 4.1 6 7.2 6 10.6a6 6 0 0 1-12 0C6 10.2 8.6 7.1 12 3z"/><path d="M9 14a3 3 0 0 0 3 3"/>'),
  eraser: icon(
    '<path d="M9.2 20 4.6 15.4a2 2 0 0 1 0-2.8l8-8a2 2 0 0 1 2.8 0l4 4a2 2 0 0 1 0 2.8L10.8 20H9.2z"/><path d="M8.6 8.6l6.8 6.8M10 20h10"/>',
  ),
  move: icon(
    '<path d="M12 3v18M3 12h18"/><path d="M9.5 5.5 12 3l2.5 2.5M9.5 18.5 12 21l2.5-2.5M5.5 9.5 3 12l2.5 2.5M18.5 9.5 21 12l-2.5 2.5"/>',
  ),
  stamp: icon('<circle cx="12" cy="12" r="9"/><path d="M8.5 14.5c.8 1.2 2 1.8 3.5 1.8s2.7-.6 3.5-1.8M9 9.6v.1M15 9.6v.1"/>'),
  word: icon(
    '<text x="12" y="17.5" text-anchor="middle" font-size="16" font-weight="700" font-family="sans-serif" fill="currentColor" stroke="none">Аа</text>',
  ),
  undo: icon('<path d="M8.5 5 4 9.5 8.5 14"/><path d="M4 9.5h10a5.5 5.5 0 0 1 0 11h-3"/>'),
  redo: icon('<path d="M15.5 5 20 9.5 15.5 14"/><path d="M20 9.5H10a5.5 5.5 0 0 0 0 11h3"/>'),
  clear: icon('<path d="M4 7h16M9 7V4.5h6V7M6 7l1 13h10l1-13M10 11v5.5M14 11v5.5"/>'),
  play: icon('<path d="M7 4.5v15l12-7.5-12-7.5z" fill="currentColor"/>'),
  pause: icon('<path d="M8.5 6v12M15.5 6v12" stroke-width="4"/>'),
  plus: icon('<path d="M12 5v14M5 12h14"/>'),
  cross: icon('<path d="M6 6l12 12M18 6 6 18"/>'),
  left: icon('<path d="M14.5 5 8 12l6.5 7"/>'),
  right: icon('<path d="M9.5 5 16 12l-6.5 7"/>'),
  full: icon('<path d="M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5"/>'),
  loupe: icon('<circle cx="10.5" cy="10.5" r="6.5"/><path d="M15.5 15.5 21 21M10.5 8v5M8 10.5h5"/>'),
  mirror: icon('<path d="M12 3v18" stroke-dasharray="2 3"/><path d="M9 7v10H3L9 7zM15 7v10h6L15 7z"/>'),
} as const;

const tools: ReadonlyArray<{ tool: Tool; name: string }> = [
  { tool: "pencil", name: "Рисовать" },
  { tool: "fill", name: "Залить" },
  { tool: "stamp", name: "Штамп" },
  { tool: "word", name: "Слово" },
  { tool: "move", name: "Двигать" },
  { tool: "eraser", name: "Стереть" },
];

function renderTools(): string {
  return tools
    .map(
      ({ tool, name }) =>
        `<button class="draw-tool" type="button" data-tool="${tool}" aria-pressed="false">${drawIcons[tool]}<span>${name}</span></button>`,
    )
    .join("");
}

function renderSizes(): string {
  return [1, 2, 3]
    .map(
      (size) =>
        `<button class="draw-option" type="button" data-size="${size}" aria-pressed="false" aria-label="Толщина ${size}" title="Толщина ${size}"><i class="draw-option__dot draw-option__dot--${size}"></i></button>`,
    )
    .join("");
}

function renderPots(): string {
  const buttons = pots.map(
    ({ color, name }) =>
      `<button class="draw-pot" type="button" data-paint="${color}" style="--pot:${color}" aria-pressed="false" aria-label="${name}" title="${name}"></button>`,
  );
  return `${buttons.join("")}
    <label class="draw-pot draw-pot--own" title="Своя краска"><input type="color" id="draw-own-paint" value="#ff00aa" aria-label="Своя краска" />${drawIcons.plus}</label>`;
}

function renderStamps(): string {
  const pictures = stampPictures
    .map(
      (picture) =>
        `<button class="draw-stamp" type="button" data-stamp="${picture}" aria-pressed="false">${picture}</button>`,
    )
    .join("");
  return `
    <div class="draw-stamps" id="draw-stamps" role="group" aria-label="Штампы" hidden>
      <input class="draw-stamps__own" id="draw-own-stamp" type="text" maxlength="12" placeholder="Свой" aria-label="Свой смайлик" title="Свой смайлик" />
      ${pictures}
    </div>`;
}

// The buttons show the stamp itself, small, middle and large.
function renderStampSizes(): string {
  return stampSizes
    .map(
      ({ size, name }) =>
        `<button class="draw-option draw-option--stamp" type="button" data-stamp-size="${size}" aria-pressed="false" aria-label="${name} штамп" title="${name}"></button>`,
    )
    .join("");
}

function renderWordScales(): string {
  return [1, 2, 3]
    .map(
      (scale) =>
        `<button class="draw-option draw-option--stamp" type="button" data-word-scale="${scale}" aria-pressed="false" aria-label="Буквы ${letterHeight * scale} огоньков в высоту">А</button>`,
    )
    .join("");
}

function renderChips(kind: "move" | "backdrop", items: ReadonlyArray<{ id: string; name: string }>): string {
  return items
    .map(
      ({ id, name }) => `
        <button class="draw-chip" type="button" data-${kind}="${id}" aria-pressed="false">
          <canvas class="draw-chip__picture" width="32" height="16"></canvas><span>${name}</span>
        </button>`,
    )
    .join("");
}

function renderSpeed(id: string, name: string, most: number): string {
  return `
    <label class="draw-speed" title="${name}"><span aria-hidden="true">🐢</span>
      <input type="range" id="${id}" min="1" max="${most}" step="1" aria-label="${name}" /><span aria-hidden="true">🐇</span>
    </label>`;
}

export function renderDrawPage(): string {
  return `
    <section class="draw" id="draw" aria-label="Рисовалка" hidden>
      <div class="draw__bar">
        <input class="draw__name" id="draw-name" type="text" maxlength="40" autocomplete="off" placeholder="Как назовём рисунок?" aria-label="Имя рисунка" />
        <div class="draw__bar-actions">
          <button class="button-secondary" id="draw-new" type="button">Новый</button>
          <button class="button-secondary" id="draw-gallery" type="button">Мои рисунки</button>
          <button id="draw-save" type="button">Сохранить</button>
        </div>
        <p class="draw__told" id="draw-told" role="status" aria-live="polite"></p>
      </div>

      <div class="draw__tools" role="toolbar" aria-label="Чем рисуем">${renderTools()}
        <span class="draw__tools-gap"></span>
        <button class="draw-tool draw-tool--aside" type="button" id="draw-undo" title="Отменить (Ctrl+Z)">${drawIcons.undo}<span>Отменить</span></button>
        <button class="draw-tool draw-tool--aside" type="button" id="draw-redo" title="Вернуть (Ctrl+Y)">${drawIcons.redo}<span>Вернуть</span></button>
        <button class="draw-tool draw-tool--aside" type="button" id="draw-clear" title="Стереть весь кадр">${drawIcons.clear}<span>Очистить</span></button>
        <button class="draw-tool draw-tool--aside draw-tool--leave" type="button" id="draw-full-leave" aria-label="Закрыть большое поле" title="Закрыть большое поле">${drawIcons.cross}</button>
      </div>

      <div class="draw__place">
        <div class="draw__board" id="draw-board-place">
          <canvas class="draw__canvas" id="draw-board" aria-label="Поле для рисования: вся лампа, 32 на 16 огоньков"></canvas>
          <p class="draw__hint" id="draw-hint" hidden>Рисуй прямо здесь — рисунок сразу загорится на лампе</p>
        </div>
        <button class="draw__full" id="draw-full" type="button">${drawIcons.full}На весь экран</button>
        <div class="draw__under">
          <button class="draw-option" id="draw-turn-left" type="button" aria-label="Повернуть лампу влево" title="Повернуть лампу">${drawIcons.left}</button>
          <button class="draw-option" id="draw-zoom" type="button" aria-pressed="false" aria-label="Крупно" title="Крупно: половина лампы">${drawIcons.loupe}</button>
          <button class="draw-option" id="draw-turn-right" type="button" aria-label="Повернуть лампу вправо" title="Повернуть лампу">${drawIcons.right}</button>
          <span class="draw__options">
            <span class="draw__group" id="draw-sizes" role="group" aria-label="Толщина">${renderSizes()}</span>
            <span class="draw__group" id="draw-stamp-sizes" role="group" aria-label="Размер штампа" hidden>${renderStampSizes()}</span>
            <span class="draw__group draw__word" id="draw-word-options" role="group" aria-label="Слово" hidden>
              <input class="draw__word-input" id="draw-word" type="text" maxlength="12" autocomplete="off" placeholder="Имя или слово" aria-label="Имя или слово" />
              ${renderWordScales()}
            </span>
            <button class="draw-option" id="draw-all-frames" type="button" aria-pressed="false" title="Двигать во всех кадрах сразу" hidden>Все кадры</button>
            <button class="draw-option" id="draw-mirror" type="button" aria-pressed="false" aria-label="Как в зеркале" title="Как в зеркале">${drawIcons.mirror}</button>
            <button class="draw-option" id="draw-copies" type="button" aria-pressed="false" title="Рисовать сразу в нескольких местах вокруг лампы">×1</button>
          </span>
        </div>
        ${renderStamps()}
        <div class="draw__paints" id="draw-paints" role="group" aria-label="Краски">${renderPots()}</div>
      </div>

      <div class="draw__film">
        <button class="draw__play" id="draw-play" type="button" aria-label="Играть" title="Играть">${drawIcons.play}</button>
        <div class="draw__frames" id="draw-frames"></div>
        ${renderSpeed("draw-pace", "Как быстро меняются кадры", paceMost)}
      </div>

      <aside class="draw__side">
        <section class="draw__lamp" aria-label="Как это на лампе">
          <canvas class="draw__preview" id="draw-preview" width="140" height="210" aria-label="Лампа с рисунком, её можно крутить"></canvas>
          <label class="live-toggle draw__live" title="Рисунок светится на лампе, пока ты рисуешь">
            <input type="checkbox" id="draw-live" checked />
            <span class="live-toggle__track"><span class="live-toggle__knob"></span></span>
            <span class="live-toggle__label">Сразу на лампе</span>
          </label>
        </section>
        <div class="draw__choices">
          <div class="draw__choice-title"><h2>Как двигается</h2>${renderSpeed("draw-speed", "Как быстро двигается", speeds.length)}</div>
          <div class="draw__chips">${renderChips("move", moves)}</div>
          <div class="draw__choice-title"><h2>Что вокруг</h2></div>
          <div class="draw__chips">${renderChips("backdrop", backdrops)}</div>
          <button class="draw__code" id="draw-code" type="button">Посмотреть, как это написано кодом</button>
        </div>
      </aside>

      <div class="modal" id="draw-gallery-modal" hidden>
        <div class="modal__backdrop" data-close-gallery></div>
        <div class="modal__dialog draw-gallery" role="dialog" aria-modal="true" aria-labelledby="draw-gallery-title">
          <div class="modal__header">
            <h2 id="draw-gallery-title">Мои рисунки</h2>
            <button id="draw-gallery-show" type="button" hidden>Показывать по очереди</button>
            <button class="modal__close" type="button" data-close-gallery aria-label="Закрыть">${drawIcons.cross}</button>
          </div>
          <div class="modal__body draw-gallery__list" id="draw-gallery-list"></div>
        </div>
      </div>
    </section>`;
}
