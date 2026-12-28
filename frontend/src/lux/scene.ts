// A picture as data: the same scene is written down as a program for the lamp and played in the
// browser, so what the page shows is what the lamp will show.

import { columns, readExpression, rows, type Expression, type Moment } from "./expression";

export type Sprite = {
  name: string;
  // Rows of letters: "." lets through what is behind, "#" takes the colour of the layer, any
  // other letter is one of the paints.
  frames: string[][];
  paints?: Record<string, string>;
};

export type Layer = {
  name: string;
  use: string;
  // Drawn this many times, `k` tells the times apart.
  times?: number;
  color?: string;
  x?: string;
  y?: string;
  scale?: number;
  rotation?: string;
  alpha?: string;
  frame?: string;
  visible?: string;
  smooth?: boolean;
};

export type Scene = {
  sprites: Sprite[];
  layers: Layer[];
};

export type Rgb = [number, number, number];

export const frameBytes = columns * rows * 3;

const layerSettings = ["x", "y", "scale", "rotation", "alpha", "frame", "visible"] as const;

export function readHexColor(color: string): Rgb {
  const value = Number.parseInt(color.slice(1), 16);
  return [(value >> 16) & 255, (value >> 8) & 255, value & 255];
}

/* ===== THE PROGRAM ===== */

function indent(lines: string[]): string[] {
  return lines.map((line) => `  ${line}`);
}

function writeSprite({ name, frames, paints }: Sprite): string[] {
  const bitmap = (lines: string[]): string[] => ['bitmap """', ...lines, '"""'];
  const body =
    frames.length === 1
      ? bitmap(frames[0])
      : frames.flatMap((lines, index) => [`frame f${index + 1} {`, ...indent(bitmap(lines)), "}"]);
  if (!paints) {
    return [`sprite ${name} {`, ...indent(body), "}", ""];
  }
  const colors = Object.entries(paints).map(([letter, color]) => `${letter} = rgb(${readHexColor(color).join(", ")})`);
  return [
    `palette ${name}_paints {`,
    ...indent(colors),
    "}",
    "",
    `sprite ${name} palette ${name}_paints {`,
    ...indent(body),
    "}",
    "",
  ];
}

function writeLayer(layer: Layer): string[] {
  const settings = layerSettings
    .filter((setting) => layer[setting] !== undefined)
    .map((setting) => `${setting} = ${layer[setting]}`);
  const lines = [
    `layer ${layer.name} {`,
    ...indent([
      `use ${layer.use}`,
      ...(layer.color ? [`color ${layer.color}`] : []),
      ...settings,
      ...(layer.smooth ? ["smooth = 1"] : []),
    ]),
    "}",
  ];
  if (!layer.times) {
    return [...lines, ""];
  }
  return [`for k = 0; k < ${layer.times}; k = k + 1 {`, ...indent(lines), "}", ""];
}

export function writeScene({ sprites, layers }: Scene): string {
  return [...sprites.flatMap(writeSprite), ...layers.flatMap(writeLayer), "clock {", "  enabled = 0", "}"].join("\n");
}

/* ===== THE PICTURE ===== */

type Paint = Rgb | null;
type Dot = { column: number; row: number; paint: Paint };

type PlayedLayer = {
  times: number;
  frames: Dot[][];
  width: number;
  height: number;
  scale: number;
  smooth: boolean;
  color: ((moment: Moment) => Rgb) | null;
  settings: Record<"x" | "y" | "rotation" | "alpha" | "frame" | "visible", Expression | null>;
};

function toChannel(value: number): number {
  return Math.min(255, Math.max(0, Math.round(value)));
}

function hsvToRgb(hue: number, saturation: number, value: number): Rgb {
  const place = (hue / 60 - Math.floor(hue / 360) * 6) % 6;
  const channel = (shift: number): number => {
    const from = (shift + place) % 6;
    return toChannel(255 * (value - value * saturation * Math.max(0, Math.min(from, 4 - from, 1))));
  };
  return [channel(5), channel(3), channel(1)];
}

function splitArguments(text: string): string[] {
  const parts = [""];
  let depth = 0;
  for (const letter of text) {
    depth += letter === "(" ? 1 : letter === ")" ? -1 : 0;
    if (letter === "," && depth === 0) {
      parts.push("");
    } else {
      parts[parts.length - 1] += letter;
    }
  }
  return parts;
}

function readColor(text: string): (moment: Moment) => Rgb {
  const model = text.slice(0, 3);
  const [first, second, third] = splitArguments(text.slice(4, -1)).map(readExpression);
  const clamped = (value: number): number => Math.min(1, Math.max(0, value));
  return model === "hsv"
    ? (moment) => hsvToRgb(first(moment), clamped(second(moment)), clamped(third(moment)))
    : (moment) => [toChannel(first(moment)), toChannel(second(moment)), toChannel(third(moment))];
}

function readDots(sprite: Sprite): Dot[][] {
  return sprite.frames.map((lines) =>
    lines.flatMap((line, row) =>
      [...line].flatMap((letter, column) =>
        letter === "." ? [] : [{ column, row, paint: sprite.paints?.[letter] ? readHexColor(sprite.paints[letter]) : null }],
      ),
    ),
  );
}

function prepareLayer(layer: Layer, sprites: Sprite[]): PlayedLayer {
  const sprite = sprites.find(({ name }) => name === layer.use);
  if (!sprite) {
    throw new Error(`No sprite ${layer.use}`);
  }
  const read = (text: string | undefined): Expression | null => (text === undefined ? null : readExpression(text));
  return {
    times: layer.times ?? 1,
    frames: readDots(sprite),
    width: sprite.frames[0][0].length,
    height: sprite.frames[0].length,
    scale: layer.scale ?? 1,
    smooth: Boolean(layer.smooth),
    color: layer.color ? readColor(layer.color) : null,
    settings: {
      x: read(layer.x),
      y: read(layer.y),
      rotation: read(layer.rotation),
      alpha: read(layer.alpha),
      frame: read(layer.frame),
      visible: read(layer.visible),
    },
  };
}

function wrapColumn(x: number): number {
  return ((x % columns) + columns) % columns;
}

function blend(pixels: Uint8ClampedArray, x: number, y: number, color: Rgb, alpha: number): void {
  const at = (y * columns + x) * 3;
  for (let channel = 0; channel < 3; channel += 1) {
    pixels[at + channel] += (color[channel] - pixels[at + channel]) * alpha;
  }
}

// How much of a dot falls on each of the four cells it lies on.
function spread(x: number, y: number): Array<[number, number, number]> {
  const [column, row] = [Math.floor(x), Math.floor(y)];
  const [right, down] = [x - column, y - row];
  return [
    [column, row, (1 - right) * (1 - down)],
    [column + 1, row, right * (1 - down)],
    [column, row + 1, (1 - right) * down],
    [column + 1, row + 1, right * down],
  ];
}

type Coverage = { weight: number; color: Rgb };

function drawPass(layer: PlayedLayer, pixels: Uint8ClampedArray, t: number, k: number): void {
  const { settings, scale, smooth, width, height } = layer;
  const moment: Moment = { t, x: 0, y: 0, k };
  const value = (setting: Expression | null, otherwise: number): number => (setting ? setting(moment) : otherwise);
  const alpha = Math.min(1, value(settings.alpha, 1));
  if (alpha <= 0 || value(settings.visible, 1) <= 0) {
    return;
  }

  const place = smooth ? (at: number): number => at : Math.round;
  const left = place(wrapColumn(value(settings.x, 0)));
  const top = place(value(settings.y, 0));
  const turn = value(settings.rotation, 0);
  const [cos, sin] = [Math.cos(turn), Math.sin(turn)];
  const [middleX, middleY] = [(width * scale) / 2, (height * scale) / 2];
  const count = layer.frames.length;
  const dots = layer.frames[((Math.floor(value(settings.frame, 0)) % count) + count) % count];

  const colorAt = (paint: Paint, x: number, y: number): Rgb =>
    paint ?? layer.color?.({ t, x, y, k }) ?? [255, 255, 255];
  const covered = new Map<number, Coverage>();
  const put = (x: number, y: number, paint: Paint): void => {
    if (!smooth) {
      const [column, row] = [wrapColumn(Math.round(x)), Math.round(y)];
      if (row >= 0 && row < rows) {
        blend(pixels, column, row, colorAt(paint, column, row), alpha);
      }
      return;
    }
    for (const [at, row, weight] of spread(x, y)) {
      if (weight < 0.002 || row < 0 || row >= rows) {
        continue;
      }
      const column = wrapColumn(at);
      const color = colorAt(paint, column, row);
      const cell = covered.get(row * columns + column) ?? { weight: 0, color: [0, 0, 0] };
      covered.set(row * columns + column, {
        weight: cell.weight + weight,
        color: [
          cell.color[0] + color[0] * weight,
          cell.color[1] + color[1] * weight,
          cell.color[2] + color[2] * weight,
        ],
      });
    }
  };

  for (const { column, row, paint } of dots) {
    for (let step = 0; step < scale * scale; step += 1) {
      const x = column * scale + (step % scale);
      const y = row * scale + Math.floor(step / scale);
      if (turn === 0) {
        put(left + x, top + y, paint);
        continue;
      }
      const [offsetX, offsetY] = [x + 0.5 - middleX, y + 0.5 - middleY];
      put(
        left + middleX + offsetX * cos - offsetY * sin - 0.5,
        top + middleY + offsetX * sin + offsetY * cos - 0.5,
        paint,
      );
    }
  }

  covered.forEach(({ weight, color }, at) => {
    const own: Rgb = [color[0] / weight, color[1] / weight, color[2] / weight];
    blend(pixels, at % columns, Math.floor(at / columns), own, Math.min(1, weight) * alpha);
  });
}

// 16 rows of 32 columns of RGB, the layout of GET /api/frame.
export type Player = (t: number) => Uint8ClampedArray;

export function playScene({ sprites, layers }: Scene): Player {
  const played = layers.map((layer) => prepareLayer(layer, sprites));
  return (t) => {
    const pixels = new Uint8ClampedArray(frameBytes);
    for (const layer of played) {
      for (let k = 0; k < layer.times; k += 1) {
        drawPass(layer, pixels, t, k);
      }
    }
    return pixels;
  };
}
