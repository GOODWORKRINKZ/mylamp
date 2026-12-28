// A drawing for the lamp and what can be done to it. The lamp is round: column 31 touches column 0.
// Frames are never changed in place, so an undo keeps the old ones as they were.

import { columns, rows } from "../lux/expression";

export { columns, rows };

export const cells = columns * rows;
// The lamp takes programs up to 20 KB, and a full frame of 32 × 16 is half a kilobyte of it.
export const framesMost = 24;
export const paintsMost = 36;
export const nothing = 0;

// A cell holds the number of its paint, counted from one; 0 is a light that is off.
export type Frame = Uint8Array;

export type Drawing = {
  // Under what it is kept on the lamp. A drawing has it from the start, saved or not.
  id: string;
  name: string;
  paints: readonly string[];
  frames: readonly Frame[];
  // Frames a second.
  pace: number;
  move: string;
  // 1 is the slowest, 5 the fastest.
  speed: number;
  backdrop: string;
};

export type Cell = { x: number; y: number };

export type Brush = {
  size: number;
  // How many times round the lamp everything is drawn at once.
  copies: number;
  // The left column of the part of the lamp being looked at, when it is drawn as in a mirror.
  mirror: { left: number; width: number } | null;
};

export type Stamp = { width: number; height: number; colors: Array<string | null> };

export type Box = { left: number; top: number; width: number; height: number };

export const plainBrush: Brush = { size: 1, copies: 1, mirror: null };

export function makeDrawing(id = ""): Drawing {
  return { id, name: "", paints: [], frames: [new Uint8Array(cells)], pace: 4, move: "still", speed: 3, backdrop: "dark" };
}

export function isEmpty(drawing: Drawing): boolean {
  return drawing.frames.every((frame) => frame.every((paint) => paint === nothing));
}

export function wrapColumn(x: number): number {
  return ((x % columns) + columns) % columns;
}

// OKLab: how light a colour is, how red or green, how yellow or blue. Equal steps look equal to
// the eye.
function toLab(color: string): [number, number, number] {
  const [red, green, blue] = [1, 3, 5].map((at) => {
    const share = Number.parseInt(color.slice(at, at + 2), 16) / 255;
    return share <= 0.04045 ? share / 12.92 : ((share + 0.055) / 1.055) ** 2.4;
  });
  const long = Math.cbrt(0.4122 * red + 0.5363 * green + 0.0514 * blue);
  const middle = Math.cbrt(0.2119 * red + 0.6807 * green + 0.1074 * blue);
  const short = Math.cbrt(0.0883 * red + 0.2817 * green + 0.63 * blue);
  return [
    0.2105 * long + 0.7936 * middle - 0.0041 * short,
    1.978 * long - 2.4286 * middle + 0.4506 * short,
    0.0259 * long + 0.7828 * middle - 0.8087 * short,
  ];
}

// `vividness` above one takes the colour for a cleaner one than it is: on the lamp a pale green
// that turns grey is no longer a tree.
export function closestOf(colors: readonly string[], color: string, vividness = 1): string {
  const [light, redness, yellowness] = toLab(color);
  const distances = colors.map((other) => {
    const lab = toLab(other);
    return (
      (light - lab[0]) ** 2 +
      2 * (redness * vividness - lab[1]) ** 2 +
      2 * (yellowness * vividness - lab[2]) ** 2
    );
  });
  return colors[distances.indexOf(Math.min(...distances))];
}

// The number of a paint in the drawing. A drawing that has run out of room for paints takes the
// closest one it has.
export function withPaint(paints: readonly string[], color: string): { paints: readonly string[]; paint: number } {
  const known = paints.indexOf(color);
  if (known >= 0) {
    return { paints, paint: known + 1 };
  }
  if (paints.length < paintsMost) {
    return { paints: [...paints, color], paint: paints.length + 1 };
  }
  return { paints, paint: paints.indexOf(closestOf(paints, color)) + 1 };
}

// A drawing without the paints nobody uses any more.
export function withoutSparePaints(drawing: Drawing): Drawing {
  const used = drawing.paints.filter((_, index) => drawing.frames.some((frame) => frame.includes(index + 1)));
  if (used.length === drawing.paints.length) {
    return drawing;
  }
  const renumbered = [nothing, ...drawing.paints.map((color) => used.indexOf(color) + 1)];
  return { ...drawing, paints: used, frames: drawing.frames.map((frame) => frame.map((paint) => renumbered[paint])) };
}

/* ===== PENCIL, PAINT, STAMP ===== */

function twins({ x, y }: Cell, { copies, mirror }: Brush): Cell[] {
  const both = mirror ? [x, 2 * mirror.left + mirror.width - 1 - x] : [x];
  const step = columns / copies;
  return Array.from({ length: copies }, (_, copy) => both.map((at) => ({ x: wrapColumn(at + copy * step), y }))).flat();
}

function lineBetween(from: Cell, to: Cell): Cell[] {
  const steps = Math.max(Math.abs(to.x - from.x), Math.abs(to.y - from.y), 1);
  return Array.from({ length: steps + 1 }, (_, step) => ({
    x: Math.round(from.x + ((to.x - from.x) * step) / steps),
    y: Math.round(from.y + ((to.y - from.y) * step) / steps),
  }));
}

// Everything the brush paints when it stands on a cell.
export function cellsUnder(at: Cell, brush: Brush): Cell[] {
  const { size } = brush;
  const before = Math.floor((size - 1) / 2);
  const own = Array.from({ length: size * size }, (_, index) => ({
    x: at.x - before + (index % size),
    y: at.y - before + Math.floor(index / size),
  }));
  return own.flatMap((cell) => twins(cell, brush));
}

export function drawLine(frame: Frame, from: Cell, to: Cell, brush: Brush, paint: number): Frame {
  const next = frame.slice();
  for (const point of lineBetween(from, to)) {
    for (const { x, y } of cellsUnder(point, brush)) {
      if (y >= 0 && y < rows) {
        next[y * columns + x] = paint;
      }
    }
  }
  return next;
}

export function fillFrom(frame: Frame, start: Cell, brush: Brush, paint: number): Frame {
  const next = frame.slice();
  for (const { x, y } of twins(start, brush)) {
    const old = next[y * columns + x];
    if (old === paint) {
      continue;
    }
    const waiting = [y * columns + x];
    while (waiting.length > 0) {
      const at = waiting.pop() as number;
      if (next[at] !== old) {
        continue;
      }
      next[at] = paint;
      const [column, row] = [at % columns, Math.floor(at / columns)];
      waiting.push(row * columns + wrapColumn(column - 1), row * columns + wrapColumn(column + 1));
      if (row > 0) {
        waiting.push(at - columns);
      }
      if (row < rows - 1) {
        waiting.push(at + columns);
      }
    }
  }
  return next;
}

export function moveBy(frame: Frame, dx: number, dy: number): Frame {
  const next = new Uint8Array(cells);
  frame.forEach((paint, at) => {
    const row = Math.floor(at / columns) + dy;
    if (paint !== nothing && row >= 0 && row < rows) {
      next[row * columns + wrapColumn((at % columns) + dx)] = paint;
    }
  });
  return next;
}

export function putStamp(drawing: Drawing, at: number, stamp: Stamp, centre: Cell, brush: Brush): Drawing {
  let { paints } = drawing;
  const numbers = stamp.colors.map((color) => {
    if (!color) {
      return nothing;
    }
    const found = withPaint(paints, color);
    paints = found.paints;
    return found.paint;
  });
  const frame = drawing.frames[at].slice();
  const [left, top] = [centre.x - Math.floor(stamp.width / 2), centre.y - Math.floor(stamp.height / 2)];
  numbers.forEach((paint, index) => {
    const y = top + Math.floor(index / stamp.width);
    if (paint === nothing || y < 0 || y >= rows) {
      return;
    }
    for (const twin of twins({ x: left + (index % stamp.width), y }, brush)) {
      frame[y * columns + twin.x] = paint;
    }
  });
  return withFrame({ ...drawing, paints }, at, frame);
}

/* ===== FRAMES ===== */

export function withFrame(drawing: Drawing, at: number, frame: Frame): Drawing {
  return { ...drawing, frames: drawing.frames.map((old, index) => (index === at ? frame : old)) };
}

// The next frame starts as a copy of this one: a cartoon is made by changing it a little.
export function withNextFrame(drawing: Drawing, at: number): Drawing {
  const { frames } = drawing;
  return { ...drawing, frames: [...frames.slice(0, at + 1), frames[at], ...frames.slice(at + 1)] };
}

export function withoutFrame(drawing: Drawing, at: number): Drawing {
  return { ...drawing, frames: drawing.frames.filter((_, index) => index !== at) };
}

// What the drawing takes of the lamp: one box for all the frames, so that they stay in their places.
export function boxOf(frames: readonly Frame[]): Box {
  const isTaken = (column: number, row: number): boolean => frames.some((frame) => frame[row * columns + column] !== nothing);
  const everyRow = Array.from({ length: rows }, (_, row) => row);
  const everyColumn = Array.from({ length: columns }, (_, column) => column);
  const takenRows = everyRow.filter((row) => everyColumn.some((column) => isTaken(column, row)));
  if (takenRows.length === 0) {
    return { left: 0, top: 0, width: 1, height: 1 };
  }
  const takenColumns = everyColumn.filter((column) => everyRow.some((row) => isTaken(column, row)));
  // The box begins after the longest gap round the lamp: a fish that lies over the seam is still
  // one small fish.
  const nextTo = (index: number): number => takenColumns[(index + 1) % takenColumns.length];
  const gaps = takenColumns.map((column, index) => wrapColumn(nextTo(index) - column - 1));
  const gap = Math.max(...gaps);
  const left = nextTo(gaps.lastIndexOf(gap));
  const top = takenRows[0];
  return { left, top, width: columns - gap, height: takenRows[takenRows.length - 1] - top + 1 };
}
