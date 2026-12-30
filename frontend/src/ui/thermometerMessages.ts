// What the clock window says about the thermometer. No DOM: the tests run this file in Node and
// compare it with the firmware sources.

import { explainError } from "./commonMessages.js";

export type ThermometerFacts = {
  temperatureC: number | null; // null without a sensor
  humidityPercent: number | null;
  rawC: number | null;
};

const errorTexts: Record<string, string> = {
  "invalid-temperature": "Напиши, сколько градусов на настоящем градуснике, например 22.",
  "no-sensor": "Датчик лампы молчит, поправлять нечего.",
  "not-warm-yet": "Лампа только что включена и ещё не прогрелась. Попробуй минут через двадцать.",
  "too-far": "Так сильно лампа сама себя не греет. Проверь число: нужны градусы в комнате рядом с лампой.",
};

export function explainThermometerError(code: string): string {
  return explainError(code, errorTexts);
}

export function describeThermometer({ temperatureC, humidityPercent, rawC }: ThermometerFacts): string {
  if (temperatureC === null || humidityPercent === null || rawC === null) {
    return "Датчик лампы молчит.";
  }
  const shown = `Лампа показывает ${Math.round(temperatureC)}° и влажность ${Math.round(humidityPercent)} %.`;
  return `${shown} Внутри неё ${Math.round(rawC)}°: она греет датчик и сама вычитает своё тепло.`;
}
