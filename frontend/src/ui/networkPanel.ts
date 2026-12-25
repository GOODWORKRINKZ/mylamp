// The "Network" window: which network the lamp is in, a way to send it to another one, and how
// that went. networkMessages.ts turns the answers of the lamp into sentences.

import type { NetworkSettingsPayload, StatusPayload } from "../dev/mockTypes";
import { getInputValue, setElementDisabled, setInputValue, setText, toggleElementHidden } from "./dom";
import { askLamp, codeOf, pause } from "./lampApi";
import {
  describeDeparture,
  describeMode,
  describeNetwork,
  describeNetworkLine,
  explainNetworkError,
  isSettled,
} from "./networkMessages";

const answerPatienceMs = 4000;
// The lamp gives itself 20 seconds to get into a network. On the way it changes the radio channel,
// and those who sit in its own network lose it for a while.
const movePatienceMs = 60000;
const movePollMs = 2000;

export type NetworkPanelOptions = {
  headers: () => Record<string, string>;
  onLampChanged: () => void;
};

export function renderNetworkModal(): string {
  return `
    <div class="modal" id="network-modal" hidden>
      <div class="modal__backdrop" data-network-close="overlay"></div>
      <section class="modal__dialog" role="dialog" aria-modal="true" aria-labelledby="network-modal-title">
        <div class="modal__header">
          <div>
            <p class="eyebrow">Лампа</p>
            <h2 id="network-modal-title">Сеть</h2>
          </div>
          <button class="modal__close" id="network-close-button" type="button">Закрыть</button>
        </div>
        <form class="modal__body" id="network-form">
          <p class="modal__summary" id="network-summary" role="status">Спрашиваю у лампы…</p>
          <label class="field-stack" for="network-mode-select">
            <span>Где жить лампе</span>
            <select id="network-mode-select">
              <option value="client">В домашней сети</option>
              <option value="ap">В своей собственной</option>
            </select>
          </label>
          <label class="field-stack" for="network-ssid-input">
            <span>Имя домашней сети</span>
            <input id="network-ssid-input" type="text" autocomplete="off" autocapitalize="none" spellcheck="false" />
          </label>
          <label class="field-stack" for="network-password-input">
            <span>Пароль от неё</span>
            <input id="network-password-input" type="password" autocomplete="off" />
          </label>
          <label class="field-stack" for="network-ap-name-input">
            <span>Имя собственной сети лампы</span>
            <input id="network-ap-name-input" type="text" autocomplete="off" autocapitalize="none" spellcheck="false" placeholder="MYLAMP" />
          </label>
          <p class="modal__hint" id="network-mode-hint"></p>
          <div class="modal__actions">
            <button id="network-save-button" type="submit">Сохранить</button>
          </div>
        </form>
      </section>
    </div>`;
}

export class NetworkPanel {
  // What the lamp keeps now; null until it has told.
  private saved: NetworkSettingsPayload | null = null;
  private open = false;
  private busy = false;
  // Why the last action failed. It stays on the screen until the next one.
  private complaint = "";

  constructor(private readonly options: NetworkPanelOptions) {
    this.bindWindow();
    this.bindForm();
    this.syncControls();
  }

  // While the lamp moves this window asks it by itself, and silence is no news.
  isBusy(): boolean {
    return this.busy;
  }

  showStatus(status: StatusPayload): void {
    setText("statusbar-network", describeNetworkLine(status));
    if (!this.busy) {
      this.say(this.complaint || describeNetwork(status));
    }
  }

  private bindWindow(): void {
    const close = (): void => this.close();
    document.getElementById("network-settings-button")?.addEventListener("click", () => {
      this.open = true;
      toggleElementHidden("network-modal", false);
      void this.load();
    });
    document.getElementById("network-close-button")?.addEventListener("click", close);
    document.querySelector("[data-network-close='overlay']")?.addEventListener("click", close);
    document.addEventListener("keydown", (event) => {
      if (event.key === "Escape" && this.open) {
        this.close();
      }
    });
  }

  private bindForm(): void {
    document.getElementById("network-form")?.addEventListener("submit", (event) => {
      event.preventDefault();
      void this.save();
    });
    document.getElementById("network-mode-select")?.addEventListener("change", () => this.syncControls());
    document.getElementById("network-ssid-input")?.addEventListener("input", () => this.syncControls());
  }

  // The lamp moves on without the window; how it went waits for the next opening.
  private close(): void {
    this.open = false;
    this.complaint = "";
    toggleElementHidden("network-modal", true);
  }

  private async load(): Promise<void> {
    if (this.busy) {
      return;
    }
    this.saved = null;
    this.syncControls();
    try {
      const settings = await this.ask<NetworkSettingsPayload>("/api/settings/network");
      this.showStatus(await this.ask<StatusPayload>("/api/status"));
      this.fillForm(settings);
    } catch (error) {
      this.say(explainNetworkError(codeOf(error)));
    }
  }

  private async save(): Promise<void> {
    if (this.busy || !this.saved) {
      return;
    }
    const body = this.readForm();
    this.busy = true;
    this.complaint = "";
    this.say("Передаю лампе…");
    this.syncControls();
    try {
      const choice = await this.ask<NetworkSettingsPayload>("/api/settings/network", { method: "POST", body });
      this.fillForm(choice);
      this.say(await this.followLamp(choice));
    } catch (error) {
      this.complaint = explainNetworkError(codeOf(error));
      this.say(this.complaint);
    }
    this.busy = false;
    this.syncControls();
    this.options.onLampChanged();
  }

  // The lamp moves right after its answer, and the way the page came may close behind it.
  private async followLamp(choice: NetworkSettingsPayload): Promise<string> {
    const deadline = Date.now() + movePatienceMs;
    while (Date.now() < deadline) {
      await pause(movePollMs);
      const status = await this.ask<StatusPayload>("/api/status").catch(() => null);
      if (status && isSettled(status, choice)) {
        return describeNetwork(status);
      }
      this.say(status ? describeNetwork(status) : describeDeparture(choice));
    }
    return describeDeparture(choice);
  }

  private async ask<T>(path: string, init: RequestInit = {}): Promise<T> {
    return JSON.parse(await askLamp(path, answerPatienceMs, { ...init, headers: this.options.headers() })) as T;
  }

  private getMode(): NetworkSettingsPayload["mode"] {
    return getInputValue("network-mode-select") === "ap" ? "ap" : "client";
  }

  private readForm(): URLSearchParams {
    return new URLSearchParams({
      mode: this.getMode(),
      accessPointName: getInputValue("network-ap-name-input").trim(),
      clientSsid: getInputValue("network-ssid-input").trim(),
      clientPassword: getInputValue("network-password-input"),
    });
  }

  private fillForm(settings: NetworkSettingsPayload): void {
    this.saved = settings;
    setInputValue("network-mode-select", settings.mode);
    setInputValue("network-ssid-input", settings.clientSsid);
    setInputValue("network-password-input", "");
    setInputValue("network-ap-name-input", settings.accessPointName);
    this.syncControls();
  }

  private say(text: string): void {
    setText("network-summary", text);
  }

  private syncControls(): void {
    const mode = this.getMode();
    const locked = this.busy || !this.saved;
    setElementDisabled("network-mode-select", locked);
    setElementDisabled("network-ssid-input", locked || mode === "ap");
    setElementDisabled("network-password-input", locked || mode === "ap");
    setElementDisabled("network-ap-name-input", locked);
    setElementDisabled("network-save-button", locked);
    setText("network-mode-hint", describeMode(mode));

    const password = document.getElementById("network-password-input") as HTMLInputElement | null;
    if (password) {
      const sameNetwork = getInputValue("network-ssid-input").trim() === this.saved?.clientSsid;
      password.placeholder =
        sameNetwork && this.saved?.clientPasswordSaved ? "Не вписывай, если прежний" : "Пусто, если сеть без пароля";
    }
  }
}
