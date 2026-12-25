// What the clock window and the bottom line say. The lamp tells how far its clock can be trusted
// with one word; here it becomes a Russian sentence. No DOM: the tests run this file in Node and
// compare it with the firmware sources.

import { describeDuration, explainError } from "./commonMessages.js";

export type ClockFacts = {
  currentTime: string; // "HH:MM:SS", empty until the lamp knows the time
  syncStatus: string;
  epoch: number;
  syncedAt: number; // 0 until the first answer since the start
};

// The lamp takes these rules and no others: src/time/LocalTime.cpp.
export const timezones: ReadonlyArray<{ rule: string; name: string }> = [
  { rule: "EET-2", name: "Калининград (МСК−1)" },
  { rule: "MSK-3", name: "Москва, Санкт-Петербург (МСК)" },
  { rule: "SAMT-4", name: "Самара, Ижевск (МСК+1)" },
  { rule: "YEKT-5", name: "Екатеринбург, Пермь, Уфа (МСК+2)" },
  { rule: "OMST-6", name: "Омск (МСК+3)" },
  { rule: "KRAT-7", name: "Красноярск, Новосибирск (МСК+4)" },
  { rule: "IRKT-8", name: "Иркутск, Улан-Удэ (МСК+5)" },
  { rule: "YAKT-9", name: "Якутск, Чита (МСК+6)" },
  { rule: "VLAT-10", name: "Владивосток, Хабаровск (МСК+7)" },
  { rule: "MAGT-11", name: "Магадан, Южно-Сахалинск (МСК+8)" },
  { rule: "PETT-12", name: "Петропавловск-Камчатский (МСК+9)" },
  { rule: "CET-1CEST,M3.5.0,M10.5.0/3", name: "Берлин, Париж, Рим" },
  { rule: "EET-2EEST,M3.5.0/3,M10.5.0/4", name: "Киев, Афины, Хельсинки" },
  { rule: "EST5EDT,M3.2.0/2,M11.1.0/2", name: "Нью-Йорк, Торонто" },
  { rule: "PST8PDT,M3.2.0/2,M11.1.0/2", name: "Лос-Анджелес, Ванкувер" },
  { rule: "UTC0", name: "Всемирное время (UTC)" },
];

const errorTexts: Record<string, string> = {
  "invalid timezone": "Лампа не знает такого часового пояса. Обнови страницу и попробуй ещё раз.",
};

export function explainClockError(code: string): string {
  return explainError(code, errorTexts);
}

// Nobody watches seconds that change once in five.
function withoutSeconds(time: string): string {
  return time.slice(0, "HH:MM".length);
}

function describeCheck({ epoch, syncedAt }: ClockFacts): string {
  if (syncedAt === 0) {
    return "после включения ещё не сверялись";
  }
  return `сверены ${describeDuration(epoch - syncedAt)} назад`;
}

function describeUnknownTime(syncStatus: string): string {
  switch (syncStatus) {
    case "offline":
      return "Лампа не знает, который час: она спрашивает это в интернете, а сейчас она не в домашней сети.";
    case "asking":
      return "Лампа узнаёт, который час…";
    case "no-answer":
      return "Лампа не знает, который час: интернет ей не отвечает. Скоро она спросит ещё раз.";
    default:
      return "Лампа не сказала, который час.";
  }
}

export function describeClock(facts: ClockFacts): string {
  if (!facts.currentTime) {
    return describeUnknownTime(facts.syncStatus);
  }
  const time = `На лампе ${withoutSeconds(facts.currentTime)}`;
  switch (facts.syncStatus) {
    case "offline":
      return `${time}. Сейчас она не в домашней сети, и часы идут сами: ${describeCheck(facts)}.`;
    case "asking":
      return `${time}, лампа сверяет часы…`;
    case "synced":
      return `${time}, часы ${describeCheck(facts)}.`;
    case "no-answer":
      return `${time}. Интернет ей не отвечает, и часы идут сами: ${describeCheck(facts)}.`;
    default:
      return `${time}.`;
  }
}

// The same for the narrow line at the bottom of the page.
export function describeClockLine({ currentTime, syncStatus }: Pick<ClockFacts, "currentTime" | "syncStatus">): string {
  if (currentTime) {
    return withoutSeconds(currentTime);
  }
  return syncStatus === "asking" ? "узнаю время…" : "нет интернета";
}
