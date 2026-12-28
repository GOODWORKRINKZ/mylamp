// The lamp tells about its network with short words and the page makes sentences of them. The words
// are taken from the firmware sources, so a new one without a sentence fails here and not in front
// of the owner.

import assert from "assert";
import { readFileSync } from "fs";

const repository = new URL("../../", import.meta.url);

function read(path) {
  return readFileSync(new URL(path, repository), "utf8");
}

function findAll(text, pattern) {
  return Array.from(text.matchAll(pattern), ([, found]) => found);
}

function makeFacts(overrides = {}) {
  return {
    networkLink: "online",
    networkAddress: "192.168.1.50",
    networkProblem: "",
    homeNetwork: "HomeWiFi",
    ownNetwork: "",
    ...overrides,
  };
}

const homeChoice = { mode: "client", accessPointName: "MYLAMP", clientSsid: "HomeWiFi" };
const ownChoice = { mode: "ap", accessPointName: "MYLAMP", clientSsid: "HomeWiFi" };

function testEveryErrorCodeIsExplained({ explainNetworkError }) {
  const codes = findAll(read("src/web/NetworkSettingsJson.cpp"), /"([a-z]+(?:-[a-z]+)+)"/g);
  assert.ok(codes.includes("invalid-mode") && codes.includes("password-too-long"), "the sources must be read");
  for (const code of [...codes, "lamp-silent"]) {
    assert.doesNotMatch(explainNetworkError(code), /Неизвестная ошибка/, `no sentence for "${code}"`);
  }
  assert.match(explainNetworkError("lamp-http-500"), /^Лампа ответила ошибкой 500/);
  assert.match(explainNetworkError("something-new"), /^Неизвестная ошибка: something-new/);
}

function testEveryWordOfTheReportIsKnown({ describeNetwork, describeNetworkLine }) {
  const [linkWords, problemWords] = ["linkToString", "problemToString"].map((name) => {
    const [, body] = read("src/network/NetworkReport.cpp").split(`const char* ${name}(`);
    return findAll(body.split("\n}")[0], /return "([a-z-]+)"/g);
  });
  assert.ok(linkWords.includes("fallback") && problemWords.includes("password-rejected"), "the words must be read");

  const strangeLine = describeNetworkLine(makeFacts({ networkLink: "something-new" }));
  for (const networkLink of linkWords) {
    const facts = makeFacts({ networkLink, ownNetwork: "MYLAMP" });
    assert.doesNotMatch(describeNetwork(facts), /не сказала/, `no sentence for "${networkLink}"`);
    assert.notEqual(describeNetworkLine(facts), strangeLine, `no line for "${networkLink}"`);
  }

  const describeFallback = (networkProblem) =>
    describeNetwork(makeFacts({ networkLink: "fallback", ownNetwork: "MYLAMP", networkProblem }));
  for (const problem of problemWords) {
    assert.notEqual(describeFallback(problem), describeFallback(""), `no sentence for "${problem}"`);
  }
}

function testAddressesAreThoseOfTheLamp({ describeNetwork, describeNetworkLine, describeDeparture }) {
  const [hostName] = findAll(read("include/boards/CylinderC3.h"), /kHostName\[\] = "([a-z0-9-]+)"/g);
  assert.ok(hostName, "the name of the lamp must be read");
  const byName = new RegExp(`http://${hostName}\\.local[ .]`);

  assert.match(describeNetwork(makeFacts()), byName);
  assert.match(describeNetwork(makeFacts()), /http:\/\/192\.168\.1\.50 /);
  assert.equal(describeNetworkLine(makeFacts()), "192.168.1.50");

  assert.match(describeDeparture(homeChoice), byName);
  assert.match(describeDeparture(homeChoice), /HomeWiFi.*MYLAMP/);
  assert.match(describeDeparture(ownChoice), /«MYLAMP».*http:\/\/192\.168\.4\.1/);
}

// Those who read it have just lost the lamp: a wrong password would leave them without it.
function testPasswordIsThatOfTheOwnNetwork({ describeMode, describeDeparture }) {
  const [password] = findAll(read("include/AppConfig.h"), /kAccessPointPassword\[\] = "([^"]+)"/g);
  assert.ok(password, "the password must be read");
  for (const text of [describeMode("ap"), describeDeparture(homeChoice), describeDeparture(ownChoice)]) {
    assert.ok(text.includes(`пароль ${password}`) || text.includes(`пароль от неё ${password}`), text);
  }
}

function testArrivalSendsHomeThoseInTheOwnNetwork({ describeNetwork }) {
  assert.doesNotMatch(describeNetwork(makeFacts()), /MYLAMP/);
  assert.match(describeNetwork(makeFacts({ ownNetwork: "MYLAMP" })), /«MYLAMP», перейди в «HomeWiFi»/);
}

function testChangeIsOverWhenTheLampHasTried({ isSettled }) {
  assert.ok(isSettled(makeFacts(), homeChoice));
  assert.ok(isSettled(makeFacts({ networkLink: "fallback" }), homeChoice));
  assert.ok(!isSettled(makeFacts({ networkLink: "connecting" }), homeChoice));
  assert.ok(!isSettled(makeFacts({ networkLink: "access-point", homeNetwork: "" }), homeChoice));
  assert.ok(!isSettled(makeFacts({ homeNetwork: "Neighbours" }), homeChoice), "that is the previous network");

  assert.ok(isSettled(makeFacts({ networkLink: "access-point", homeNetwork: "" }), ownChoice));
  assert.ok(!isSettled(makeFacts(), ownChoice));
}

async function main() {
  const messages = await import("../.tmp-tests/networkMessages.js");
  testEveryErrorCodeIsExplained(messages);
  testEveryWordOfTheReportIsKnown(messages);
  testAddressesAreThoseOfTheLamp(messages);
  testPasswordIsThatOfTheOwnNetwork(messages);
  testArrivalSendsHomeThoseInTheOwnNetwork(messages);
  testChangeIsOverWhenTheLampHasTried(messages);
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
