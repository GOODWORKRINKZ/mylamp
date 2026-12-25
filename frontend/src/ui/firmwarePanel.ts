// The "Firmware" window: what the lamp runs, whether GitHub has something newer, and a way to put
// a file from this computer onto the lamp. The lamp answers with codes; updateMessages.ts turns
// them into sentences.

import type { StatusPayload, UpdateCurrentPayload } from "../dev/mockTypes";
import { setElementDisabled, setInputValue, setText, toggleElementHidden } from "./dom";
import { describeHealth, describeReturn, describeUpdate, explainUpdateError } from "./updateMessages";

const answerPatienceMs = 4000;
// While the lamp looks at GitHub or writes a firmware it answers nobody else.
const checkPatienceMs = 60000;
const installPatienceMs = 300000;

const returnPatienceMs = 120000;
const returnPollMs = 2500;
// A lamp that has taken a firmware restarts within a couple of seconds.
const answersBeforeGivingUp = 4;

export type FirmwarePanelOptions = {
  headers: () => Record<string, string>;
  onLampChanged: () => void;
};

export function renderFirmwareModal(): string {
  return `
    <div class="modal" id="firmware-modal" hidden>
      <div class="modal__backdrop" data-firmware-close="overlay"></div>
      <section class="modal__dialog" role="dialog" aria-modal="true" aria-labelledby="firmware-modal-title">
        <div class="modal__header">
          <div>
            <p class="eyebrow">Лампа</p>
            <h2 id="firmware-modal-title">Прошивка</h2>
          </div>
          <button class="modal__close" id="firmware-close-button" type="button">Закрыть</button>
        </div>
        <div class="modal__body">
          <p class="modal__summary" id="update-summary" role="status">Спрашиваю у лампы…</p>
          <progress class="modal__progress" id="update-progress" max="1" aria-label="Сколько готово" hidden></progress>
          <div class="key-value"><span>Сейчас стоит</span><strong id="update-version">-</strong></div>
          <div class="key-value"><span>Новая версия</span><strong id="update-available-version">-</strong></div>
          <label class="field-stack" for="update-channel-select">
            <span>Какие прошивки искать</span>
            <select id="update-channel-select">
              <option value="stable">Проверенные</option>
              <option value="dev">Пробные, самые свежие</option>
            </select>
          </label>
          <div class="modal__actions">
            <button id="update-check-button" type="button">Проверить</button>
            <button id="update-install-button" type="button">Установить</button>
            <button class="button-secondary" id="update-file-button" type="button">Поставить из файла…</button>
          </div>
          <input id="update-file-input" type="file" accept=".bin" hidden />
          <p class="modal__hint">Прошивки лежат на GitHub. Если новая не запустится, лампа сама вернёт прежнюю.</p>
          <p class="modal__hint" id="update-health"></p>
        </div>
      </section>
    </div>`;
}

class LampError extends Error {
  constructor(readonly code: string) {
    super(code);
  }
}

function codeOf(error: unknown): string {
  return error instanceof LampError ? error.code : String(error);
}

function codeInAnswer(status: number, body: string): string {
  try {
    const { error } = JSON.parse(body) as { error?: string };
    return error || `lamp-http-${status}`;
  } catch {
    return `lamp-http-${status}`;
  }
}

async function askLamp(path: string, patienceMs: number, init: RequestInit): Promise<string> {
  const patience = new AbortController();
  const timer = window.setTimeout(() => patience.abort(), patienceMs);
  try {
    const response = await fetch(path, { ...init, cache: "no-store", signal: patience.signal });
    const body = await response.text();
    if (!response.ok) {
      throw new LampError(codeInAnswer(response.status, body));
    }
    return body;
  } catch (error) {
    throw error instanceof LampError ? error : new LampError("lamp-silent");
  } finally {
    window.clearTimeout(timer);
  }
}

// fetch() does not tell how much of a file has gone, XMLHttpRequest does.
function sendFirmwareFile(
  file: File,
  headers: Record<string, string>,
  onProgress: (share: number) => void,
): Promise<void> {
  return new Promise((resolve, reject) => {
    const request = new XMLHttpRequest();
    request.open("POST", "/api/update/upload");
    request.timeout = installPatienceMs;
    Object.entries({ ...headers, "X-Firmware-Size": String(file.size) }).forEach(([name, value]) => {
      request.setRequestHeader(name, value);
    });

    const giveUp = (): void => reject(new LampError("lamp-silent"));
    request.addEventListener("error", giveUp);
    request.addEventListener("timeout", giveUp);
    request.upload.addEventListener("progress", (event) => onProgress(event.loaded / event.total));
    request.addEventListener("load", () => {
      if (request.status === 200) {
        resolve();
      } else {
        reject(new LampError(codeInAnswer(request.status, request.responseText)));
      }
    });

    const form = new FormData();
    form.append("firmware", file);
    request.send(form);
  });
}

function pause(milliseconds: number): Promise<void> {
  return new Promise((resolve) => {
    window.setTimeout(resolve, milliseconds);
  });
}

export class FirmwarePanel {
  private snapshot: UpdateCurrentPayload | null = null;
  private open = false;
  private busy = false;
  // How the last action ended. It stays on the screen until the next one.
  private outcome = "";

  constructor(private readonly options: FirmwarePanelOptions) {
    this.bindWindow();
    this.bindActions();
    this.syncControls();
  }

  isBusy(): boolean {
    return this.busy;
  }

  showHealth(status: StatusPayload): void {
    setText("update-health", describeHealth(status));
  }

  async refresh(): Promise<void> {
    if (!this.open || this.busy) {
      return;
    }
    let news: string;
    try {
      news = describeUpdate(await this.fetchSnapshot());
    } catch (error) {
      news = explainUpdateError(codeOf(error));
    }
    // An action may have started while the lamp was answering.
    if (!this.busy) {
      this.say(this.outcome || news);
    }
  }

  private bindWindow(): void {
    const close = (): void => this.close();
    document.getElementById("firmware-settings-button")?.addEventListener("click", () => {
      this.open = true;
      toggleElementHidden("firmware-modal", false);
      void this.refresh();
    });
    document.getElementById("firmware-close-button")?.addEventListener("click", close);
    document.querySelector("[data-firmware-close='overlay']")?.addEventListener("click", close);
    document.addEventListener("keydown", (event) => {
      if (event.key === "Escape" && this.open) {
        this.close();
      }
    });
  }

  private bindActions(): void {
    const channelSelect = document.getElementById("update-channel-select") as HTMLSelectElement | null;
    const fileInput = document.getElementById("update-file-input") as HTMLInputElement | null;

    channelSelect?.addEventListener("change", () => this.changeChannel(channelSelect.value));
    document.getElementById("update-check-button")?.addEventListener("click", () => this.check());
    document.getElementById("update-install-button")?.addEventListener("click", () => this.installRelease());
    document.getElementById("update-file-button")?.addEventListener("click", () => fileInput?.click());
    fileInput?.addEventListener("change", () => {
      const file = fileInput.files?.[0];
      // Otherwise choosing the same file again would not be a change.
      fileInput.value = "";
      if (file) {
        this.installFile(file);
      }
    });
  }

  // A running action goes on without the window; its outcome waits for the next opening.
  private close(): void {
    this.open = false;
    toggleElementHidden("firmware-modal", true);
    if (!this.busy) {
      this.outcome = "";
    }
  }

  private check(): void {
    void this.act("Лампа смотрит, что есть на GitHub…", () => this.lookForRelease());
  }

  // A version found in the other channel is of no use any more, so the lamp looks again at once.
  private changeChannel(channel: string): void {
    void this.act("Лампа запоминает и смотрит, что есть на GitHub…", async () => {
      await this.post("/api/update/settings", answerPatienceMs, new URLSearchParams({ channel }));
      return this.lookForRelease();
    });
  }

  private installRelease(): void {
    const expected = this.snapshot?.availableVersion ?? "";
    void this.act("Лампа скачивает и ставит прошивку, на ней самой растёт столбик. Не выключай её.", () =>
      this.replaceFirmware(expected, async () => {
        await this.post("/api/update/install", installPatienceMs);
      }),
    );
  }

  private installFile(file: File): void {
    void this.act("Передаю файл лампе, на ней самой растёт столбик. Не выключай её.", async () => {
      // These two are for the cable: they hold more than the firmware.
      if (/-(full|update)\.bin$/i.test(file.name)) {
        throw new LampError("firmware-bad-header");
      }
      return this.replaceFirmware("", () =>
        sendFirmwareFile(file, this.options.headers(), (share) => this.showProgress(share)),
      );
    });
  }

  private async act(announcement: string, action: () => Promise<string>): Promise<void> {
    if (this.busy) {
      return;
    }
    this.busy = true;
    this.say(announcement);
    this.showProgress();
    this.syncControls();
    try {
      this.outcome = await action();
    } catch (error) {
      this.outcome = explainUpdateError(codeOf(error));
    }
    this.busy = false;
    this.say(this.outcome);
    toggleElementHidden("update-progress", true);
    this.syncControls();
    await this.refresh();
    this.options.onLampChanged();
  }

  private async lookForRelease(): Promise<string> {
    await this.post("/api/update/check", checkPatienceMs);
    return describeUpdate(await this.fetchSnapshot());
  }

  private async replaceFirmware(expected: string, install: () => Promise<void>): Promise<string> {
    const previous = this.snapshot?.version ?? "";
    const startedAt = Date.now();
    try {
      await install();
      this.say("Прошивка на месте, лампа перезапускается…");
    } catch (error) {
      // The lamp restarts right after the answer, and the answer may get lost on the way.
      if (codeOf(error) !== "lamp-silent") {
        throw error;
      }
      this.say("Ответа от лампы нет. Жду, не вернётся ли она…");
    }
    this.showProgress();
    const status = await this.waitForReturn(startedAt);
    return describeReturn(status.version, expected, previous);
  }

  private async waitForReturn(installStartedAt: number): Promise<StatusPayload> {
    const deadline = Date.now() + returnPatienceMs;
    let answersWithoutRestart = 0;
    while (Date.now() < deadline) {
      await pause(returnPollMs);
      const status = await this.get<StatusPayload>("/api/status").catch(() => null);
      if (!status) {
        continue;
      }
      if (Date.now() - status.uptimeSeconds * 1000 > installStartedAt) {
        return status;
      }
      answersWithoutRestart += 1;
      if (answersWithoutRestart === answersBeforeGivingUp) {
        throw new LampError("lamp-not-restarted");
      }
    }
    throw new LampError("lamp-not-returned");
  }

  private async get<T>(path: string): Promise<T> {
    return JSON.parse(await askLamp(path, answerPatienceMs, { headers: this.options.headers() })) as T;
  }

  private async post(path: string, patienceMs: number, body?: URLSearchParams): Promise<void> {
    await askLamp(path, patienceMs, { method: "POST", headers: this.options.headers(), body });
  }

  private async fetchSnapshot(): Promise<UpdateCurrentPayload> {
    const snapshot = await this.get<UpdateCurrentPayload>("/api/update/current");
    this.snapshot = snapshot;
    setText("update-version", snapshot.version);
    setText("update-available-version", snapshot.availableVersion || "-");
    setInputValue("update-channel-select", snapshot.updateChannel);
    this.syncControls();
    return snapshot;
  }

  private say(text: string): void {
    setText("update-summary", text);
  }

  private showProgress(share?: number): void {
    const progress = document.getElementById("update-progress") as HTMLProgressElement | null;
    if (!progress) {
      return;
    }
    progress.hidden = false;
    if (share === undefined) {
      progress.removeAttribute("value");
    } else {
      progress.value = share;
    }
  }

  private syncControls(): void {
    const blocked = this.busy || !this.snapshot;
    setElementDisabled("update-channel-select", blocked);
    setElementDisabled("update-check-button", blocked);
    setElementDisabled("update-file-button", blocked);
    // The lamp keeps what it has found, so a failed installation can be tried again at once.
    setElementDisabled("update-install-button", blocked || !this.snapshot?.availableVersion);
  }
}
