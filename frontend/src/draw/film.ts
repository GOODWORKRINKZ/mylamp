// The strip of frames under the board: a cartoon, picture by picture.

import { paintSmall } from "./boardCanvas";
import { framesMost, type Drawing, type Frame } from "./drawing";
import { drawIcons } from "./drawMarkup";
import { pixelsOf } from "./drawingProgram";

export type FilmOptions = {
  onChoose: (at: number) => void;
  onAdd: () => void;
  onRemove: (at: number) => void;
};

export class Film {
  private shown: { drawing: Drawing; at: number } | null = null;
  private pictures: HTMLCanvasElement[] = [];

  constructor(private readonly place: HTMLElement, private readonly options: FilmOptions) {
    place.addEventListener("click", (event) => {
      const target = event.target instanceof Element ? event.target : null;
      const remove = target?.closest<HTMLElement>("[data-remove-frame]");
      const frame = target?.closest<HTMLElement>("[data-frame]");
      if (remove) {
        this.options.onRemove(Number(remove.dataset.removeFrame));
      } else if (frame) {
        this.options.onChoose(Number(frame.dataset.frame));
      } else if (target?.closest("[data-add-frame]")) {
        this.options.onAdd();
      }
    });
  }

  show(drawing: Drawing, at: number): void {
    const before = this.shown;
    this.shown = { drawing, at };
    if (!before || before.at !== at || before.drawing.frames.length !== drawing.frames.length) {
      this.build(drawing, at);
      return;
    }
    drawing.frames.forEach((frame, index) => {
      if (frame !== before.drawing.frames[index] || drawing.paints !== before.drawing.paints) {
        this.paint(drawing, frame, index);
      }
    });
  }

  private build(drawing: Drawing, at: number): void {
    const { frames } = drawing;
    const canRemove = frames.length > 1;
    this.place.innerHTML = `${frames
      .map(
        (_, index) => `
          <span class="draw-frame${index === at ? " draw-frame--chosen" : ""}">
            <button class="draw-frame__open" type="button" data-frame="${index}" aria-label="Кадр ${index + 1}" aria-pressed="${index === at}">
              <canvas width="32" height="16"></canvas><span>${index + 1}</span>
            </button>
            ${
              canRemove && index === at
                ? `<button class="draw-frame__remove" type="button" data-remove-frame="${index}" aria-label="Убрать кадр ${index + 1}" title="Убрать кадр">${drawIcons.cross}</button>`
                : ""
            }
          </span>`,
      )
      .join("")}
      <button class="draw-frame__add" type="button" data-add-frame title="Ещё кадр: копия этого, поправь её немного"${
        frames.length < framesMost ? "" : " disabled"
      }>${drawIcons.plus}<span>Ещё кадр</span></button>`;
    this.pictures = Array.from(this.place.querySelectorAll("canvas"));
    frames.forEach((frame, index) => this.paint(drawing, frame, index));
    this.showChosen();
  }

  // Moves the strip only: scrollIntoView() would take the whole page along.
  private showChosen(): void {
    const chosen = this.place.querySelector<HTMLElement>(".draw-frame--chosen");
    if (!chosen) {
      return;
    }
    const strip = this.place.getBoundingClientRect();
    const { left, right } = chosen.getBoundingClientRect();
    // The button for one more frame stays within reach too.
    const room = chosen.offsetWidth;
    if (left < strip.left) {
      this.place.scrollLeft -= strip.left - left;
    } else if (right + room > strip.right) {
      this.place.scrollLeft += right + room - strip.right;
    }
  }

  private paint(drawing: Drawing, frame: Frame, index: number): void {
    paintSmall(this.pictures[index], pixelsOf(drawing, frame));
  }
}
