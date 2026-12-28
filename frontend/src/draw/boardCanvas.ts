// The big field the finger draws on: the lamp unrolled, one tile for every light.

import { columns, nothing, rows, wrapColumn, type Cell, type Frame } from "./drawing";
import { placeOn } from "./fullScreen";

export type BoardView = {
  // The column of the lamp at the left edge and how many columns are seen.
  left: number;
  width: number;
};

export type BoardPicture = {
  frame: Frame;
  paints: readonly string[];
  // The frame before this one, seen through it.
  before: Frame | null;
  // Where the brush or the stamp is about to land.
  aim: ReadonlyArray<Cell & { color: string }>;
  showMirror: boolean;
};

const ground = "#120d0a";
const lightOff = "#271e18";
const guide = "rgba(255, 220, 181, 0.13)";
const seam = "rgba(255, 220, 181, 0.32)";
const mirrorLine = "rgba(255, 154, 99, 0.9)";
const brightEnough = 14;

export class BoardCanvas {
  view: BoardView = { left: 0, width: columns };
  // The page lies on its side on the glass.
  isTurned = false;
  private readonly context: CanvasRenderingContext2D;
  private tile = 10;

  constructor(private readonly canvas: HTMLCanvasElement) {
    this.context = canvas.getContext("2d") as CanvasRenderingContext2D;
  }

  fit(roomWidth: number, roomHeight: number): void {
    const sharpness = window.devicePixelRatio || 1;
    const size = Math.max(6, Math.min(roomWidth / this.view.width, roomHeight / rows));
    this.tile = Math.floor(size * sharpness) / sharpness;
    const [width, height] = [this.tile * this.view.width, this.tile * rows];
    this.canvas.style.width = `${width}px`;
    this.canvas.style.height = `${height}px`;
    this.canvas.width = Math.round(width * sharpness);
    this.canvas.height = Math.round(height * sharpness);
    this.context.setTransform(sharpness, 0, 0, sharpness, 0, 0);
  }

  // The column is not wrapped: a line drawn over the seam of the lamp stays one line.
  cellAt(event: PointerEvent): Cell {
    const [x, y] = placeOn(this.canvas.getBoundingClientRect(), event.clientX, event.clientY, this.isTurned);
    return { x: this.view.left + Math.floor(x / this.tile), y: Math.floor(y / this.tile) };
  }

  draw({ frame, paints, before, aim, showMirror }: BoardPicture): void {
    this.clear();
    this.eachTile((at, x, y) => {
      const paint = frame[at];
      if (paint !== nothing) {
        this.drawLight(x, y, paints[paint - 1]);
        return;
      }
      this.drawTile(x, y, lightOff);
      const ghost = before ? before[at] : nothing;
      if (ghost !== nothing) {
        this.drawDot(x, y, paints[ghost - 1], 0.18);
      }
    });
    this.drawGuides(showMirror);
    for (const { x, y, color } of aim) {
      const column = wrapColumn(x - this.view.left);
      if (column < this.view.width && y >= 0 && y < rows) {
        this.drawAim(column * this.tile, y * this.tile, color);
      }
    }
  }

  // RGB as the lamp shows it.
  play(pixels: Uint8ClampedArray): void {
    this.clear();
    this.eachTile((at, x, y) => {
      const [red, green, blue] = [pixels[at * 3], pixels[at * 3 + 1], pixels[at * 3 + 2]];
      const brightness = Math.max(red, green, blue);
      if (brightness < brightEnough) {
        this.drawTile(x, y, lightOff);
      } else {
        this.drawLight(x, y, `rgb(${red}, ${green}, ${blue})`, (0.24 * brightness) / 255);
      }
    });
  }

  private clear(): void {
    this.context.fillStyle = ground;
    this.context.fillRect(0, 0, this.tile * this.view.width, this.tile * rows);
  }

  private eachTile(work: (at: number, x: number, y: number) => void): void {
    for (let row = 0; row < rows; row += 1) {
      for (let column = 0; column < this.view.width; column += 1) {
        work(row * columns + wrapColumn(this.view.left + column), column * this.tile, row * this.tile);
      }
    }
  }

  private drawTile(x: number, y: number, color: string, margin = 0.06): void {
    const { context, tile } = this;
    const side = tile * (1 - 2 * margin);
    const corner = tile * 0.24;
    const [left, top] = [x + tile * margin, y + tile * margin];
    context.fillStyle = color;
    context.beginPath();
    context.moveTo(left + corner, top);
    context.arcTo(left + side, top, left + side, top + side, corner);
    context.arcTo(left + side, top + side, left, top + side, corner);
    context.arcTo(left, top + side, left, top, corner);
    context.arcTo(left, top, left + side, top, corner);
    context.fill();
  }

  // The spark in the middle tells a black light, which covers what is behind it, from one that is
  // off.
  private drawLight(x: number, y: number, color: string, spark = 0.24): void {
    this.drawTile(x, y, color);
    this.drawDot(x, y, `rgba(255, 255, 255, ${spark})`, 0.15);
  }

  private drawDot(x: number, y: number, color: string, radius: number): void {
    const { context, tile } = this;
    context.fillStyle = color;
    context.beginPath();
    context.arc(x + tile / 2, y + tile / 2, tile * radius, 0, Math.PI * 2);
    context.fill();
  }

  private drawAim(x: number, y: number, color: string): void {
    const { context, tile } = this;
    context.globalAlpha = 0.6;
    this.drawTile(x, y, color);
    context.globalAlpha = 1;
    context.strokeStyle = "rgba(255, 255, 255, 0.55)";
    context.lineWidth = 1;
    context.strokeRect(x + 0.5, y + 0.5, tile - 1, tile - 1);
  }

  private drawGuides(showMirror: boolean): void {
    for (let column = 1; column < this.view.width; column += 1) {
      const onLamp = wrapColumn(this.view.left + column);
      if (onLamp % 8 === 0) {
        this.drawLine(column, onLamp === 0 ? seam : guide, 1);
      }
    }
    if (showMirror) {
      this.drawLine(this.view.width / 2, mirrorLine, 2);
    }
  }

  private drawLine(column: number, color: string, width: number): void {
    this.context.fillStyle = color;
    this.context.fillRect(column * this.tile - width / 2, 0, width, this.tile * rows);
  }
}

const sheets = new WeakMap<HTMLCanvasElement, ImageData>();

// A small picture, a dot for a light.
export function paintSmall(canvas: HTMLCanvasElement, pixels: Uint8ClampedArray): void {
  const context = canvas.getContext("2d");
  if (!context) {
    return;
  }
  const sheet = sheets.get(canvas) ?? context.createImageData(columns, rows);
  sheets.set(canvas, sheet);
  for (let at = 0; at < columns * rows; at += 1) {
    const isLit = Math.max(pixels[at * 3], pixels[at * 3 + 1], pixels[at * 3 + 2]) >= brightEnough;
    sheet.data[at * 4] = isLit ? pixels[at * 3] : 30;
    sheet.data[at * 4 + 1] = isLit ? pixels[at * 3 + 1] : 23;
    sheet.data[at * 4 + 2] = isLit ? pixels[at * 3 + 2] : 18;
    sheet.data[at * 4 + 3] = 255;
  }
  context.putImageData(sheet, 0, 0);
}
