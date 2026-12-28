// Ready pictures: the emoji every phone and computer already has, drawn with a few lights.

import { closestOf, type Stamp } from "./drawing";
import { pots, shades } from "./paints";

export const stampPictures: readonly string[] = [
  ..."🐱🐶🐟🐠🐙🐳🐭🐸🐵🦊🦁🦄🦋🐝🐞🐢🌸🌻🌳🍄🍎🍓🍌🍦🚗🚀⛵🏠⭐💛🌙🌞🌈⛄🎄🎁👻🤖😀😎💩👑⚽🎈",
];

export const stampSizes: ReadonlyArray<{ size: number; name: string }> = [
  { size: 8, name: "Маленький" },
  { size: 12, name: "Средний" },
  { size: 16, name: "Большой" },
];

const sheet = 192;
const stampColors = [...pots.map(({ color }) => color), ...shades];
// An eye or a mouth is small and dark, and without them a cat is a blot.
const darkCounts = 2;
const darkest = 145;
const vividness = 1.6;
const litShare = 0.45;

type Edges = { left: number; top: number; right: number; bottom: number };

function edgesOf(pixels: Uint8ClampedArray, width: number): Edges | null {
  const edges: Edges = { left: width, top: pixels.length, right: -1, bottom: -1 };
  for (let at = 0; at * 4 < pixels.length; at += 1) {
    if (pixels[at * 4 + 3] >= 40) {
      const [x, y] = [at % width, Math.floor(at / width)];
      edges.left = Math.min(edges.left, x);
      edges.top = Math.min(edges.top, y);
      edges.right = Math.max(edges.right, x);
      edges.bottom = y;
    }
  }
  return edges.right < 0 ? null : edges;
}

function toHex(channels: number[]): string {
  return `#${channels.map((channel) => channel.toString(16).padStart(2, "0")).join("")}`;
}

function isDark(color: string): boolean {
  const channels = [1, 3, 5].map((at) => Number.parseInt(color.slice(at, at + 2), 16));
  return Math.max(...channels) < darkest;
}

// The paint a point of a picture is closest to. Neighbours are often of one colour.
function makePalette(): (red: number, green: number, blue: number) => string {
  const known = new Map<number, string>();
  return (red, green, blue) => {
    const key = ((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3);
    const found = known.get(key) ?? closestOf(stampColors, toHex([red, green, blue]), vividness);
    known.set(key, found);
    return found;
  };
}

// Every light takes the paint there is most of in its piece of the picture, or stays off when the
// piece is mostly empty. `pixels` are RGBA; null when there is nothing in them.
export function pixelate(pixels: Uint8ClampedArray, width: number, size: number): Stamp | null {
  const edges = edgesOf(pixels, width);
  if (!edges) {
    return null;
  }
  const [wide, tall] = [edges.right - edges.left + 1, edges.bottom - edges.top + 1];
  const piece = Math.max(wide, tall) / size;
  const stamp: Stamp = {
    width: Math.max(1, Math.round(wide / piece)),
    height: Math.max(1, Math.round(tall / piece)),
    colors: [],
  };
  const paintOf = makePalette();
  const edgeAt = (start: number, length: number, count: number, index: number): number =>
    Math.floor(start + (index * length) / count);
  for (let row = 0; row < stamp.height; row += 1) {
    for (let column = 0; column < stamp.width; column += 1) {
      const votes = new Map<string, number>();
      let points = 0;
      let covered = 0;
      const [top, bottom] = [row, row + 1].map((index) => edgeAt(edges.top, tall, stamp.height, index));
      const [left, right] = [column, column + 1].map((index) => edgeAt(edges.left, wide, stamp.width, index));
      for (let y = top; y < Math.max(bottom, top + 1); y += 1) {
        for (let x = left; x < Math.max(right, left + 1); x += 1) {
          const at = (y * width + x) * 4;
          points += 1;
          if (pixels[at + 3] >= 128) {
            const paint = paintOf(pixels[at], pixels[at + 1], pixels[at + 2]);
            covered += 1;
            votes.set(paint, (votes.get(paint) ?? 0) + (isDark(paint) ? darkCounts : 1));
          }
        }
      }
      const [winner] = [...votes].sort(([, one], [, other]) => other - one)[0] ?? [null];
      stamp.colors.push(covered / points < litShare ? null : winner);
    }
  }
  return stamp;
}

const made = new Map<string, Stamp | null>();

export function makeStamp(picture: string, size: number): Stamp | null {
  const key = `${size} ${picture}`;
  if (!made.has(key)) {
    made.set(key, drawStamp(picture, size));
  }
  return made.get(key) ?? null;
}

function drawStamp(picture: string, size: number): Stamp | null {
  const canvas = document.createElement("canvas");
  [canvas.width, canvas.height] = [sheet, sheet];
  const context = canvas.getContext("2d");
  if (!context) {
    return null;
  }
  context.fillStyle = "#ffffff";
  context.font = `${Math.round(sheet * 0.7)}px "Segoe UI Emoji", "Apple Color Emoji", "Noto Color Emoji", sans-serif`;
  context.textAlign = "center";
  context.textBaseline = "middle";
  context.fillText(picture, sheet / 2, sheet / 2);
  return pixelate(context.getImageData(0, 0, sheet, sheet).data, sheet, size);
}
