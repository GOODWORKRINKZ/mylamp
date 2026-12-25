// What the firmware panel says. The lamp answers with short codes; here every code becomes a
// Russian sentence that also tells what to do next. No imports and no DOM: the tests compile
// this file alone and compare it with the codes written in the firmware sources.

const errorTexts: Record<string, string> = {
  // The way to GitHub.
  "wifi-disconnected":
    "Лампа не подключена к домашнему Wi‑Fi, до GitHub ей не достать. Подключи её к сети или поставь прошивку из файла.",
  "connection-failed": "Лампа не смогла соединиться с GitHub. Проверь, есть ли интернет, и попробуй ещё раз.",
  "connection-lost": "Связь с GitHub оборвалась на середине. Попробуй ещё раз.",
  "download-stalled": "Данные с GitHub перестали приходить. Попробуй ещё раз, лучше поближе к роутеру.",
  "http-timeout": "GitHub не ответил вовремя. Попробуй ещё раз.",
  "http-begin-failed": "Лампа не разобрала адрес на GitHub. Поставь прошивку из файла.",
  "github-rate-limit": "GitHub просит подождать: отсюда уже было слишком много проверок. Попробуй через час.",

  // What was found there.
  "release-list-incomplete": "Список прошивок пришёл не целиком. Попробуй ещё раз.",
  "release-list-too-large": "Список прошивок не поместился в память лампы. Поставь прошивку из файла.",
  "invalid-payload": "GitHub ответил чем-то непонятным. Попробуй позже.",
  "no-available-release": "Ставить пока нечего: сначала нажми «Проверить».",
  "missing-hardware-asset": "Для этой лампы файла в выпуске нет. Возьми другой выпуск или поставь прошивку из файла.",
  "missing-asset-url": "В выпуске нет ссылки на файл. Возьми другой выпуск или поставь прошивку из файла.",
  "missing-checksum-url":
    "В выпуске нет контрольной суммы, а без неё лампа прошивку не ставит. Возьми другой выпуск или поставь прошивку из файла.",
  "empty-checksum-file": "Контрольная сумма в выпуске пустая. Возьми другой выпуск или поставь прошивку из файла.",
  "invalid-checksum-format":
    "Контрольная сумма в выпуске записана неправильно. Возьми другой выпуск или поставь прошивку из файла.",
  "checksum-asset-mismatch":
    "Контрольная сумма в выпуске от другого файла. Возьми другой выпуск или поставь прошивку из файла.",
  "checksum-mismatch": "Прошивка скачалась с ошибкой, и лампа её не взяла. Прежняя на месте. Попробуй ещё раз.",

  // Writing it down.
  "firmware-too-large": "Прошивка не помещается в лампу.",
  "ota-begin-failed": "Лампа не смогла освободить место под прошивку. Выключи её, включи снова и повтори.",
  "ota-not-started": "Лампа не была готова принять прошивку. Попробуй ещё раз.",
  "ota-write-failed": "Прошивка не записалась в память лампы. Прежняя на месте. Попробуй ещё раз.",
  "ota-write-incomplete": "Прошивка записалась не целиком. Прежняя на месте. Попробуй ещё раз.",
  "ota-end-failed": "Записанная прошивка не прошла проверку. Прежняя на месте. Попробуй ещё раз.",

  // A file from the computer.
  "firmware-bad-header": "Это не прошивка лампы. Нужен файл .bin без «-full» и «-update» в имени.",
  "firmware-other-chip": "Эта прошивка собрана для другой платы.",
  "firmware-other-hardware":
    "Эта прошивка не для этой лампы. Бывает, что она просто очень старая: такую ставят только кабелем.",
  "upload-size-missing": "Лампа не узнала размер файла. Обнови страницу и попробуй ещё раз.",
  "upload-not-started": "Лампа не приняла начало файла. Попробуй ещё раз.",
  "upload-empty": "Файл пустой. Возьми другой.",
  "upload-aborted": "Передача файла прервалась. Прежняя прошивка на месте. Попробуй ещё раз.",
  "upload-forbidden": "Лампа принимает файлы только со своей страницы. Обнови страницу и попробуй ещё раз.",

  // What the page finds out by itself.
  "lamp-silent": "Лампа не отвечает. Проверь, что она включена и в той же сети.",
  "lamp-not-restarted": "Лампа отвечает, но так и не перезапустилась: прошивка прежняя. Попробуй ещё раз.",
  "lamp-not-returned":
    "Лампа не вернулась за две минуты. Выключи её и включи снова: если новая прошивка негодная, лампа возьмёт прежнюю.",
};

export function explainUpdateError(code: string): string {
  const known = errorTexts[code];
  if (known) {
    return known;
  }

  const [, fromLamp, status] = /^(lamp-)?http-(\d+)$/.exec(code) ?? [];
  if (status) {
    return fromLamp
      ? `Лампа ответила ошибкой ${status}. Обнови страницу и попробуй ещё раз.`
      : `GitHub ответил ошибкой ${status}. Попробуй позже.`;
  }
  return `Неизвестная ошибка: ${code}.`;
}

export type UpdateView = {
  updateState: string;
  availableVersion: string;
  updateError: string;
};

export function describeUpdate(update: UpdateView): string {
  switch (update.updateState) {
    case "checking":
      return "Лампа смотрит, нет ли прошивки новее.";
    case "up-to-date":
      return "Прошивки новее нет.";
    case "available":
      return `Есть прошивка новее: ${update.availableVersion}. Можно ставить.`;
    case "installing":
      return "Лампа ставит прошивку. Не выключай её.";
    case "completed":
      return "Прошивка записана, лампа перезапускается.";
    case "error":
      return explainUpdateError(update.updateError);
    default:
      return "Нажми «Проверить», и лампа посмотрит, нет ли прошивки новее.";
  }
}

// GitHub calls a build "dev-main-1a2b3c4-20261225-101500", the lamp calls itself
// "main-1a2b3c4-20261225-101500", or "main-1a2b3c4" when it was built by hand.
function isSameBuild(first: string, second: string): boolean {
  const [firstSource, firstStamp] = splitVersion(first);
  const [secondSource, secondStamp] = splitVersion(second);
  return firstSource === secondSource && (!firstStamp || !secondStamp || firstStamp === secondStamp);
}

function splitVersion(version: string): [source: string, stamp: string] {
  const [, source = version, stamp = ""] = /^(?:dev-)?(.*?)(?:-(\d{8}-\d{6}))?$/.exec(version) ?? [];
  return [source, stamp];
}

// Which firmware the lamp came back with. The version inside a file from the computer is not
// known beforehand, then `expected` is empty.
export function describeReturn(running: string, expected: string, previous: string): string {
  const installed = expected ? isSameBuild(running, expected) : !isSameBuild(running, previous);
  if (installed) {
    return `Готово, теперь на лампе ${running}. Обнови страницу: она тоже могла измениться.`;
  }
  if (expected) {
    return `Новая прошивка не запустилась, лампа вернула прежнюю: ${running}.`;
  }
  return `Лампа перезапустилась, на ней ${running}, как и было. Если в файле другая версия, значит, она не запустилась и лампа вернула прежнюю.`;
}

export function describeUptime(seconds: number): string {
  const minutes = Math.floor(seconds / 60);
  const hours = Math.floor(minutes / 60);
  const days = Math.floor(hours / 24);
  if (days > 0) {
    return `${days} дн ${hours % 24} ч`;
  }
  if (hours > 0) {
    return `${hours} ч ${minutes % 60} мин`;
  }
  return minutes > 0 ? `${minutes} мин` : "меньше минуты";
}

export type LampHealth = {
  uptimeSeconds: number;
  resetReason: string;
  freeHeapBytes: number;
  wifiRssiDbm: number | null;
};

const startTexts: Record<string, string> = {
  "power-on": " после включения питания",
  external: " после кнопки сброса",
  software: " после перезапуска",
  panic: " после сбоя программы",
  watchdog: " после зависания",
  brownout: " после просадки питания",
};

function describeSignal(dbm: number): string {
  const strength = dbm >= -60 ? "хорошо" : dbm >= -72 ? "средне" : "слабо";
  return `${strength} (${dbm}\u00a0дБм)`;
}

export function describeHealth(health: LampHealth): string {
  const facts = [
    `Работает ${describeUptime(health.uptimeSeconds)}${startTexts[health.resetReason] ?? ""}`,
    `свободно ${Math.round(health.freeHeapBytes / 1024)} КБ памяти`,
  ];
  if (health.wifiRssiDbm !== null) {
    facts.push(`Wi‑Fi ловит ${describeSignal(health.wifiRssiDbm)}`);
  }
  return `${facts.join(", ")}.`;
}
