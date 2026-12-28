// "My drawings": everything drawn on this lamp, alive.

import type { Player } from "../lux/scene";
import { paintSmall } from "./boardCanvas";
import type { Drawing } from "./drawing";
import { playDrawing } from "./drawingProgram";
import {
  listDrawings,
  loadDrawing,
  removeSaved,
  showInTurn,
  showSaved,
  type Headers,
  type SavedDrawing,
} from "./savedDrawings";

const framePauseMs = 90;

export type GalleryOptions = {
  headers: Headers;
  onOpen: (drawing: Drawing) => void;
  // Something from here is on the lamp now.
  onShown: (told: string) => void;
};

export class Gallery {
  private readonly loaded = new Map<string, Drawing | null>();
  private playing: Array<{ canvas: HTMLCanvasElement; play: Player }> = [];
  private timer = 0;
  private visit = 0;
  private drawings: SavedDrawing[] = [];

  constructor(
    private readonly modal: HTMLElement,
    private readonly list: HTMLElement,
    private readonly showAll: HTMLElement,
    private readonly options: GalleryOptions,
  ) {
    showAll.addEventListener("click", () => {
      void this.show(() => showInTurn(this.drawings, this.options.headers), "Рисунки сменяют друг друга на лампе.");
    });
    modal.addEventListener("click", (event) => {
      if (event.target instanceof Element && event.target.closest("[data-close-gallery]")) {
        this.close();
      }
    });
    document.addEventListener("keydown", (event) => {
      if (event.key === "Escape" && !modal.hidden) {
        this.close();
      }
    });
  }

  async open(): Promise<void> {
    this.modal.hidden = false;
    this.visit += 1;
    const { visit } = this;
    this.playing = [];
    this.showAll.hidden = true;
    this.list.replaceChildren(this.note("Смотрим, что нарисовано на лампе…"));
    let drawings: SavedDrawing[] = [];
    try {
      drawings = await listDrawings(this.options.headers);
    } catch {
      this.list.replaceChildren(this.note("Лампа не ответила. Закрой и попробуй ещё раз."));
      return;
    }
    if (visit !== this.visit) {
      return;
    }
    this.drawings = drawings;
    this.showAll.hidden = drawings.length < 2;
    if (drawings.length === 0) {
      this.list.replaceChildren(this.note("Здесь будут твои рисунки. Нарисуй первый и нажми «Сохранить»."));
      return;
    }
    const cards = drawings.map((saved) => this.makeCard(saved));
    this.list.replaceChildren(...cards.map(({ card }) => card));
    this.play();
    // The lamp answers one at a time.
    for (const { saved, fill } of cards) {
      const drawing = await this.load(saved);
      if (visit !== this.visit) {
        return;
      }
      fill(drawing);
    }
  }

  private close(): void {
    this.modal.hidden = true;
    this.visit += 1;
    window.clearTimeout(this.timer);
  }

  private async show(work: () => Promise<void>, told: string): Promise<void> {
    try {
      await work();
      this.close();
      this.options.onShown(told);
    } catch {
      this.list.prepend(this.note("Лампа не ответила. Попробуй ещё раз."));
    }
  }

  private note(text: string): HTMLElement {
    const note = document.createElement("p");
    note.className = "draw-gallery__note";
    note.textContent = text;
    return note;
  }

  private async load({ id, updatedAt }: SavedDrawing): Promise<Drawing | null> {
    const key = `${id} ${updatedAt}`;
    if (!this.loaded.has(key)) {
      try {
        this.loaded.set(key, await loadDrawing(id, this.options.headers));
      } catch {
        return null;
      }
    }
    return this.loaded.get(key) ?? null;
  }

  private makeCard(saved: SavedDrawing): { saved: SavedDrawing; card: HTMLElement; fill: (drawing: Drawing | null) => void } {
    const card = document.createElement("article");
    card.className = "draw-card";
    card.innerHTML = `
      <button class="draw-card__open" type="button" disabled><canvas width="32" height="16"></canvas><strong></strong></button>
      <div class="draw-card__actions">
        <button type="button" data-do="show">На лампу</button>
        <button class="button-secondary" type="button" data-do="remove">Удалить</button>
      </div>`;
    const open = card.querySelector(".draw-card__open") as HTMLButtonElement;
    (card.querySelector("strong") as HTMLElement).textContent = saved.name;
    card.querySelector("[data-do='show']")?.addEventListener("click", () => {
      void this.show(() => showSaved(saved.id, this.options.headers), `«${saved.name}» на лампе.`);
    });
    card.querySelector("[data-do='remove']")?.addEventListener("click", () => {
      if (window.confirm(`Удалить рисунок «${saved.name}»?`)) {
        void removeSaved(saved.id, this.options.headers).then(() => this.open());
      }
    });
    const fill = (drawing: Drawing | null): void => {
      if (!drawing) {
        return;
      }
      this.playing.push({ canvas: card.querySelector("canvas") as HTMLCanvasElement, play: playDrawing(drawing) });
      open.disabled = false;
      open.addEventListener("click", () => {
        this.close();
        this.options.onOpen(drawing);
      });
    };
    return { saved, card, fill };
  }

  private play(): void {
    window.clearTimeout(this.timer);
    const seconds = performance.now() / 1000;
    for (const { canvas, play } of this.playing) {
      paintSmall(canvas, play(seconds));
    }
    this.timer = window.setTimeout(() => this.play(), framePauseMs);
  }
}
