// The "Clock" window: what time it is on the lamp, how far that can be trusted, and the timezone.
// clockMessages.ts turns the answers of the lamp into sentences.

import type { ClockPayload, StatusPayload, TimeSettingsPayload } from "../dev/mockTypes";
import { describeClock, describeClockLine, explainClockError, timezones } from "./clockMessages";
import { getInputValue, setElementDisabled, setInputValue, setText, toggleElementHidden } from "./dom";
import { askLamp, codeOf } from "./lampApi";
import { renderThermometerForm, ThermometerPanel } from "./thermometerPanel";

const answerPatienceMs = 4000;

export type ClockPanelOptions = {
  headers: () => Record<string, string>;
  onLampChanged: () => void;
};

export function renderClockModal(): string {
  return `
    <div class="modal" id="clock-modal" hidden>
      <div class="modal__backdrop" data-clock-close="overlay"></div>
      <section class="modal__dialog" role="dialog" aria-modal="true" aria-labelledby="clock-modal-title">
        <div class="modal__header">
          <div>
            <p class="eyebrow">Лампа</p>
            <h2 id="clock-modal-title">Часы</h2>
          </div>
          <button class="modal__close" id="clock-close-button" type="button">Закрыть</button>
        </div>
        <form class="modal__body" id="clock-form">
          <p class="modal__summary" id="clock-summary" role="status"></p>
          <label class="field-stack" for="clock-timezone-select">
            <span>Часовой пояс</span>
            <select id="clock-timezone-select">
              ${timezones.map(({ rule, name }) => `<option value="${rule}">${name}</option>`).join("")}
            </select>
          </label>
          <p class="modal__hint">Лампа сверяет часы по интернету раз в час и сама переходит на летнее время там, где оно есть.</p>
          <p class="modal__hint">Спрятать часы с картинки можно в её коде: <code>clock { enabled = 0 }</code></p>
          <div class="modal__actions">
            <button id="clock-save-button" type="submit">Сохранить</button>
          </div>
        </form>${renderThermometerForm()}
      </section>
    </div>`;
}

export class ClockPanel {
  // The timezone the lamp keeps now; null until it has told.
  private saved: string | null = null;
  private open = false;
  private saving = false;
  // Why the last saving failed. It stays on the screen until the next one.
  private complaint = "";
  private readonly thermometer: ThermometerPanel;

  constructor(private readonly options: ClockPanelOptions) {
    this.thermometer = new ThermometerPanel(options);
    this.bindWindow();
    this.bindForm();
  }

  showStatus(status: StatusPayload): void {
    setText("statusbar-clock", describeClockLine(status));
    if (this.open) {
      void this.load();
    }
  }

  private bindWindow(): void {
    const open = (): void => this.openWindow();
    const close = (): void => this.closeWindow();
    document.getElementById("clock-settings-button")?.addEventListener("click", open);
    document.getElementById("statusbar-clock-action")?.addEventListener("click", open);
    document.getElementById("clock-close-button")?.addEventListener("click", close);
    document.querySelector("[data-clock-close='overlay']")?.addEventListener("click", close);
    document.addEventListener("keydown", (event) => {
      if (event.key === "Escape" && this.open) {
        this.closeWindow();
      }
    });
  }

  private bindForm(): void {
    document.getElementById("clock-form")?.addEventListener("submit", (event) => {
      event.preventDefault();
      void this.save();
    });
    document.getElementById("clock-timezone-select")?.addEventListener("change", () => this.syncControls());
  }

  private openWindow(): void {
    this.open = true;
    this.saved = null;
    this.complaint = "";
    this.say("Спрашиваю у лампы…");
    this.syncControls();
    toggleElementHidden("clock-modal", false);
    void this.load();
    this.thermometer.show();
  }

  private closeWindow(): void {
    this.open = false;
    toggleElementHidden("clock-modal", true);
  }

  private async load(): Promise<void> {
    let news: string;
    try {
      const clock = await this.ask<ClockPayload>("/api/time");
      if (this.saving) {
        return;
      }
      this.keep(clock.timezone);
      setText("statusbar-clock", describeClockLine(clock));
      news = this.complaint || describeClock(clock);
    } catch (error) {
      news = explainClockError(codeOf(error));
    }
    if (!this.saving) {
      this.say(news);
    }
  }

  private async save(): Promise<void> {
    if (this.saving || this.saved === null) {
      return;
    }
    const body = new URLSearchParams({ timezone: getInputValue("clock-timezone-select") });
    this.saving = true;
    this.complaint = "";
    this.say("Передаю лампе…");
    this.syncControls();
    try {
      const settings = await this.ask<TimeSettingsPayload>("/api/settings/time", { method: "POST", body });
      this.keep(settings.timezone);
    } catch (error) {
      this.complaint = explainClockError(codeOf(error));
    }
    this.saving = false;
    this.syncControls();
    await this.load();
  }

  // A choice that has not been saved yet stays on the screen.
  private keep(timezone: string): void {
    const untouched = this.saved === null || this.saved === getInputValue("clock-timezone-select");
    this.saved = timezone;
    if (untouched) {
      setInputValue("clock-timezone-select", timezone);
    }
    this.syncControls();
  }

  private async ask<T>(path: string, init: RequestInit = {}): Promise<T> {
    return JSON.parse(await askLamp(path, answerPatienceMs, { ...init, headers: this.options.headers() })) as T;
  }

  private say(text: string): void {
    setText("clock-summary", text);
  }

  private syncControls(): void {
    const locked = this.saving || this.saved === null;
    const changed = getInputValue("clock-timezone-select") !== this.saved;
    setElementDisabled("clock-timezone-select", locked);
    setElementDisabled("clock-save-button", locked || !changed);
  }
}
