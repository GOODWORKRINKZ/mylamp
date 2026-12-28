// The drawing page: a field like the lamp itself, paints, and frames for a cartoon. What is drawn
// lights up on the lamp at once.

import type { Player } from "../lux/scene";
import { LampPreview } from "../ui/preview";
import { Board } from "./board";
import { BoardCanvas } from "./boardCanvas";
import { Chips } from "./chips";
import {
  boxOf,
  cellsUnder,
  columns,
  drawLine,
  fillFrom,
  isEmpty,
  makeDrawing,
  moveBy,
  nothing,
  putStamp,
  withFrame,
  withNextFrame,
  withoutFrame,
  withPaint,
  wrapColumn,
  type Brush,
  type Cell,
  type Drawing,
  type Frame,
  type Stamp,
} from "./drawing";
import { cleanName, playDrawing, readDrawing, writeDrawing } from "./drawingProgram";
import { drawIcons, type Tool } from "./drawMarkup";
import { Film } from "./film";
import { FullScreen } from "./fullScreen";
import { Gallery } from "./gallery";
import { LampScreen } from "./lampScreen";
import { writeWord } from "./letters";
import { pots } from "./paints";
import { freeName, listPictures, newDrawingId, saveDrawing, showSaved, type Headers } from "./savedDrawings";
import { makeStamp, stampPictures, stampSizes } from "./stamps";

const draftKey = "mylamp-drawing";
const playPauseMs = 40;
const chipsPauseMs = 130;
const lampPauseMs = 150;
const draftPauseMs = 500;
const toldMs = 6000;
const turnStep = 4;
const closeWidth = 16;
const stackedScreen = "(max-width: 860px)";

type Stroke = { kind: "line"; last: Cell; paint: number } | { kind: "move"; from: Cell; frames: readonly Frame[] };

export type DrawPageOptions = {
  headers: Headers;
  onLampChanged: () => void;
  openCode: (source: string) => void;
};

function element<T extends HTMLElement = HTMLElement>(id: string): T {
  const found = document.getElementById(id);
  if (!found) {
    throw new Error(`No #${id} on the page`);
  }
  return found as T;
}

function readDraft(): Drawing | null {
  try {
    const { id, source } = JSON.parse(localStorage.getItem(draftKey) ?? "null") ?? {};
    const drawing = typeof source === "string" ? readDrawing(source) : null;
    return drawing && typeof id === "string" ? { ...drawing, id } : null;
  } catch {
    return null; // The storage may be closed to the page; it draws on without it.
  }
}

export class DrawPage {
  private readonly place = element("draw");
  private readonly canvas = element<HTMLCanvasElement>("draw-board");
  private readonly nameInput = element<HTMLInputElement>("draw-name");
  private readonly paceInput = element<HTMLInputElement>("draw-pace");
  private readonly speedInput = element<HTMLInputElement>("draw-speed");
  private readonly liveInput = element<HTMLInputElement>("draw-live");
  private readonly field = new BoardCanvas(this.canvas);
  private readonly preview = new LampPreview(element<HTMLCanvasElement>("draw-preview"), true);
  private readonly board: Board;
  private readonly film: Film;
  private readonly chips: Chips;
  private readonly gallery: Gallery;
  private readonly lamp: LampScreen;
  private readonly full = new FullScreen(this.place, () => this.noticeRoom());

  private tool: Tool = "pencil";
  private color = pots[0].color;
  private brush: Brush = { size: 1, copies: 1, mirror: null };
  private stampPicture = stampPictures[0];
  private stampSize = stampSizes[1].size;
  private word = "";
  private wordScale = 1;
  private movesAllFrames = false;
  private stroke: Stroke | null = null;
  private aimAt: Cell | null = null;
  private isPlaying = false;

  private player: Player | null = null;
  private isStale = true;
  private playSince = 0;
  private playedAt = 0;
  private chipsPlayedAt = 0;
  private loop = 0;
  private lampTimer = 0;
  private draftTimer = 0;
  private toldTimer = 0;

  constructor(private readonly options: DrawPageOptions) {
    const { headers } = options;
    this.board = new Board({ drawing: readDraft() ?? makeDrawing(newDrawingId(Date.now())), at: 0 }, () => this.noticeChange());
    this.film = new Film(element("draw-frames"), {
      onChoose: (at) => this.chooseFrame(at),
      onAdd: () => this.addFrame(),
      onRemove: (at) => this.board.change(withoutFrame(this.board.drawing, at), Math.max(0, at - 1)),
    });
    this.chips = new Chips(this.place, (kind, id) => {
      this.board.change({ ...this.board.drawing, [kind]: id });
      this.playSince = performance.now();
    });
    this.gallery = new Gallery(element("draw-gallery-modal"), element("draw-gallery-list"), element("draw-gallery-show"), {
      headers,
      onOpen: (drawing) => {
        this.board.change(drawing, 0);
        this.lookAtDrawing();
      },
      onShown: (told) => {
        this.lamp.forget();
        this.tell(told);
        options.onLampChanged();
      },
    });
    this.lamp = new LampScreen({
      headers,
      onAnswer: (trouble) => this.noticeLamp(trouble),
    });
    this.preview.setMode("cylinder");
    this.bindCanvas();
    this.bindTools();
    this.bindFilm();
    this.bindBar();
    new ResizeObserver(() => this.layout()).observe(element("draw-board-place"));
    window.addEventListener("resize", () => this.layout());
    this.lookAtDrawing();
    this.showTools();
  }

  open(): void {
    this.place.hidden = false;
    this.full.follow();
    this.layout();
    this.preview.start();
    if (!this.loop) {
      this.loop = window.requestAnimationFrame(this.tick);
    }
  }

  close(): void {
    this.full.leave();
    this.place.hidden = true;
    this.preview.stop();
    window.cancelAnimationFrame(this.loop);
    this.loop = 0;
  }

  /* ===== WHAT IS SEEN ===== */

  private readonly tick = (now: number): void => {
    this.loop = window.requestAnimationFrame(this.tick);
    if (this.isStale) {
      this.refresh();
    }
    const seconds = (now - this.playSince) / 1000;
    if (now - this.playedAt >= playPauseMs) {
      this.playedAt = now;
      this.player = this.player ?? playDrawing(this.board.drawing);
      const pixels = this.player(Math.max(0, seconds));
      this.preview.setFrame(new Uint8Array(pixels.buffer));
      if (this.isPlaying) {
        this.field.play(pixels);
      }
    }
    if (!this.stroke && now - this.chipsPlayedAt >= chipsPauseMs) {
      this.chipsPlayedAt = now;
      this.chips.play(now / 1000);
    }
  };

  private refresh(): void {
    this.isStale = false;
    const { drawing, at } = this.board;
    if (!this.isPlaying) {
      this.field.draw({
        frame: this.board.frame,
        paints: drawing.paints,
        before: at > 0 ? drawing.frames[at - 1] : null,
        aim: this.aim(),
        showMirror: this.brush.mirror !== null,
      });
    }
    element("draw-hint").hidden = this.isPlaying || this.stroke !== null || !isEmpty(drawing);
    element("draw-all-frames").hidden = this.tool !== "move" || drawing.frames.length < 2;
    this.film.show(drawing, at);
    this.chips.choose(drawing);
    element<HTMLButtonElement>("draw-undo").disabled = !this.board.canUndo;
    element<HTMLButtonElement>("draw-redo").disabled = !this.board.canRedo;
    this.paceInput.value = String(drawing.pace);
    this.speedInput.value = String(drawing.speed);
    this.paceInput.closest("label")?.toggleAttribute("hidden", drawing.frames.length < 2);
    this.speedInput.closest("label")?.toggleAttribute("hidden", drawing.move === "still");
    if (document.activeElement !== this.nameInput) {
      this.nameInput.value = drawing.name;
    }
  }

  private noticeChange(): void {
    this.isStale = true;
    this.player = null;
    window.clearTimeout(this.draftTimer);
    this.draftTimer = window.setTimeout(() => this.keepDraft(), draftPauseMs);
    this.showOnLamp();
  }

  private keepDraft(): void {
    const { drawing } = this.board;
    try {
      localStorage.setItem(draftKey, JSON.stringify({ id: drawing.id, source: writeDrawing(drawing) }));
    } catch {
      // Nothing to do about it: the drawing itself is on the screen.
    }
  }

  private layout(): void {
    const room = element("draw-board-place");
    const isStacked = !this.full.room && window.matchMedia(stackedScreen).matches;
    if (room.clientWidth > 0) {
      this.field.isTurned = this.full.room?.isTurned ?? false;
      this.field.fit(room.clientWidth, isStacked ? window.innerHeight * 0.62 : room.clientHeight);
      this.isStale = true;
    }
  }

  // The whole screen has room for the whole lamp, but none for the keyboard.
  private noticeRoom(): void {
    if (!this.full.room) {
      this.layout();
      return;
    }
    if (this.tool === "word") {
      this.tool = "pencil";
    }
    this.lookAt(this.field.view.width === columns ? this.field.view.left : 0, columns);
    this.showTools();
  }

  private lookAt(left: number, width = this.field.view.width): void {
    this.field.view = { left: wrapColumn(left), width };
    if (this.brush.mirror) {
      this.brush = { ...this.brush, mirror: { ...this.field.view } };
    }
    this.layout();
  }

  // From close up, the drawing itself is in the middle.
  private lookAtDrawing(): void {
    const { width } = this.field.view;
    const box = boxOf(this.board.drawing.frames);
    const isDrawn = this.board.drawing.paints.length > 0;
    this.lookAt(width === columns || !isDrawn ? 0 : box.left + Math.floor((box.width - width) / 2));
    this.preview.face(isDrawn ? box.left + box.width / 2 : this.field.view.left + width / 2);
  }

  private tell(text: string): void {
    const place = element("draw-told");
    place.textContent = text;
    window.clearTimeout(this.toldTimer);
    this.toldTimer = window.setTimeout(() => {
      place.textContent = "";
    }, toldMs);
  }

  /* ===== THE LAMP ===== */

  private showOnLamp(): void {
    if (!this.liveInput.checked || this.lampTimer) {
      return;
    }
    this.lampTimer = window.setTimeout(() => {
      this.lampTimer = 0;
      if (this.liveInput.checked) {
        this.lamp.show(writeDrawing({ ...this.board.drawing, name: "" }));
      }
    }, lampPauseMs);
  }

  private noticeLamp(trouble: string): void {
    if (trouble === "lamp-silent") {
      this.tell("Лампа не отвечает. Рисуй дальше: рисунок никуда не денется.");
    } else if (trouble) {
      this.tell(`Лампа не взяла рисунок (${trouble}).`);
    }
  }

  /* ===== DRAWING ===== */

  // What the tool in hand presses onto the field; null for the tools that draw.
  private takeStamp(): Stamp | null {
    if (this.tool === "word") {
      return writeWord(this.word, this.wordScale, this.color);
    }
    return this.tool === "stamp" ? makeStamp(this.stampPicture, this.stampSize) : null;
  }

  private get isStamping(): boolean {
    return this.tool === "stamp" || this.tool === "word";
  }

  private aim(): Array<Cell & { color: string }> {
    const at = this.aimAt;
    if (!at || this.stroke || this.tool === "move") {
      return [];
    }
    if (!this.isStamping) {
      const brush = this.tool === "fill" ? { ...this.brush, size: 1 } : this.brush;
      const color = this.tool === "eraser" ? "#5b4a3d" : this.color;
      return cellsUnder(at, brush).map((cell) => ({ ...cell, color }));
    }
    const stamp = this.takeStamp();
    if (!stamp) {
      return [];
    }
    const [left, top] = [at.x - Math.floor(stamp.width / 2), at.y - Math.floor(stamp.height / 2)];
    return stamp.colors.flatMap((color, index) =>
      color ? [{ x: left + (index % stamp.width), y: top + Math.floor(index / stamp.width), color }] : [],
    );
  }

  private bindCanvas(): void {
    const { canvas } = this;
    canvas.addEventListener("contextmenu", (event) => event.preventDefault());
    canvas.addEventListener("pointerdown", (event) => {
      if (!event.isPrimary) {
        return;
      }
      event.preventDefault();
      if (document.activeElement instanceof HTMLElement) {
        document.activeElement.blur(); // The keyboard of a phone goes away.
      }
      if (this.isPlaying) {
        this.play(false);
        return;
      }
      canvas.setPointerCapture(event.pointerId);
      this.startStroke(this.field.cellAt(event), event.button === 2);
    });
    canvas.addEventListener("pointermove", (event) => {
      if (!event.isPrimary) {
        return;
      }
      if (this.stroke) {
        const steps = event.getCoalescedEvents?.() ?? [];
        (steps.length > 0 ? steps : [event]).forEach((step) => this.goOn(this.field.cellAt(step)));
        return;
      }
      const cell = event.pointerType === "touch" ? null : this.field.cellAt(event);
      if (cell?.x !== this.aimAt?.x || cell?.y !== this.aimAt?.y) {
        this.aimAt = cell;
        this.isStale = true;
      }
    });
    const release = (): void => {
      this.stroke = null;
      this.board.finish();
      this.isStale = true;
    };
    canvas.addEventListener("pointerup", release);
    canvas.addEventListener("pointercancel", release);
    canvas.addEventListener("pointerleave", () => {
      this.aimAt = null;
      this.isStale = true;
    });
  }

  private startStroke(cell: Cell, isRubbing: boolean): void {
    const { drawing, at, frame } = this.board;
    if (this.isStamping && !isRubbing) {
      const stamp = this.takeStamp();
      if (stamp) {
        this.board.change(putStamp(drawing, at, stamp, cell, this.brush));
      } else {
        this.tell("Сначала напиши слово — потом коснись поля.");
        element("draw-word").focus();
      }
      return;
    }
    if (this.tool === "move" && !isRubbing) {
      this.board.begin();
      this.stroke = { kind: "move", from: cell, frames: drawing.frames };
      return;
    }
    const isErasing = isRubbing || this.tool === "eraser";
    const { paints, paint } = isErasing ? { paints: drawing.paints, paint: nothing } : withPaint(drawing.paints, this.color);
    if (this.tool === "fill" && !isRubbing) {
      this.board.change(withFrame({ ...drawing, paints }, at, fillFrom(frame, cell, this.brush, paint)));
      return;
    }
    this.board.begin();
    this.stroke = { kind: "line", last: cell, paint };
    this.board.put(withFrame({ ...drawing, paints }, at, drawLine(frame, cell, cell, this.brush, paint)));
  }

  private goOn(cell: Cell): void {
    const { drawing, at, frame } = this.board;
    const { stroke } = this;
    if (stroke?.kind === "move") {
      const [dx, dy] = [cell.x - stroke.from.x, cell.y - stroke.from.y];
      const isMoved = (index: number): boolean => this.movesAllFrames || index === at;
      const frames = stroke.frames.map((old, index) => (isMoved(index) ? moveBy(old, dx, dy) : old));
      this.board.put({ ...drawing, frames });
    } else if (stroke && (cell.x !== stroke.last.x || cell.y !== stroke.last.y)) {
      this.board.put(withFrame(drawing, at, drawLine(frame, stroke.last, cell, this.brush, stroke.paint)));
      stroke.last = cell;
    }
  }

  /* ===== TOOLS ===== */

  private bindTools(): void {
    const onChoice = (name: string, choose: (value: string) => void): void => {
      this.place.querySelectorAll<HTMLElement>(`[data-${name}]`).forEach((button) => {
        const key = name.replace(/-(\w)/g, (_, letter: string) => letter.toUpperCase());
        button.addEventListener("click", () => {
          choose(button.dataset[key] ?? "");
          this.showTools();
        });
      });
    };
    onChoice("tool", (tool) => {
      this.tool = tool as Tool;
    });
    onChoice("paint", (color) => this.takeColor(color));
    onChoice("size", (size) => {
      this.brush = { ...this.brush, size: Number(size) };
    });
    onChoice("stamp", (picture) => {
      this.stampPicture = picture;
      element<HTMLInputElement>("draw-own-stamp").value = "";
    });
    onChoice("stamp-size", (size) => {
      this.stampSize = Number(size);
    });
    onChoice("word-scale", (scale) => {
      this.wordScale = Number(scale);
    });
    element("draw-word").addEventListener("input", (event) => {
      this.word = (event.target as HTMLInputElement).value;
    });
    element("draw-own-paint").addEventListener("input", (event) => {
      this.takeColor((event.target as HTMLInputElement).value);
      this.showTools();
    });
    element("draw-own-stamp").addEventListener("input", (event) => {
      this.stampPicture = (event.target as HTMLInputElement).value.trim() || stampPictures[0];
      this.showTools();
    });
    element("draw-mirror").addEventListener("click", () => {
      this.brush = { ...this.brush, mirror: this.brush.mirror ? null : { ...this.field.view } };
      this.showTools();
    });
    element("draw-all-frames").addEventListener("click", () => {
      this.movesAllFrames = !this.movesAllFrames;
      this.showTools();
    });
    element("draw-copies").addEventListener("click", () => {
      this.brush = { ...this.brush, copies: this.brush.copies < 4 ? this.brush.copies * 2 : 1 };
      this.showTools();
    });
    element("draw-zoom").addEventListener("click", () => {
      const isClose = this.field.view.width === closeWidth;
      this.lookAt(isClose ? 0 : this.field.view.left, isClose ? columns : closeWidth);
      this.lookAtDrawing();
      this.showTools();
    });
    element("draw-full").addEventListener("click", () => void this.full.enter());
    element("draw-full-leave").addEventListener("click", () => this.full.leave());
    element("draw-turn-left").addEventListener("click", () => this.lookAt(this.field.view.left - turnStep));
    element("draw-turn-right").addEventListener("click", () => this.lookAt(this.field.view.left + turnStep));
    element("draw-undo").addEventListener("click", () => this.board.undo());
    element("draw-redo").addEventListener("click", () => this.board.redo());
    element("draw-clear").addEventListener("click", () => {
      const { drawing, at, frame } = this.board;
      this.board.change(withFrame(drawing, at, new Uint8Array(frame.length)));
    });
    document.addEventListener("keydown", (event) => this.takeKey(event));
  }

  private takeColor(color: string): void {
    this.color = color;
    if (this.tool !== "fill" && this.tool !== "word") {
      this.tool = "pencil";
    }
  }

  private takeKey(event: KeyboardEvent): void {
    const isTyping = event.target instanceof HTMLInputElement && event.target.type === "text";
    if (this.place.hidden || isTyping || !(event.ctrlKey || event.metaKey)) {
      return;
    }
    if (event.code === "KeyZ" || event.code === "KeyY") {
      event.preventDefault();
      if (event.code === "KeyY" || event.shiftKey) {
        this.board.redo();
      } else {
        this.board.undo();
      }
    }
  }

  private showTools(): void {
    const press = (selector: string, isChosen: (button: HTMLElement) => boolean): void => {
      this.place.querySelectorAll<HTMLElement>(selector).forEach((button) => {
        button.setAttribute("aria-pressed", String(isChosen(button)));
      });
    };
    const isOwnColor = pots.every(({ color }) => color !== this.color);
    press("[data-tool]", ({ dataset }) => dataset.tool === this.tool);
    press("[data-paint]", ({ dataset }) => dataset.paint === this.color);
    press("[data-size]", ({ dataset }) => Number(dataset.size) === this.brush.size);
    press("#draw-copies", () => this.brush.copies > 1);
    press("#draw-all-frames", () => this.movesAllFrames);
    press("[data-stamp]", ({ dataset }) => dataset.stamp === this.stampPicture);
    press("[data-stamp-size]", ({ dataset }) => Number(dataset.stampSize) === this.stampSize);
    press("[data-word-scale]", ({ dataset }) => Number(dataset.wordScale) === this.wordScale);
    press("#draw-mirror", () => this.brush.mirror !== null);
    press("#draw-zoom", () => this.field.view.width === closeWidth);
    const ownPot = element("draw-own-paint").parentElement;
    ownPot?.classList.toggle("draw-pot--chosen", isOwnColor);
    ownPot?.style.setProperty("--pot", isOwnColor ? this.color : "");
    this.place.querySelectorAll("[data-stamp-size]").forEach((button) => {
      button.textContent = this.stampPicture;
    });
    element("draw-copies").textContent = `×${this.brush.copies}`;
    const hasPictures = this.tool === "stamp";
    element("draw-stamps").hidden = !hasPictures;
    element("draw-stamp-sizes").hidden = !hasPictures;
    element("draw-paints").hidden = hasPictures;
    element("draw-word-options").hidden = this.tool !== "word";
    element("draw-sizes").hidden = this.isStamping || this.tool === "move";
    this.canvas.dataset.tool = this.tool;
    this.place.classList.toggle("draw--close", this.field.view.width === closeWidth);
    this.isStale = true;
  }

  /* ===== FRAMES ===== */

  private bindFilm(): void {
    element("draw-play").addEventListener("click", () => this.play(!this.isPlaying));
    this.paceInput.addEventListener("input", () => {
      this.board.put({ ...this.board.drawing, pace: Number(this.paceInput.value) });
    });
    this.speedInput.addEventListener("input", () => {
      this.board.put({ ...this.board.drawing, speed: Number(this.speedInput.value) });
    });
  }

  private play(isPlaying: boolean): void {
    this.isPlaying = isPlaying;
    this.playSince = performance.now();
    const button = element("draw-play");
    button.innerHTML = isPlaying ? drawIcons.pause : drawIcons.play;
    button.setAttribute("aria-label", isPlaying ? "Остановить" : "Играть");
    this.isStale = true;
  }

  private chooseFrame(at: number): void {
    this.play(false);
    this.board.turnTo(at);
  }

  private addFrame(): void {
    this.play(false);
    this.board.change(withNextFrame(this.board.drawing, this.board.at), this.board.at + 1);
  }

  /* ===== THE BAR ===== */

  private bindBar(): void {
    this.nameInput.addEventListener("input", () => {
      this.board.put({ ...this.board.drawing, name: this.nameInput.value });
    });
    this.nameInput.addEventListener("keydown", (event) => {
      if (event.key === "Enter") {
        this.nameInput.blur();
      }
    });
    this.liveInput.addEventListener("change", () => {
      this.lamp.forget();
      this.showOnLamp();
    });
    element("draw-new").addEventListener("click", () => {
      this.play(false);
      this.board.change(makeDrawing(newDrawingId(Date.now())), 0);
      this.tell("Чистый лист. Прошлый рисунок вернёт «Отменить».");
    });
    element("draw-gallery").addEventListener("click", () => void this.gallery.open());
    element("draw-save").addEventListener("click", () => void this.save());
    element("draw-code").addEventListener("click", () => this.options.openCode(writeDrawing(this.board.drawing)));
  }

  private async save(): Promise<void> {
    const { headers, onLampChanged } = this.options;
    const { drawing } = this.board;
    if (drawing.paints.length === 0 && drawing.backdrop === "dark") {
      this.tell("Сначала нарисуй что-нибудь.");
      return;
    }
    const button = element<HTMLButtonElement>("draw-save");
    button.disabled = true;
    this.tell("Сохраняю…");
    try {
      const others = (await listPictures(headers)).filter(({ id }) => id !== drawing.id);
      const name = freeName(cleanName(drawing.name), others.map((other) => other.name));
      const named = { ...drawing, name };
      await saveDrawing(named, headers);
      if (this.board.drawing.id === drawing.id) {
        this.board.put({ ...this.board.drawing, name });
      }
      if (this.liveInput.checked) {
        this.lamp.forget();
        await showSaved(drawing.id, headers);
      }
      this.tell(`Рисунок «${name}» сохранён на лампе.`);
      onLampChanged();
    } catch {
      this.tell("Не сохранилось: лампа не ответила или на ней кончилось место.");
    }
    button.disabled = false;
  }
}
