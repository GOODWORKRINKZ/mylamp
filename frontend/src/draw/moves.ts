// The ways a drawing can move without being drawn anew: each one is a few settings of a layer.

import type { Layer } from "../lux/scene";
import { rows, type Box } from "./drawing";

export type Move = {
  id: string;
  name: string;
  settings: (box: Box, pace: number) => Partial<Layer>;
};

// From a snail to a hare.
export const speeds = [0.35, 0.6, 1, 1.7, 2.8] as const;

function short(value: number): string {
  return String(Math.round(value * 100) / 100);
}

export const moves: readonly Move[] = [
  { id: "still", name: "Стоит", settings: () => ({}) },
  // The fish, the car and the boat among the emoji all look to the left.
  {
    id: "left",
    name: "← Плывёт",
    settings: ({ left }, pace) => ({ x: `${left} - t * ${short(5 * pace)}`, smooth: true }),
  },
  {
    id: "right",
    name: "Плывёт →",
    settings: ({ left }, pace) => ({ x: `${left} + t * ${short(5 * pace)}`, smooth: true }),
  },
  {
    id: "wave",
    name: "Ныряет",
    settings: ({ left, top }, pace) => ({
      x: `${left} - t * ${short(5 * pace)}`,
      y: `${top} + 2.5 * sin(t * ${short(2.5 * pace)})`,
      smooth: true,
    }),
  },
  {
    id: "stroll",
    name: "Туда-сюда",
    settings: ({ left }, pace) => ({ x: `${left} + 6 * sin(t * ${short(1.2 * pace)})`, smooth: true }),
  },
  {
    id: "jump",
    name: "Прыгает",
    settings: ({ top }, pace) => ({
      y: `${top} - ${Math.min(6, Math.max(3, top))} * abs(sin(t * ${short(3 * pace)}))`,
      smooth: true,
    }),
  },
  {
    id: "sway",
    name: "Качается",
    settings: (_, pace) => ({ rotation: `0.4 * sin(t * ${short(3 * pace)})`, smooth: true }),
  },
  {
    id: "spin",
    name: "Крутится",
    settings: (_, pace) => ({ rotation: `t * ${short(2 * pace)}`, smooth: true }),
  },
  {
    id: "fall",
    name: "Падает",
    settings: ({ top, height }, pace) => ({
      y: `(${top + height} + t * ${short(5 * pace)}) % ${rows + height} - ${height}`,
      smooth: true,
    }),
  },
  {
    id: "rise",
    name: "Взлетает",
    settings: ({ top, height }, pace) => ({
      y: `${rows} - (${rows - top} + t * ${short(5 * pace)}) % ${rows + height}`,
      smooth: true,
    }),
  },
  {
    id: "breathe",
    name: "Дышит",
    settings: (_, pace) => ({ alpha: `0.6 + 0.4 * sin(t * ${short(2.5 * pace)})` }),
  },
  {
    id: "blink",
    name: "Мигает",
    settings: (_, pace) => ({ visible: `step(0.4, fract(t * ${short(1.2 * pace)}))` }),
  },
];

export function findMove(id: string): Move {
  return moves.find((move) => move.id === id) ?? moves[0];
}
