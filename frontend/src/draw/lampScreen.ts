// Shows on the lamp what is being drawn. The lamp takes one program at a time, so a drawing that
// has changed meanwhile waits for the answer, and of several only the last one goes.

import { askLamp, codeOf, pause } from "../ui/lampApi";

const patienceMs = 6000;
const restMs = 120;
const restAfterTroubleMs = 1500;

export type LampScreenOptions = {
  headers: () => Record<string, string>;
  // "" when the lamp shows the drawing, otherwise the code of what went wrong.
  onAnswer: (trouble: string) => void;
};

export class LampScreen {
  private next: string | null = null;
  private busy = false;
  // The lamp shows a drawing from here: a stroke more is to appear at once, not to melt in, and
  // what moves goes on moving.
  private isMine = false;
  private shown = "";

  constructor(private readonly options: LampScreenOptions) {}

  show(source: string): void {
    if (this.isMine && !this.busy && source === this.shown) {
      return; // Another frame was chosen or the drawing was given a name.
    }
    this.next = source;
    if (!this.busy) {
      void this.send();
    }
  }

  // The last drawing need not get there: something else is to be shown.
  forget(): void {
    this.next = null;
    this.isMine = false;
  }

  private async send(): Promise<void> {
    this.busy = true;
    while (this.next !== null) {
      const source = this.next;
      const body = JSON.stringify({ source, continues: this.isMine });
      this.next = null;
      const headers = { ...this.options.headers(), "Content-Type": "application/json" };
      let trouble = "";
      try {
        await askLamp("/api/live/run", patienceMs, { method: "POST", headers, body });
        this.isMine = true;
        this.shown = source;
      } catch (error) {
        trouble = codeOf(error);
        this.isMine = false;
      }
      this.options.onAnswer(trouble);
      await pause(trouble ? restAfterTroubleMs : restMs);
    }
    this.busy = false;
  }
}
