// The lamp refuses with a word and the page makes a sentence of it. The words are taken from the
// firmware sources, so a difference between the two fails here and not in front of the owner.

import assert from "assert";
import { readFileSync } from "fs";

const source = readFileSync(new URL("../../src/web/ThermometerJson.cpp", import.meta.url), "utf8");

function testEveryRefusalIsExplained({ explainThermometerError }) {
  const codes = Array.from(source.matchAll(/error = "([a-z-]+)"/g), ([, code]) => code);
  assert.ok(codes.includes("too-far"), "the sources must be read");
  for (const code of [...codes, "lamp-silent"]) {
    assert.doesNotMatch(explainThermometerError(code), /Неизвестная ошибка/, `no sentence for "${code}"`);
  }
  assert.match(explainThermometerError("something-new"), /^Неизвестная ошибка: something-new/);
}

function testSentenceTellsTheRoomAndTheLamp({ describeThermometer }) {
  assert.equal(
    describeThermometer({ temperatureC: 21.6, humidityPercent: 47.7, rawC: 36.4 }),
    "Лампа показывает 22° и влажность 48 %. Внутри неё 36°: она греет датчик и сама вычитает своё тепло.",
  );
  assert.equal(
    describeThermometer({ temperatureC: null, humidityPercent: null, rawC: null }),
    "Датчик лампы молчит.",
  );
}

async function main() {
  const messages = await import("../.tmp-tests/thermometerMessages.js");
  testEveryRefusalIsExplained(messages);
  testSentenceTellsTheRoomAndTheLamp(messages);
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
