// The drawing in work, the frame being drawn, and the way back.

import type { Drawing, Frame } from "./drawing";

const stepsKept = 80;

type Step = { drawing: Drawing; at: number };

export class Board {
  private past: Step[] = [];
  private future: Step[] = [];
  private before: Step | null = null;

  constructor(private step: Step, private readonly onChange: () => void) {}

  get drawing(): Drawing {
    return this.step.drawing;
  }

  // The number of the frame being drawn.
  get at(): number {
    return this.step.at;
  }

  get frame(): Frame {
    return this.step.drawing.frames[this.step.at];
  }

  get canUndo(): boolean {
    return this.past.length > 0;
  }

  get canRedo(): boolean {
    return this.future.length > 0;
  }

  // Everything between begin() and finish() is taken back by one undo: a line is one step however
  // long it is.
  begin(): void {
    this.finish();
    this.before = this.step;
  }

  put(drawing: Drawing, at = this.at): void {
    this.step = { drawing, at: Math.min(Math.max(0, at), drawing.frames.length - 1) };
    this.onChange();
  }

  finish(): void {
    if (this.before && this.before.drawing !== this.step.drawing) {
      this.past = [...this.past, this.before].slice(-stepsKept);
      this.future = [];
    }
    this.before = null;
  }

  change(drawing: Drawing, at = this.at): void {
    this.begin();
    this.put(drawing, at);
    this.finish();
    this.onChange();
  }

  turnTo(at: number): void {
    this.finish();
    this.put(this.drawing, at);
  }

  undo(): void {
    this.finish();
    const back = this.past.pop();
    if (back) {
      this.future.push(this.step);
      this.put(back.drawing, back.at);
    }
  }

  redo(): void {
    this.finish();
    const forward = this.future.pop();
    if (forward) {
      this.past.push(this.step);
      this.put(forward.drawing, forward.at);
    }
  }
}
