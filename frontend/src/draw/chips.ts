// The choices of a movement and a backdrop: each one plays what it does, so it can be chosen by
// somebody who does not read yet.

import type { Player } from "../lux/scene";
import { backdrops } from "./backdrops";
import { paintSmall } from "./boardCanvas";
import { cells, columns, makeDrawing, type Drawing } from "./drawing";
import { playDrawing } from "./drawingProgram";
import { moves } from "./moves";

const heart = [".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."];
const heartPlace = { left: 12, top: 5 };

function drawHeart(): Drawing {
  const frame = new Uint8Array(cells);
  heart.forEach((line, row) => {
    [...line].forEach((letter, column) => {
      frame[(heartPlace.top + row) * columns + heartPlace.left + column] = letter === "#" ? 1 : 0;
    });
  });
  return { ...makeDrawing(), paints: ["#ff2d55"], frames: [frame] };
}

export type ChipKind = "move" | "backdrop";

export class Chips {
  private readonly pictures: Array<{ canvas: HTMLCanvasElement; play: Player }> = [];

  constructor(private readonly place: HTMLElement, onChoose: (kind: ChipKind, id: string) => void) {
    const sample = drawHeart();
    const players: Record<ChipKind, Map<string, Player>> = {
      move: new Map(moves.map(({ id }) => [id, playDrawing({ ...sample, move: id })])),
      backdrop: new Map(backdrops.map(({ id }) => [id, playDrawing({ ...makeDrawing(), backdrop: id })])),
    };
    for (const kind of ["move", "backdrop"] as const) {
      place.querySelectorAll<HTMLElement>(`[data-${kind}]`).forEach((chip) => {
        const id = chip.dataset[kind] ?? "";
        const canvas = chip.querySelector("canvas");
        const play = players[kind].get(id);
        if (canvas && play) {
          this.pictures.push({ canvas, play });
        }
        chip.addEventListener("click", () => onChoose(kind, id));
      });
    }
  }

  choose({ move, backdrop }: Drawing): void {
    for (const [kind, chosen] of Object.entries({ move, backdrop })) {
      this.place.querySelectorAll<HTMLElement>(`[data-${kind}]`).forEach((chip) => {
        chip.setAttribute("aria-pressed", String(chip.dataset[kind] === chosen));
      });
    }
  }

  play(seconds: number): void {
    for (const { canvas, play } of this.pictures) {
      paintSmall(canvas, play(seconds));
    }
  }
}
