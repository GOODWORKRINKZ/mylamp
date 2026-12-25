// The switch in the header: what it says, and that every timer it offers is one the lamp takes.

import assert from "assert";
import { readFileSync } from "fs";

const { describeSwitch, describeTimer, sleepTimers } = await import("../.tmp-tests/powerMessages.js");

function testTheSwitchNamesWhatItWillDo() {
  assert.strictEqual(describeSwitch({ on: true, offInSeconds: 0 }), "Погасить лампу");
  assert.strictEqual(describeSwitch({ on: false, offInSeconds: 0 }), "Зажечь лампу");
}

function testARunningTimerSaysHowLongIsLeft() {
  assert.strictEqual(describeTimer({ on: true, offInSeconds: 0 }), "Таймер сна");
  assert.strictEqual(describeTimer({ on: true, offInSeconds: 1500 }), "Ещё 25 мин");
  assert.strictEqual(describeTimer({ on: true, offInSeconds: 1798 }), "Ещё 30 мин");
  assert.strictEqual(describeTimer({ on: true, offInSeconds: 40 }), "Ещё меньше минуты");
  assert.strictEqual(describeTimer({ on: false, offInSeconds: 0 }), "Таймер сна");
}

function testTheLampTakesEveryTimerOffered() {
  const source = readFileSync(new URL("../../include/web/PowerApi.h", import.meta.url), "utf8");
  const [, hours] = /kMaxOffInMinutes = (\d+)U \* 60U;/.exec(source) ?? [];
  assert.ok(Number(hours) > 0, "the limit must be read from the firmware");
  assert.ok(sleepTimers.length > 0);
  for (const { minutes } of sleepTimers) {
    assert.ok(minutes > 0 && minutes <= Number(hours) * 60, `${minutes}`);
  }
}

testTheSwitchNamesWhatItWillDo();
testARunningTimerSaysHowLongIsLeft();
testTheLampTakesEveryTimerOffered();
