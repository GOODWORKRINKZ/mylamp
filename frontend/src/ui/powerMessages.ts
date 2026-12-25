// What the switch in the header says. No DOM: the tests run this file in Node.

import { describeDuration } from "./commonMessages.js";

export type PowerFacts = {
  on: boolean;
  offInSeconds: number; // 0: the lamp does not go out by itself
};

export const sleepTimers: ReadonlyArray<{ minutes: number; name: string }> = [
  { minutes: 15, name: "через 15 минут" },
  { minutes: 30, name: "через полчаса" },
  { minutes: 60, name: "через час" },
  { minutes: 120, name: "через 2 часа" },
];

export function describeSwitch({ on }: PowerFacts): string {
  return on ? "Погасить лампу" : "Зажечь лампу";
}

export function describeTimer({ on, offInSeconds }: PowerFacts): string {
  if (!on || offInSeconds === 0) {
    return "Таймер сна";
  }
  // Rounded up: a timer for half an hour does not start with 29 minutes.
  const left = offInSeconds < 60 ? offInSeconds : Math.ceil(offInSeconds / 60) * 60;
  return `Ещё ${describeDuration(left)}`;
}
