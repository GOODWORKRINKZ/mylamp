// The thermometer in the "Clock" window: what the lamp shows, and what it really is in the room.
// thermometerMessages.ts turns the answers of the lamp into sentences.

import type { ThermometerPayload } from "../dev/mockTypes";
import { getInputValue, setElementDisabled, setInputValue, setText } from "./dom";
import { askLamp, codeOf } from "./lampApi";
import { describeThermometer, explainThermometerError } from "./thermometerMessages";

const answerPatienceMs = 4000;

export type ThermometerPanelOptions = {
  headers: () => Record<string, string>;
  onLampChanged: () => void;
};

export function renderThermometerForm(): string {
  return `
        <form class="modal__body" id="thermometer-form">
          <h3>Градусник</h3>
          <p class="modal__summary" id="thermometer-summary" role="status"></p>
          <label class="field-stack" for="thermometer-actual-input">
            <span>Сколько градусов на самом деле</span>
            <input id="thermometer-actual-input" type="number" inputmode="decimal" min="-30" max="60" step="0.1" placeholder="22" />
          </label>
          <p class="modal__hint">Посмотри на градусник рядом с лампой. Одного раза хватит: дальше лампа поправляет себя сама, какой бы яркой она ни была.</p>
          <div class="modal__actions">
            <button id="thermometer-save-button" type="submit">Поправить</button>
          </div>
        </form>`;
}

export class ThermometerPanel {
  private saving = false;

  constructor(private readonly options: ThermometerPanelOptions) {
    document.getElementById("thermometer-form")?.addEventListener("submit", (event) => {
      event.preventDefault();
      void this.save();
    });
    document.getElementById("thermometer-actual-input")?.addEventListener("input", () => this.syncControls());
  }

  // The clock window has been opened.
  show(): void {
    setInputValue("thermometer-actual-input", "");
    this.syncControls();
    this.say("Спрашиваю у лампы…");
    void this.ask();
  }

  private async save(): Promise<void> {
    if (this.saving) {
      return;
    }
    this.saving = true;
    this.syncControls();
    this.say("Передаю лампе…");
    await this.ask({
      method: "POST",
      body: new URLSearchParams({ actualC: getInputValue("thermometer-actual-input") }),
    });
    this.saving = false;
    this.syncControls();
    this.options.onLampChanged();
  }

  private async ask(init: RequestInit = {}): Promise<void> {
    const request = { ...init, headers: this.options.headers() };
    try {
      const answer = await askLamp("/api/settings/sensor", answerPatienceMs, request);
      this.say(describeThermometer(JSON.parse(answer) as ThermometerPayload));
    } catch (error) {
      this.say(explainThermometerError(codeOf(error)));
    }
  }

  private say(text: string): void {
    setText("thermometer-summary", text);
  }

  private syncControls(): void {
    setElementDisabled("thermometer-actual-input", this.saving);
    setElementDisabled("thermometer-save-button", this.saving || getInputValue("thermometer-actual-input") === "");
  }
}
