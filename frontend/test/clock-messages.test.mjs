// The lamp says how far its clock can be trusted with one word and the page makes a sentence of it.
// The words and the timezones are taken from the firmware sources, so a difference between the two
// fails here and not in front of the owner.

import assert from "assert";
import { readFileSync } from "fs";

const repository = new URL("../../", import.meta.url);

function read(path) {
  return readFileSync(new URL(path, repository), "utf8");
}

function findAll(text, pattern) {
  return Array.from(text.matchAll(pattern), ([, found]) => found);
}

const minute = 60;
const hour = 60 * minute;

function makeFacts(overrides = {}) {
  const epoch = 1798200000;
  return { currentTime: "21:14:08", syncStatus: "synced", epoch, syncedAt: epoch - 12 * minute, ...overrides };
}

const unknownTime = { currentTime: "", epoch: 0, syncedAt: 0 };

function testEveryRefusalIsExplained({ explainClockError }) {
  const [, route] = read("src/web/LampWebServer.cpp").split("void LampWebServer::handleUpdateTimeSettings()");
  const codes = findAll(route.split("\n}")[0], /send\(400, .*\{\\"error\\":\\"([^"\\]+)\\"\}/g);
  assert.ok(codes.includes("invalid timezone"), "the sources must be read");
  for (const code of [...codes, "lamp-silent"]) {
    assert.doesNotMatch(explainClockError(code), /Неизвестная ошибка/, `no sentence for "${code}"`);
  }
  assert.match(explainClockError("lamp-http-500"), /^Лампа ответила ошибкой 500/);
  assert.match(explainClockError("something-new"), /^Неизвестная ошибка: something-new/);
}

function testEveryWordOfTheLampIsKnown({ describeClock }) {
  const [, body] = read("src/time/LampClock.cpp").split("const char* clockCheckToString(");
  const words = findAll(body.split("\n}")[0], /return "([a-z-]+)"/g);
  assert.ok(words.includes("no-answer"), "the words must be read");

  // A lamp that has just checked its clock knows the time.
  const wordsWithoutTime = words.filter((word) => word !== "synced");
  for (const [time, possible] of [[{}, words], [unknownTime, wordsWithoutTime]]) {
    const sentences = [...possible, "something-new"].map((syncStatus) =>
      describeClock(makeFacts({ ...time, syncStatus })),
    );
    assert.equal(new Set(sentences).size, sentences.length, sentences.join("\n"));
  }
}

function testTimezonesAreThoseOfTheLamp({ timezones }) {
  const [, list] = read("src/time/LocalTime.cpp").split("kTimezones[] = {");
  const known = findAll(list.split("};")[0], /"([^"]+)"/g);
  assert.ok(known.includes("MSK-3"), "the timezones must be read");
  assert.deepEqual(timezones.map(({ rule }) => rule).sort(), known.sort());
}

// "MSK-3" is three hours ahead of UTC: the sign is the opposite of the usual one.
function testNamesTellTheDistanceFromMoscow({ timezones }) {
  const russian = timezones.filter(({ name }) => name.includes("МСК"));
  assert.equal(russian.length, 11);
  for (const { rule, name } of russian) {
    const [, ahead] = /^[A-Z]+-(\d+)$/.exec(rule);
    const [, sign, distance] = /\(МСК(?:([+−])(\d+))?\)$/.exec(name);
    assert.equal(sign === "−" ? -distance : Number(distance ?? 0), ahead - 3, name);
  }
}

function testSentenceTellsWhenTheClockWasChecked({ describeClock }) {
  assert.equal(describeClock(makeFacts()), "На лампе 21:14, часы сверены 12 мин назад.");

  const { epoch } = makeFacts();
  const away = makeFacts({ syncStatus: "offline", syncedAt: epoch - 3 * hour });
  assert.match(describeClock(away), /^На лампе 21:14\. .*сверены 3 ч 0 мин назад\.$/);
  assert.match(describeClock({ ...away, syncStatus: "no-answer" }), /не отвечает.*сверены 3 ч 0 мин назад\.$/);
  // The clock of the chip outlives a restart, the memory of the last check does not.
  assert.match(describeClock({ ...away, syncedAt: 0 }), /после включения ещё не сверялись\.$/);
  // The check itself may set the clock back by a second.
  assert.match(describeClock(makeFacts({ syncedAt: epoch + 1 })), /сверены меньше минуты назад/);
}

function testNarrowLineSaysWhyThereIsNoTime({ describeClockLine }) {
  assert.equal(describeClockLine(makeFacts({ syncStatus: "offline" })), "21:14");
  assert.equal(describeClockLine(makeFacts({ ...unknownTime, syncStatus: "asking" })), "узнаю время…");
  assert.equal(describeClockLine(makeFacts({ ...unknownTime, syncStatus: "offline" })), "нет интернета");
  assert.equal(describeClockLine(makeFacts({ ...unknownTime, syncStatus: "no-answer" })), "нет интернета");
}

async function main() {
  const messages = await import("../.tmp-tests/clockMessages.js");
  testEveryRefusalIsExplained(messages);
  testEveryWordOfTheLampIsKnown(messages);
  testTimezonesAreThoseOfTheLamp(messages);
  testNamesTellTheDistanceFromMoscow(messages);
  testSentenceTellsWhenTheClockWasChecked(messages);
  testNarrowLineSaysWhyThereIsNoTime(messages);
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
