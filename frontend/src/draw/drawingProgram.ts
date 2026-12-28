// A drawing as a program in Lux and back. The program is the only form a drawing is kept in: the
// lamp plays it, the page opens it again, and whoever is curious can read how it is made.

import { frameBytes, playScene, writeScene, type Player, type Scene, type Sprite } from "../lux/scene";
import { backdrops, findBackdrop } from "./backdrops";
import { boxOf, cells, columns, makeDrawing, rows, withoutSparePaints, type Box, type Drawing, type Frame } from "./drawing";
import { findMove, moves, speeds } from "./moves";

const letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
const nameMost = 40;

// What the program does not say in the words of Lux.
type Note = Pick<Drawing, "pace" | "move" | "speed" | "backdrop"> & { x: number; y: number };

function spriteOf({ frames, paints }: Drawing, { left, top, width, height }: Box): Sprite {
  const lineAt = (frame: Frame, row: number): string =>
    Array.from({ length: width }, (_, column) => {
      const paint = frame[(top + row) * columns + ((left + column) % columns)];
      return paint === 0 ? "." : letters[paint - 1];
    }).join("");
  return {
    name: "drawing",
    frames: frames.map((frame) => Array.from({ length: height }, (_, row) => lineAt(frame, row))),
    paints: Object.fromEntries(paints.map((color, index) => [letters[index], color])),
  };
}

// A clean sheet is a picture too: a program without a single layer means "the lamp is off".
const cleanSheet: Scene = {
  sprites: [{ name: "dot", frames: [["#"]] }],
  layers: [{ name: "sheet", use: "dot", color: "rgb(0, 0, 0)" }],
};

export function sceneOf(drawing: Drawing): Scene {
  const box = boxOf(drawing.frames);
  const { sprites, layers } = findBackdrop(drawing.backdrop);
  if (drawing.paints.length === 0) {
    return layers.length > 0 ? { sprites, layers } : cleanSheet;
  }
  const settings = findMove(drawing.move).settings(box, speeds[drawing.speed - 1] ?? 1);
  return {
    sprites: [...sprites, spriteOf(drawing, box)],
    layers: [
      ...layers,
      {
        name: "drawing",
        use: "drawing",
        x: String(box.left),
        y: String(box.top),
        ...(drawing.frames.length > 1 ? { frame: `t * ${drawing.pace}` } : {}),
        ...settings,
      },
    ],
  };
}

export function playDrawing(drawing: Drawing): Player {
  return playScene(sceneOf(withoutSparePaints(drawing)));
}

// One still frame, the way it is being drawn: without the backdrop and the movement.
export function pixelsOf({ paints }: Drawing, frame: Frame): Uint8ClampedArray {
  const pixels = new Uint8ClampedArray(frameBytes);
  frame.forEach((paint, at) => {
    if (paint > 0) {
      const color = Number.parseInt(paints[paint - 1].slice(1), 16);
      pixels.set([(color >> 16) & 255, (color >> 8) & 255, color & 255], at * 3);
    }
  });
  return pixels;
}

export function cleanName(name: string): string {
  return name.replace(/["\\\s\u0000-\u001f]+/g, " ").trim().slice(0, nameMost).trim();
}

export function writeDrawing(anyDrawing: Drawing): string {
  const drawing = withoutSparePaints(anyDrawing);
  const { left, top } = boxOf(drawing.frames);
  const { pace, move, speed, backdrop } = drawing;
  const note: Note = { pace, move, speed, backdrop, x: left, y: top };
  return [
    `effect "${cleanName(drawing.name) || "Рисунок"}"`,
    "",
    "// Нарисовано на странице лампы. По этой строке она откроет рисунок снова:",
    `// рисунок ${JSON.stringify(note)}`,
    "",
    writeScene(sceneOf(drawing)),
    "",
  ].join("\n");
}

function readFrame(lines: string[], { x, y }: Note): Frame {
  const frame = new Uint8Array(cells);
  lines.slice(0, rows - y).forEach((line, row) => {
    [...line].slice(0, columns).forEach((letter, column) => {
      frame[(y + row) * columns + ((x + column) % columns)] = letters.indexOf(letter) + 1;
    });
  });
  return frame;
}

function within(value: unknown, low: number, high: number, otherwise: number): number {
  return typeof value === "number" && Number.isFinite(value) ? Math.min(high, Math.max(low, Math.round(value))) : otherwise;
}

function readNote(source: string): Note | null {
  const [, text] = /^\/\/ рисунок (\{.*\})\s*$/m.exec(source) ?? [];
  if (!text) {
    return null;
  }
  try {
    const note = JSON.parse(text) as Record<string, unknown>;
    const { pace, speed } = makeDrawing();
    return {
      pace: within(note.pace, 1, 12, pace),
      speed: within(note.speed, 1, speeds.length, speed),
      move: moves.find(({ id }) => id === note.move)?.id ?? moves[0].id,
      backdrop: backdrops.find(({ id }) => id === note.backdrop)?.id ?? backdrops[0].id,
      x: within(note.x, 0, columns - 1, 0),
      y: within(note.y, 0, rows - 1, 0),
    };
  } catch {
    return null;
  }
}

function toHex(channels: string): string {
  return `#${channels
    .split(",")
    .map((channel) => Number(channel).toString(16).padStart(2, "0"))
    .join("")}`;
}

// null: the program was not written by the drawing page.
export function readDrawing(source: string): Drawing | null {
  const text = source.replace(/\r/g, "");
  const note = readNote(text);
  if (!note) {
    return null;
  }
  const [, name = ""] = /^\s*effect\s+"([^"\n]*)"/m.exec(text) ?? [];
  const [, palette = ""] = /^palette drawing_paints \{\n([^}]*)\}/m.exec(text) ?? [];
  const [, sprite = ""] = /^sprite drawing palette drawing_paints \{\n([\s\S]*?)^layer /m.exec(text) ?? [];
  const colors = new Map(
    [...palette.matchAll(/^\s*(\w) = rgb\((\d+, \d+, \d+)\)$/gm)].map(([, letter, channels]) => [letter, toHex(channels)]),
  );
  const bitmaps = [...sprite.matchAll(/^\s*bitmap """\n([\s\S]*?)\n\s*"""/gm)];
  const { pace, move, speed, backdrop } = note;
  return withoutSparePaints({
    ...makeDrawing(),
    name,
    pace,
    move,
    speed,
    backdrop,
    paints: [...letters].slice(0, colors.size).map((letter) => colors.get(letter) ?? "#ffffff"),
    ...(bitmaps.length > 0
      ? { frames: bitmaps.map(([, lines]) => readFrame(lines.split("\n").map((line) => line.trim()), note)) }
      : {}),
  });
}
