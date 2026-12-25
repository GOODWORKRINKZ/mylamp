// The switch and the sleep timer in the header of the page.

import { setText } from "./dom";
import { askLamp } from "./lampApi";
import { describeSwitch, describeTimer, sleepTimers, type PowerFacts } from "./powerMessages";

const patienceMs = 6000;

export type PowerControlOptions = {
  headers: () => Record<string, string>;
  onSwitched: () => void;
  onFailure: () => void;
};

export function renderPowerControl(): string {
  const timers = sleepTimers.map(({ minutes, name }) => `<option value="${minutes}">${name}</option>`).join("");
  return `
    <div class="power-control">
      <button class="icon-button power-control__switch" id="power-button" type="button" aria-pressed="true" disabled><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 3v9"/><path d="M6.3 7a8 8 0 1 0 11.4 0"/></svg></button>
      <select class="power-control__timer" id="sleep-timer" aria-label="Погасить лампу по таймеру" disabled>
        <option value="" id="sleep-timer-state">Таймер сна</option>${timers}<option value="0" id="sleep-timer-cancel" hidden>Отменить таймер</option>
      </select>
    </div>`;
}

export class PowerControl {
  private facts: PowerFacts | null = null;
  private asking = false;

  constructor(private readonly options: PowerControlOptions) {
    this.button()?.addEventListener("click", () => {
      void this.ask({ on: this.facts?.on ? "0" : "1" });
    });
    this.timer()?.addEventListener("change", () => {
      const minutes = this.timer()?.value ?? "";
      if (minutes !== "") {
        void this.ask({ offInMinutes: minutes });
      }
    });
  }

  show(facts: PowerFacts): void {
    if (this.asking) {
      return; // An answer that left before the click would switch the button back for a moment.
    }
    this.facts = facts;
    const button = this.button();
    const timer = this.timer();
    if (!button || !timer) {
      return;
    }
    button.disabled = false;
    button.setAttribute("aria-pressed", String(facts.on));
    button.title = describeSwitch(facts);
    button.setAttribute("aria-label", describeSwitch(facts));
    timer.disabled = false;
    timer.classList.toggle("power-control__timer--running", facts.on && facts.offInSeconds > 0);
    setText("sleep-timer-state", describeTimer(facts));
    const cancel = document.getElementById("sleep-timer-cancel");
    if (cancel) {
      cancel.hidden = facts.offInSeconds === 0;
    }
    if (document.activeElement !== timer) {
      timer.value = "";
    }
  }

  private async ask(fields: Record<string, string>): Promise<void> {
    this.asking = true;
    this.timer()?.blur();
    const headers = { ...this.options.headers(), "Content-Type": "application/x-www-form-urlencoded" };
    const body = new URLSearchParams(fields).toString();
    let answer = "";
    try {
      answer = await askLamp("/api/power", patienceMs, { method: "POST", headers, body });
    } catch {
      this.options.onFailure();
    }
    this.asking = false;
    if (answer) {
      this.show(JSON.parse(answer) as PowerFacts);
      this.options.onSwitched();
    } else if (this.facts) {
      this.show(this.facts); // The list goes back to what the lamp is doing.
    }
  }

  private button(): HTMLButtonElement | null {
    return document.getElementById("power-button") as HTMLButtonElement | null;
  }

  private timer(): HTMLSelectElement | null {
    return document.getElementById("sleep-timer") as HTMLSelectElement | null;
  }
}
