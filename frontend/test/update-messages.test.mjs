// The lamp answers with short codes and the page explains them. The codes are taken from the
// firmware sources, so a new one without a sentence fails here and not in front of the owner.

import assert from "assert";
import { readdirSync, readFileSync } from "fs";

const repository = new URL("../../", import.meta.url);

// They look like error codes and are not.
const otherWords = ["mylamp-firmware-updater", "no-cache", "no-store", "up-to-date"];

function read(path) {
  return readFileSync(new URL(path, repository), "utf8");
}

function findAll(text, pattern) {
  return Array.from(text.matchAll(pattern), ([, found]) => found);
}

function testEveryErrorCodeIsExplained({ explainUpdateError }) {
  const updateSources = readdirSync(new URL("src/update/", repository)).filter((name) => name.endsWith(".cpp"));
  const sources = [...updateSources.map((name) => `src/update/${name}`), "src/web/LampWebServer.cpp"];
  const codes = new Set(sources.flatMap((path) => findAll(read(path), /"([a-z]+(?:-[a-z0-9]+)+)"/g)));
  otherWords.forEach((word) => codes.delete(word));

  assert.ok(codes.has("checksum-mismatch") && codes.has("upload-forbidden"), "the sources must be read");
  for (const code of codes) {
    assert.doesNotMatch(explainUpdateError(code), /Неизвестная ошибка/, `no sentence for "${code}"`);
  }
  assert.match(explainUpdateError("http-502"), /^GitHub ответил ошибкой 502/);
  assert.match(explainUpdateError("lamp-http-500"), /^Лампа ответила ошибкой 500/);
  assert.match(explainUpdateError("something-new"), /^Неизвестная ошибка: something-new/);
}

function testEveryUpdateStateIsDescribed({ describeUpdate }) {
  const describe = (updateState, availableVersion = "", updateError = "") =>
    describeUpdate({ updateState, availableVersion, updateError });

  assert.match(describe("idle"), /Проверить/);
  assert.match(describe("checking"), /смотрит/);
  assert.match(describe("up-to-date"), /новее нет/);
  assert.match(describe("available", "v0.2.0"), /v0\.2\.0/);
  assert.match(describe("installing"), /Не выключай/);
  assert.match(describe("completed"), /перезапускается/);
  assert.match(describe("error", "v0.2.0", "checksum-mismatch"), /скачалась с ошибкой/);
}

function testReturnTellsWhichFirmwareRuns({ describeReturn }) {
  const previous = "main-5e4a19a";
  const release = "dev-main-a1b2c3d-20261225-101500";

  assert.match(describeReturn("main-a1b2c3d-20261225-101500", release, previous), /^Готово/);
  assert.match(describeReturn("main-a1b2c3d", release, previous), /^Готово/);
  assert.match(describeReturn("v0.2.0", "v0.2.0", previous), /^Готово/);
  assert.match(describeReturn(previous, release, previous), /вернула прежнюю: main-5e4a19a/);
  // The same commit built on another day is another build.
  assert.match(describeReturn("main-a1b2c3d-20261224-101500", release, previous), /вернула прежнюю/);

  // A file does not tell its version beforehand.
  assert.match(describeReturn("main-0f0f0f0", "", previous), /^Готово/);
  assert.match(describeReturn(previous, "", previous), /как и было/);
}

function testHealthReadsNaturally({ describeHealth }, { describeDuration }) {
  assert.equal(describeDuration(59), "меньше минуты");
  assert.equal(describeDuration(60), "1 мин");
  assert.equal(describeDuration(2 * 3600 + 5 * 60), "2 ч 5 мин");
  assert.equal(describeDuration(3 * 86400 + 4 * 3600), "3 дн 4 ч");

  const health = { uptimeSeconds: 60, resetReason: "power-on", freeHeapBytes: 143360, wifiRssiDbm: -60 };
  assert.equal(
    describeHealth(health),
    "Работает 1 мин после включения питания, свободно 140 КБ памяти, Wi‑Fi ловит хорошо (-60\u00a0дБм).",
  );
  assert.match(describeHealth({ ...health, wifiRssiDbm: -72 }), /средне/);
  assert.match(describeHealth({ ...health, wifiRssiDbm: -73 }), /слабо/);
  assert.doesNotMatch(describeHealth({ ...health, wifiRssiDbm: null }), /Wi‑Fi/);

  const [, resetReasons] = read("src/main.cpp").split("const char* describeResetReason() {");
  const reasons = findAll(resetReasons.split("\n}")[0], /return "([a-z-]+)"/g);
  assert.ok(reasons.includes("brownout"), "the reasons must be read");
  for (const resetReason of reasons.filter((reason) => reason !== "unknown")) {
    assert.match(describeHealth({ ...health, resetReason }), /1 мин после /, `no words for "${resetReason}"`);
  }
}

async function main() {
  const messages = await import("../.tmp-tests/updateMessages.js");
  const commonMessages = await import("../.tmp-tests/commonMessages.js");
  testEveryErrorCodeIsExplained(messages);
  testEveryUpdateStateIsDescribed(messages);
  testReturnTellsWhichFirmwareRuns(messages);
  testHealthReadsNaturally(messages, commonMessages);
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
