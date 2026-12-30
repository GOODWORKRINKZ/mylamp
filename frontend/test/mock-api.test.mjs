import assert from "assert";
import { readFileSync } from "fs";
import http from "http";
import { handleApi } from "../mockApi.mjs";

async function startMockServer() {
  const server = http.createServer((req, res) => {
    void handleApi(req, res).then((handled) => {
      if (!handled) {
        res.statusCode = 404;
        res.setHeader("Content-Type", "application/json; charset=utf-8");
        res.end(JSON.stringify({ error: "not found" }));
      }
    });
  });

  await new Promise((resolve) => {
    server.listen(0, "127.0.0.1", resolve);
  });

  const address = server.address();
  if (!address || typeof address === "string") {
    throw new Error("Failed to determine mock server address");
  }

  return {
    server,
    baseUrl: `http://127.0.0.1:${address.port}`,
  };
}

function requestJson(baseUrl, pathname, method = "GET", body = null, headers = {}) {
  return new Promise((resolve, reject) => {
    const request = http.request(
      `${baseUrl}${pathname}`,
      {
        method,
        headers,
      },
      (response) => {
        const chunks = [];
        response.on("data", (chunk) => chunks.push(chunk));
        response.on("end", () => {
          const text = Buffer.concat(chunks).toString("utf8");
          let payload = null;

          try {
            payload = text ? JSON.parse(text) : null;
          } catch (error) {
            reject(error);
            return;
          }

          resolve({ statusCode: response.statusCode || 0, payload });
        });
      },
    );

    request.on("error", reject);

    if (body) {
      request.write(body);
    }

    request.end();
  });
}

// A restarting lamp is silent for a while and then counts its time from the start again.
async function waitForRestart(baseUrl, scenario) {
  const askStatus = () => requestJson(baseUrl, "/api/status", "GET", null, { "X-Dev-Scenario": scenario });
  assert.equal((await askStatus()).statusCode, 503);

  let answer = await askStatus();
  for (let attempt = 0; answer.statusCode === 503 && attempt < 5; attempt += 1) {
    answer = await askStatus();
  }
  assert.equal(answer.statusCode, 200);
  assert.ok(answer.payload.uptimeSeconds < 60);
  assert.equal(answer.payload.resetReason, "software");
  return answer.payload;
}

// A lamp in its first minute, and the requests to it.
async function openScenario(baseUrl, scenario) {
  const headers = {
    "Content-Type": "application/x-www-form-urlencoded; charset=UTF-8",
    "X-Dev-Scenario": scenario,
  };
  await requestJson(baseUrl, "/__dev/reset", "POST", null, headers);
  return {
    ask: (path) => requestJson(baseUrl, path, "GET", null, headers),
    save: (path, form) => requestJson(baseUrl, path, "POST", form, headers),
  };
}

// Waits until the lamp has settled in some network.
async function followLamp(ask) {
  const links = [];
  for (let attempt = 0; attempt < 6; attempt += 1) {
    const { statusCode, payload } = await ask("/api/status");
    links.push(statusCode === 200 ? payload.networkLink : "silence");
    if (links.at(-1) !== "silence" && links.at(-1) !== "connecting") {
      return { links, status: payload };
    }
  }
  return { links, status: null };
}

// The mock lamp gets into the home network, does not get into it, or leaves the page behind,
// and tells about it with the same words as the real one.
async function testNetworkMoves(baseUrl) {
  const { ask, save: saveSettings } = await openScenario(baseUrl, "happy-path");
  const save = (form) => saveSettings("/api/settings/network", form);
  const { payload: ownNetwork } = await ask("/api/status");
  assert.equal(ownNetwork.networkMode, "ap");
  assert.equal(ownNetwork.networkLink, "access-point");
  assert.equal(ownNetwork.ownNetwork, "MYLAMP");
  assert.equal(ownNetwork.homeNetwork, "");
  assert.equal(ownNetwork.wifiRssiDbm, null);
  assert.deepEqual((await ask("/api/settings/network")).payload, {
    mode: "ap",
    accessPointName: "MYLAMP",
    clientSsid: "",
    clientPasswordSaved: false,
  });

  for (const [form, error] of [
    ["mode=mesh", "invalid-mode"],
    ["mode=client&clientSsid=", "network-name-required"],
    [`mode=client&clientSsid=${encodeURIComponent("ш".repeat(17))}`, "network-name-too-long"],
    [`mode=ap&accessPointName=${"a".repeat(33)}`, "network-name-too-long"],
    ["mode=client&clientSsid=HomeWiFi&clientPassword=1234567", "password-too-short"],
    [`mode=client&clientSsid=HomeWiFi&clientPassword=${"1".repeat(65)}`, "password-too-long"],
  ]) {
    assert.deepEqual(await save(form), { statusCode: 400, payload: { error } });
  }

  const saved = await save("mode=client&accessPointName=&clientSsid=HomeWiFi&clientPassword=secret123");
  assert.deepEqual(saved.payload, {
    mode: "client",
    accessPointName: "MYLAMP",
    clientSsid: "HomeWiFi",
    clientPasswordSaved: true,
  });
  const arrival = await followLamp(ask);
  assert.deepEqual(arrival.links, ["silence", "connecting", "connecting", "online"]);
  assert.equal(arrival.status.networkMode, "client");
  assert.equal(arrival.status.homeNetwork, "HomeWiFi");
  assert.equal(arrival.status.ownNetwork, "MYLAMP", "the page came through it");
  assert.equal(arrival.status.networkStatus, arrival.status.networkAddress);
  assert.equal(typeof arrival.status.wifiRssiDbm, "number");

  // A password left empty stays with its network and does not go to another one.
  assert.equal((await save("mode=client&clientSsid=HomeWiFi")).payload.clientPasswordSaved, true);
  await followLamp(ask);
  assert.equal((await save("mode=client&clientSsid=Neighbours")).payload.clientPasswordSaved, false);
  await followLamp(ask);

  await save("mode=client&clientSsid=HomeWiFi&clientPassword=wrong-password");
  const refusal = await followLamp(ask);
  assert.equal(refusal.status.networkLink, "fallback");
  assert.equal(refusal.status.networkProblem, "password-rejected");
  assert.equal(refusal.status.networkStatus, "AP: MYLAMP");

  const strangers = await openScenario(baseUrl, "offline-ish");
  const { payload: outOfReach } = await strangers.ask("/api/status");
  assert.equal(outOfReach.networkLink, "fallback");
  assert.equal(outOfReach.networkProblem, "network-not-found");

  // The home network stays remembered, but the page there has lost the lamp.
  const homely = await openScenario(baseUrl, "autoplay");
  const { payload: atHome } = await homely.ask("/api/status");
  assert.equal(atHome.networkLink, "online");
  assert.equal(atHome.ownNetwork, "");
  assert.equal((await homely.save("/api/settings/network", "mode=ap")).payload.clientSsid, atHome.homeNetwork);
  assert.equal((await followLamp(homely.ask)).status, null);
  await openScenario(baseUrl, "autoplay");
  assert.equal((await homely.ask("/api/status")).statusCode, 200);
}

// The mock lamp learns the time at home, like the real one, and takes the same timezones.
// The page is built against this stand-in, so it has to switch the way the lamp does.
async function testPower(baseUrl) {
  const headers = { "X-Dev-Scenario": "happy-path", "Content-Type": "application/x-www-form-urlencoded" };
  const power = async (body) => requestJson(baseUrl, "/api/power", "POST", body, headers);
  const status = async () => (await requestJson(baseUrl, "/api/status", "GET", null, headers)).payload;

  assert.deepEqual((await power("on=0")).payload, { on: false, offInSeconds: 0 });
  assert.deepEqual((await status()).power, { on: false, offInSeconds: 0 });
  assert.equal((await power("on=toggle")).payload.on, true);

  assert.equal((await power("offInMinutes=30")).payload.offInSeconds, 1800);
  assert.deepEqual((await power("offInMinutes=0")).payload, { on: true, offInSeconds: 0 });
  for (const nonsense of ["", "on=maybe", "offInMinutes=721", "on=1&offInMinutes=-5"]) {
    assert.equal((await power(nonsense)).statusCode, 400, nonsense);
  }

  await power("on=0");
  const { payload } = await requestJson(baseUrl, "/api/presets", "GET", null, headers);
  await requestJson(baseUrl, `/api/presets/${payload.items[0].id}/activate`, "POST", null, headers);
  assert.equal((await status()).power.on, true, "a chosen picture lights the lamp");
}

async function testClock(baseUrl) {
  const homely = await openScenario(baseUrl, "autoplay");
  const { payload: atHome } = await homely.ask("/api/time");
  assert.equal(atHome.syncStatus, "synced");
  assert.ok(Math.abs(atHome.epoch - Date.now() / 1000) < 5);
  assert.ok(atHome.syncedAt > 0 && atHome.syncedAt < atHome.epoch);

  // The memory of the last check does not outlive a restart: the lamp asks again.
  await requestJson(baseUrl, "/api/update/upload", "POST", "firmware", {
    "X-Dev-Scenario": "autoplay",
    "X-Firmware-Size": "8",
  });
  await waitForRestart(baseUrl, "autoplay");
  assert.ok((await homely.ask("/api/time")).payload.syncedAt > atHome.syncedAt);

  const { ask, save } = await openScenario(baseUrl, "happy-path");
  const unknown = { currentTime: "", timezone: "UTC0", epoch: 0, syncStatus: "offline", syncedAt: 0 };
  assert.deepEqual((await ask("/api/time")).payload, unknown);

  await save("/api/settings/network", "mode=client&clientSsid=HomeWiFi&clientPassword=secret123");
  const { status } = await followLamp(ask);
  assert.equal(status.syncStatus, "synced");
  assert.match(status.currentTime, /^\d\d:\d\d:\d\d$/);

  const source = readFileSync(new URL("../../src/time/LocalTime.cpp", import.meta.url), "utf8");
  const [, list] = source.split("kTimezones[] = {");
  const timezones = Array.from(list.split("};")[0].matchAll(/"([^"]+)"/g), ([, rule]) => rule);
  assert.ok(timezones.includes("MSK-3"), "the timezones must be read");
  for (const timezone of timezones) {
    const saved = await save("/api/settings/time", `timezone=${encodeURIComponent(timezone)}`);
    assert.deepEqual(saved, { statusCode: 200, payload: { timezone } });
  }

  await save("/api/settings/time", "timezone=MSK-3");
  for (const form of ["timezone=MSK", "timezone=", ""]) {
    const refusal = await save("/api/settings/time", form);
    assert.deepEqual(refusal, { statusCode: 400, payload: { error: "invalid timezone" } });
  }
  assert.deepEqual((await ask("/api/settings/time")).payload, { timezone: "MSK-3" });

  const { payload: moscow } = await ask("/api/time");
  const secondsOfDay = (moscow.epoch + 3 * 60 * 60) % (24 * 60 * 60);
  const [hours, minutes, seconds] = moscow.currentTime.split(":").map(Number);
  assert.equal((hours * 60 + minutes) * 60 + seconds, secondsOfDay);
}

// Told the truth once, the lamp shows it everywhere.
async function testThermometer(baseUrl) {
  const { ask, save } = await openScenario(baseUrl, "happy-path");
  const { payload: before } = await ask("/api/settings/sensor");
  assert.equal(before.offsetC, -14);
  assert.equal((await ask("/api/status")).payload.temperatureC, before.temperatureC);

  const { statusCode, payload } = await save("/api/settings/sensor", "actualC=21.5");
  assert.equal(statusCode, 200);
  assert.deepEqual([payload.temperatureC, payload.rawC], [21.5, before.rawC]);
  assert.equal((await ask("/api/status")).payload.temperatureC, 21.5);

  for (const [form, error] of [["", "invalid-temperature"], ["actualC=22,5", "invalid-temperature"], ["actualC=60", "too-far"]]) {
    assert.deepEqual(await save("/api/settings/sensor", form), { statusCode: 400, payload: { error } });
  }
  const missing = await openScenario(baseUrl, "sensor-missing");
  assert.equal((await missing.ask("/api/settings/sensor")).payload.temperatureC, null);
  assert.equal((await missing.save("/api/settings/sensor", "actualC=22")).payload.error, "no-sensor");
}

async function main() {
  const { server, baseUrl } = await startMockServer();

  const cleanup = () => new Promise((resolve) => server.close(resolve));

  try {
    const currentResponse = await requestJson(baseUrl, "/api/update/current", "GET", null, {
      "X-Dev-Scenario": "happy-path",
    });

    assert.equal(currentResponse.statusCode, 200);
    const currentPayload = currentResponse.payload;
    assert.equal(typeof currentPayload.channel, "string");
    assert.equal(typeof currentPayload.updateChannel, "string");
    assert.equal(typeof currentPayload.updateState, "string");
    assert.equal(typeof currentPayload.availableVersion, "string");

    const settingsResponse = await requestJson(baseUrl, "/api/update/settings", "GET", null, {
      "X-Dev-Scenario": "happy-path",
    });

    assert.equal(settingsResponse.statusCode, 200);
    const settingsPayload = settingsResponse.payload;
    assert.equal(settingsPayload.channel, "dev");

    const switchResponse = await requestJson(
      baseUrl,
      "/api/update/settings",
      "POST",
      "channel=stable",
      {
        "Content-Type": "application/x-www-form-urlencoded; charset=UTF-8",
        "X-Dev-Scenario": "happy-path",
      },
    );
    assert.equal(switchResponse.statusCode, 200);
    assert.equal(switchResponse.payload.channel, "stable");

    const stableCheckResponse = await requestJson(baseUrl, "/api/update/check", "POST", null, {
      "X-Dev-Scenario": "happy-path",
    });
    assert.equal(stableCheckResponse.statusCode, 200);
    assert.equal(stableCheckResponse.payload.channel, "stable");
    assert.equal(stableCheckResponse.payload.hasUpdate, false);

    const devCheckResponse = await requestJson(
      baseUrl,
      "/api/update/check",
      "POST",
      "channel=dev",
      {
        "Content-Type": "application/x-www-form-urlencoded; charset=UTF-8",
        "X-Dev-Scenario": "happy-path",
      },
    );
    assert.equal(devCheckResponse.statusCode, 200);
    assert.equal(devCheckResponse.payload.hasUpdate, true);
    assert.equal(typeof devCheckResponse.payload.version, "string");

    const postCheckCurrentResponse = await requestJson(baseUrl, "/api/update/current", "GET", null, {
      "X-Dev-Scenario": "happy-path",
    });
    assert.equal(postCheckCurrentResponse.statusCode, 200);
    assert.equal(postCheckCurrentResponse.payload.updateState, "available");
    assert.equal(postCheckCurrentResponse.payload.availableVersion, devCheckResponse.payload.version);
    // Looking into the other channel once does not change the one the lamp remembers.
    assert.equal(postCheckCurrentResponse.payload.updateChannel, "stable");

    const statusBefore = await requestJson(baseUrl, "/api/status", "GET", null, {
      "X-Dev-Scenario": "happy-path",
    });
    assert.ok(statusBefore.payload.uptimeSeconds > 3600);

    const installResponse = await requestJson(baseUrl, "/api/update/install", "POST", null, {
      "X-Dev-Scenario": "happy-path",
    });
    assert.equal(installResponse.statusCode, 200);
    assert.equal(installResponse.payload.success, true);
    assert.equal(installResponse.payload.rebooting, true);

    const installedStatus = await waitForRestart(baseUrl, "happy-path");
    assert.equal(`dev-${installedStatus.version}`, devCheckResponse.payload.version);

    const postInstallCurrentResponse = await requestJson(baseUrl, "/api/update/current", "GET", null, {
      "X-Dev-Scenario": "happy-path",
    });
    assert.equal(postInstallCurrentResponse.statusCode, 200);
    assert.equal(postInstallCurrentResponse.payload.version, installedStatus.version);
    assert.equal(postInstallCurrentResponse.payload.updateState, "idle");
    assert.equal(postInstallCurrentResponse.payload.availableVersion, "");

    const resetResponse = await requestJson(baseUrl, "/__dev/reset", "POST", null, {
      "X-Dev-Scenario": "happy-path",
    });
    assert.equal(resetResponse.statusCode, 200);

    const postResetCurrentResponse = await requestJson(baseUrl, "/api/update/current", "GET", null, {
      "X-Dev-Scenario": "happy-path",
    });
    assert.equal(postResetCurrentResponse.statusCode, 200);
    assert.equal(postResetCurrentResponse.payload.updateState, "idle");
    assert.equal(postResetCurrentResponse.payload.updateChannel, "dev");

    // A file without the page's own header comes from somebody else's page.
    const foreignUpload = await requestJson(baseUrl, "/api/update/upload", "POST", "firmware", {
      "X-Dev-Scenario": "happy-path",
    });
    assert.equal(foreignUpload.statusCode, 403);
    assert.deepEqual(foreignUpload.payload, { success: false, error: "upload-forbidden" });

    const uploadResponse = await requestJson(baseUrl, "/api/update/upload", "POST", "firmware", {
      "X-Dev-Scenario": "happy-path",
      "X-Firmware-Size": "8",
    });
    assert.equal(uploadResponse.statusCode, 200);
    assert.deepEqual(uploadResponse.payload, { success: true, rebooting: true });
    const uploadedStatus = await waitForRestart(baseUrl, "happy-path");
    assert.notEqual(uploadedStatus.version, postResetCurrentResponse.payload.version);

    // A refused firmware changes nothing, and the release found before can be tried again.
    const refusedUpload = await requestJson(baseUrl, "/api/update/upload", "POST", "firmware", {
      "X-Dev-Scenario": "ota-error",
      "X-Firmware-Size": "8",
    });
    assert.equal(refusedUpload.statusCode, 400);
    assert.equal(refusedUpload.payload.error, "firmware-other-hardware");

    const refusedInstall = await requestJson(baseUrl, "/api/update/install", "POST", null, {
      "X-Dev-Scenario": "ota-error",
    });
    assert.equal(refusedInstall.statusCode, 400);
    assert.equal(refusedInstall.payload.error, "checksum-mismatch");

    const afterRefusal = await requestJson(baseUrl, "/api/update/current", "GET", null, {
      "X-Dev-Scenario": "ota-error",
    });
    assert.equal(afterRefusal.statusCode, 200);
    assert.equal(afterRefusal.payload.updateState, "error");
    assert.equal(afterRefusal.payload.updateError, "checksum-mismatch");
    assert.notEqual(afterRefusal.payload.availableVersion, "");

    await testNetworkMoves(baseUrl);
    await testClock(baseUrl);
    await testThermometer(baseUrl);
    await testPower(baseUrl);
  } finally {
    await cleanup();
  }
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});