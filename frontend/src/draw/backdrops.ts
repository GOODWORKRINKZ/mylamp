// What is behind a drawing. All of it is dim: the drawing has to stand out.

import type { Layer, Scene, Sprite } from "../lux/scene";

export type Backdrop = { id: string; name: string } & Scene;

// Two dots, sixteen times larger: the whole lamp.
const wall: Sprite = { name: "wall", frames: [["##"]] };
const dot: Sprite = { name: "dot", frames: [["#"]] };
const cloud: Sprite = { name: "cloud", frames: [["..###....", ".#######.", "#########"]] };

function paintedWall(color: string): Layer {
  return { name: "backdrop", use: "wall", color, scale: 16 };
}

const seaWave = "sin(ny * 9 - t * 1.3 + 1.4 * sin(nx * 4 * pi + t * 0.8))";
const flame = "clamp(1.9 * ny - 1.3 * noise(3 * cos(nx * 2 * pi), 3 * sin(nx * 2 * pi), t * 1.4 + ny * 3), 0, 1)";

export const backdrops: readonly Backdrop[] = [
  { id: "dark", name: "Темно", sprites: [], layers: [] },
  {
    id: "night",
    name: "Ночь",
    sprites: [wall, dot],
    layers: [
      paintedWall("rgb(3 + 6 * ny, 4 + 5 * ny, 20 + 28 * ny)"),
      {
        name: "star",
        use: "dot",
        times: 18,
        color: "rgb(255, 236, 190)",
        x: "k * 19",
        y: "(k * 5) % 14",
        alpha: "0.12 + 0.8 * pow(0.5 + 0.5 * sin(t * 1.5 + k * 2.4), 3)",
      },
    ],
  },
  {
    id: "sea",
    name: "Море",
    sprites: [wall, dot],
    layers: [
      paintedWall(`rgb(0, 24 + 18 * ${seaWave}, 84 + 46 * ${seaWave})`),
      {
        name: "bubble",
        use: "dot",
        times: 7,
        color: "rgb(150, 220, 255)",
        x: "k * 11 + sin(t * 2 + k)",
        y: "17 - (t * (1.6 + 0.4 * (k % 3)) + k * 5) % 19",
        alpha: "0.55",
        smooth: true,
      },
    ],
  },
  {
    id: "meadow",
    name: "Поляна",
    sprites: [wall, cloud],
    layers: [
      paintedWall("rgb(if(y > 12, 12, 16 + 3 * y), if(y > 12, 150 - 20 * (y - 13), 56 + 6 * y), if(y > 12, 6, 130))"),
      {
        name: "cloud",
        use: "cloud",
        times: 2,
        color: "rgb(210, 225, 255)",
        x: "k * 17 + t * 0.8",
        y: "1 + k * 3",
        alpha: "0.55",
        smooth: true,
      },
    ],
  },
  {
    id: "snow",
    name: "Снег",
    sprites: [wall, dot],
    layers: [
      paintedWall("rgb(if(y > 14, 90, 4), if(y > 14, 110, 8 + 8 * ny), if(y > 14, 150, 28 + 24 * ny))"),
      {
        name: "flake",
        use: "dot",
        times: 22,
        color: "rgb(255, 255, 255)",
        x: "k * 13 + 1.2 * sin(t + k)",
        y: "(t * (1.6 + 0.5 * (k % 3)) + k * 5) % 17 - 1",
        alpha: "0.4 + 0.2 * (k % 3)",
        smooth: true,
      },
    ],
  },
  {
    id: "rainbow",
    name: "Радуга",
    sprites: [wall],
    layers: [paintedWall("hsv(nx * 360 + y * 9 - t * 40, 1, 0.36)")],
  },
  {
    id: "space",
    name: "Космос",
    sprites: [wall, dot],
    layers: [
      paintedWall(
        "rgb(18 + 16 * sin(nx * 4 * pi + t * 0.4 + ny * 4), 0, 34 + 24 * sin(nx * 2 * pi - t * 0.3 + ny * 5))",
      ),
      {
        name: "star",
        use: "dot",
        times: 20,
        color: "rgb(220, 230, 255)",
        x: "k * 13 - t * (2 + 2 * (k % 4))",
        y: "(k * 5) % 16",
        alpha: "0.25 + 0.2 * (k % 4)",
        smooth: true,
      },
    ],
  },
  {
    id: "fire",
    name: "Огонь",
    sprites: [wall],
    layers: [paintedWall(`rgb(230 * ${flame}, 90 * pow(${flame}, 2), 10 * pow(${flame}, 4))`)],
  },
  {
    id: "disco",
    name: "Дискотека",
    sprites: [wall],
    layers: [paintedWall("hsv(floor(x / 4) * 67 + floor(y / 4) * 110 + floor(t * 2.5) * 83, 1, 0.34)")],
  },
];

export function findBackdrop(id: string): Backdrop {
  return backdrops.find((backdrop) => backdrop.id === id) ?? backdrops[0];
}
