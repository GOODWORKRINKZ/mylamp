const scenarioHeader = "x-dev-scenario";

const runningVersion = "main-5e4a19a";
const newDevVersion = "dev-main-a1b2c3d-20261225-101500";
// The version inside a file from the computer is not known until the lamp runs it.
const uploadedVersion = "main-0f0f0f0";

const uptimeAtFirstMs = 5 * 60 * 60 * 1000;
// A restarting lamp leaves this many requests without an answer.
const silentRequestsOnRestart = 2;

const addressAtHome = "192.168.1.50";
const addressInOwnNetwork = "192.168.4.1";
// The home network of the mock lets everybody in except for this password.
const rejectedPassword = "wrong-password";
// The lamp tells this many times that it is still on its way into the home network.
const reportsOnTheWayHome = 2;

const clockCheckAgeAtFirstMs = 12 * 60 * 1000;
// The timezones of src/time/LocalTime.cpp and the names Node knows them by.
const timezoneNames = new Map([
  ["UTC0", "UTC"],
  ["EET-2", "Europe/Kaliningrad"],
  ["MSK-3", "Europe/Moscow"],
  ["SAMT-4", "Europe/Samara"],
  ["YEKT-5", "Asia/Yekaterinburg"],
  ["OMST-6", "Asia/Omsk"],
  ["KRAT-7", "Asia/Krasnoyarsk"],
  ["IRKT-8", "Asia/Irkutsk"],
  ["YAKT-9", "Asia/Yakutsk"],
  ["VLAT-10", "Asia/Vladivostok"],
  ["MAGT-11", "Asia/Magadan"],
  ["PETT-12", "Asia/Kamchatka"],
  ["CET-1CEST,M3.5.0,M10.5.0/3", "Europe/Berlin"],
  ["EET-2EEST,M3.5.0/3,M10.5.0/4", "Europe/Kiev"],
  ["EST5EDT,M3.2.0/2,M11.1.0/2", "America/New_York"],
  ["PST8PDT,M3.2.0/2,M11.1.0/2", "America/Los_Angeles"],
]);

const defaultScenarioId = "happy-path";
const validScenarios = new Set([
  "happy-path",
  "autoplay",
  "dsl-error",
  "offline-ish",
  "ota-error",
  "sensor-missing",
]);

const snippetSources = {
  "warm-waves": `effect "warm_waves"

sprite band {
  bitmap """
  ####
  """
}

layer wave {
  use band
  color rgb(255, 160, 80)
  x = 2
  y = 6
  scale = 3
  visible = 1
}`,
  clock: `effect "clock"

sprite dot {
  bitmap """
  #
  """
}

layer indicator {
  use dot
  color rgb(80, 180, 255)
  x = 15
  y = 7
  scale = 2
  visible = 1
}`,
  heart: `effect "heart"

sprite heart {
  bitmap """
  .##.##.
  #######
  #######
  .#####.
  ..###..
  ...#...
  """
}

layer love {
  use heart
  color rgb(255, 50, 90)
  x = 10
  y = 4
  scale = 2
  visible = 1
}`,
};

const scenarioState = new Map();

function getScenarioId(req) {
  const headerValue = req.headers[scenarioHeader];
  const candidate = Array.isArray(headerValue) ? headerValue[0] : headerValue;
  return candidate && validScenarios.has(candidate) ? candidate : defaultScenarioId;
}

function makePreset(id, name, source, tags) {
  const now = "2026-03-23T18:45:00Z";
  return {
    id,
    name,
    source,
    createdAt: now,
    updatedAt: now,
    tags,
    options: { brightnessCap: 0.35 },
  };
}

function makePlaylist() {
  return {
    id: "evening",
    name: "Evening Loop",
    repeat: true,
    entries: [
      { presetId: "warm-waves", durationSec: 90, enabled: true },
      { presetId: "clock", durationSec: 60, enabled: true },
    ],
  };
}

function makeNetworkSettings(overrides = {}) {
  return {
    mode: "ap",
    accessPointName: "MYLAMP",
    clientSsid: "",
    clientPassword: "",
    ...overrides,
  };
}

function describeNetworkSettings({ mode, accessPointName, clientSsid, clientPassword }) {
  return { mode, accessPointName, clientSsid, clientPasswordSaved: clientPassword !== "" };
}

// The same rules and codes as in src/web/NetworkSettingsJson.cpp.
function findNetworkMistake({ mode, accessPointName = "", clientSsid = "", clientPassword = "" }) {
  if (mode !== "client" && mode !== "ap") {
    return "invalid-mode";
  }
  if (Buffer.byteLength(accessPointName) > 32) {
    return "network-name-too-long";
  }
  if (mode === "ap") {
    return "";
  }
  if (!clientSsid) {
    return "network-name-required";
  }
  if (Buffer.byteLength(clientSsid) > 32) {
    return "network-name-too-long";
  }
  const passwordBytes = Buffer.byteLength(clientPassword);
  if (passwordBytes > 0 && passwordBytes < 8) {
    return "password-too-short";
  }
  return passwordBytes > 64 ? "password-too-long" : "";
}

function saveNetworkSettings(settings, { mode, accessPointName, clientSsid, clientPassword }) {
  settings.mode = mode;
  settings.accessPointName = accessPointName || "MYLAMP";
  if (mode === "client") {
    if (clientPassword || clientSsid !== settings.clientSsid) {
      settings.clientPassword = clientPassword || "";
    }
    settings.clientSsid = clientSsid;
  }
}

// Where the lamp ends up with these settings.
function findNetworkPlace(scenarioId, { mode, clientPassword }) {
  if (mode === "ap") {
    return { link: "access-point", problem: "", ownNetworkUp: true };
  }
  if (scenarioId === "offline-ish") {
    return { link: "fallback", problem: "network-not-found", ownNetworkUp: true };
  }
  if (clientPassword === rejectedPassword) {
    return { link: "fallback", problem: "password-rejected", ownNetworkUp: true };
  }
  return { link: "online", problem: "", ownNetworkUp: false };
}

function moveLamp(state, scenarioId) {
  const previous = state.network;
  const next = findNetworkPlace(scenarioId, state.networkSettings);
  if (next.link === "access-point") {
    // The page was opened in the home network and stays there without the lamp.
    state.silentRequests = previous.link === "online" ? Infinity : 0;
    state.network = next;
    return;
  }

  // Its own network changes the channel together with the only radio and is lost for a moment.
  state.silentRequests = 1;
  state.reportsOnTheWay = reportsOnTheWayHome;
  state.network = { link: "connecting", problem: "", ownNetworkUp: previous.ownNetworkUp };
  state.nextNetwork = { ...next, ownNetworkUp: next.ownNetworkUp || previous.ownNetworkUp };
}

function comeCloserToHome(state) {
  if (state.network.link !== "connecting") {
    return;
  }
  if (state.reportsOnTheWay > 0) {
    state.reportsOnTheWay -= 1;
  } else {
    state.network = state.nextNetwork;
  }
}

// The same words as in src/network/NetworkReport.cpp.
function reportNetwork({ network, networkSettings }) {
  const { accessPointName, clientSsid } = networkSettings;
  const { link, problem, ownNetworkUp } = network;
  const online = link === "online";
  const connecting = link === "connecting";
  return {
    networkMode: online || connecting ? "client" : "ap",
    networkStatus: online ? addressAtHome : connecting ? `WiFi: ${clientSsid}` : `AP: ${accessPointName}`,
    networkLink: link,
    networkAddress: online ? addressAtHome : ownNetworkUp ? addressInOwnNetwork : "",
    networkProblem: problem,
    homeNetwork: link === "access-point" ? "" : clientSsid,
    ownNetwork: ownNetworkUp ? accessPointName : "",
    wifiRssiDbm: online ? -67 : null,
  };
}

function makeTimeSettings(overrides = {}) {
  return {
    timezone: "UTC0",
    ...overrides,
  };
}

function formatLocalTime(moment, timezone) {
  const format = new Intl.DateTimeFormat("en-GB", { timeZone: timezoneNames.get(timezone), timeStyle: "medium" });
  return format.format(moment);
}

// The lamp learns the time at home, from the internet, and keeps it wherever it goes next.
// The words are those of src/time/LampClock.cpp.
function reportClock(state) {
  const { timezone } = state.timeSettings;
  const online = state.network.link === "online";
  const now = Date.now();
  if (online && state.clockCheckedAt === 0) {
    state.clockCheckedAt = now;
  }
  const isKnown = state.clockCheckedAt > 0;
  return {
    currentTime: isKnown ? formatLocalTime(now, timezone) : "",
    timezone,
    epoch: isKnown ? Math.floor(now / 1000) : 0,
    syncStatus: online ? "synced" : "offline",
    syncedAt: Math.floor(state.clockCheckedAt / 1000),
  };
}

// The lamp warms its own sensor.
const insideWarmerBy = 14;

function toHundredths(value) {
  return Math.round(value * 100) / 100;
}

// What the page is shown is what the lamp shows; the refusals are those of src/web/ThermometerJson.cpp.
function setThermometer(status, actualC) {
  const actual = Number(actualC || "none");
  if (!(actual >= -30 && actual <= 60)) {
    return "invalid-temperature";
  }
  if (status.temperatureC === null) {
    return "no-sensor";
  }
  const { rawC } = reportThermometer(status);
  if (rawC - actual > 50 || rawC - actual < -7) {
    return "too-far";
  }
  Object.assign(status, { temperatureC: actual, sensorC: rawC });
  return "";
}

function reportThermometer({ temperatureC, humidityPercent, sensorC }) {
  if (temperatureC === null) {
    return { temperatureC, humidityPercent, rawC: null, rawHumidityPercent: null, offsetC: null };
  }
  const rawC = sensorC ?? toHundredths(temperatureC + insideWarmerBy);
  const rawHumidityPercent = toHundredths(humidityPercent * 0.45);
  return { temperatureC, humidityPercent, rawC, rawHumidityPercent, offsetC: toHundredths(temperatureC - rawC) };
}

function createMockState(scenarioId) {
  const presets = [
    makePreset("upside-down", "Изнанка", snippetSources["upside-down"], ["dark", "atmospheric"]),
    makePreset("clock", "Часы", snippetSources.clock, ["utility"]),
    makePreset("heart", "Летающее сердечко", snippetSources.heart, ["kids"]),
  ];
  const playlists = [makePlaylist()];
  const common = {
    version: runningVersion,
    channel: "dev",
    board: "esp32-c3-supermini",
    activeEffect: "boot-solid",
  };

  switch (scenarioId) {
    case "autoplay":
      return {
        networkSettings: makeNetworkSettings({ mode: "client", clientSsid: "HomeWiFi", clientPassword: "secret123" }),
        timeSettings: makeTimeSettings({ timezone: "EET-2EEST,M3.5.0/3,M10.5.0/4" }),
        presets,
        playlists,
        status: {
          ...common,
          sensorStatus: "Sensor: ok",
          temperatureC: 24.6,
          humidityPercent: 41.2,
          activePresetId: "clock",
          activePresetName: "Часы",
          autoplayEnabled: true,
          activePlaylistId: "evening",
          liveErrorSummary: "",
        },
        update: createUpdateSnapshot(common, {
          updateChannel: "dev",
          updateState: "up-to-date",
        }),
      };
    case "dsl-error":
      return {
        networkSettings: makeNetworkSettings(),
        timeSettings: makeTimeSettings({ timezone: "MSK-3" }),
        presets,
        playlists,
        status: {
          ...common,
          sensorStatus: "Sensor: ok",
          temperatureC: 23.1,
          humidityPercent: 44.8,
          activePresetId: "warm-waves",
          activePresetName: "Теплые волны",
          autoplayEnabled: false,
          activePlaylistId: "",
          liveErrorSummary: "Строка 4: неизвестная функция hum(). Возможно, ты хотел humidity().",
        },
        update: createUpdateSnapshot(common, {
          updateChannel: "dev",
          updateState: "available",
          availableVersion: newDevVersion,
        }),
      };
    case "offline-ish":
      return {
        networkSettings: makeNetworkSettings({ mode: "client", clientSsid: "OfficeWiFi", clientPassword: "secret123" }),
        timeSettings: makeTimeSettings({ timezone: "CET-1CEST,M3.5.0,M10.5.0/3" }),
        presets,
        playlists,
        status: {
          ...common,
          sensorStatus: "Sensor: stale",
          temperatureC: 22.4,
          humidityPercent: 39.7,
          activePresetId: "heart",
          activePresetName: "Летающее сердечко",
          autoplayEnabled: false,
          activePlaylistId: "",
          liveErrorSummary: "",
        },
        update: createUpdateSnapshot(common, {
          updateChannel: "dev",
          updateState: "error",
          updateError: "connection-failed",
        }),
      };
    case "sensor-missing":
      return {
        networkSettings: makeNetworkSettings(),
        timeSettings: makeTimeSettings(),
        presets,
        playlists,
        status: {
          ...common,
          sensorStatus: "Sensor: unavailable",
          temperatureC: null,
          humidityPercent: null,
          activePresetId: "warm-waves",
          activePresetName: "Теплые волны",
          autoplayEnabled: false,
          activePlaylistId: "",
          liveErrorSummary: "",
        },
        update: createUpdateSnapshot(common, {
          updateChannel: "stable",
          updateState: "idle",
        }),
      };
    case "ota-error":
      return {
        networkSettings: makeNetworkSettings(),
        timeSettings: makeTimeSettings(),
        presets,
        playlists,
        status: {
          ...common,
          sensorStatus: "Sensor: ok",
          temperatureC: 24.0,
          humidityPercent: 40.4,
          activePresetId: "warm-waves",
          activePresetName: "Теплые волны",
          autoplayEnabled: false,
          activePlaylistId: "",
          liveErrorSummary: "",
        },
        update: createUpdateSnapshot(common, {
          updateChannel: "dev",
          updateState: "available",
          availableVersion: newDevVersion,
        }),
      };
    case "happy-path":
    default:
      return {
        networkSettings: makeNetworkSettings(),
        timeSettings: makeTimeSettings(),
        presets,
        playlists,
        status: {
          ...common,
          sensorStatus: "Sensor: ok",
          temperatureC: 24.2,
          humidityPercent: 40.1,
          activePresetId: "warm-waves",
          activePresetName: "Теплые волны",
          autoplayEnabled: false,
          activePlaylistId: "",
          liveErrorSummary: "",
        },
        update: createUpdateSnapshot(common, {
          updateChannel: "dev",
          updateState: "idle",
        }),
      };
  }
}

function withDeviceDefaults(state, scenarioId) {
  state.display = { brightness: 32, maxBrightness: 96 };
  state.power = { on: true, offAt: 0 };
  state.startedAt = Date.now() - uptimeAtFirstMs;
  state.silentRequests = 0;
  state.network = findNetworkPlace(scenarioId, state.networkSettings);
  state.clockCheckedAt = state.network.link === "online" ? Date.now() - clockCheckAgeAtFirstMs : 0;
  Object.assign(state.status, {
    resetReason: "power-on",
    freeHeapBytes: 143360,
    minFreeHeapBytes: 98304,
    largestFreeBlockBytes: 110592,
    fps: 58,
    loopUs: 16400,
    avgFrameTimeUs: 16400,
    minFrameTimeUs: 15900,
    maxFrameTimeUs: 17800,
  });
  return state;
}

function restartWith(state, version) {
  Object.assign(state.status, { version, resetReason: "software" });
  state.update = createUpdateSnapshot(state.status, { updateChannel: state.update.updateChannel });
  state.startedAt = Date.now();
  state.clockCheckedAt = 0;
  state.silentRequests = silentRequestsOnRestart;
}

function reportPower({ power }) {
  if (power.offAt > 0 && Date.now() >= power.offAt) {
    Object.assign(power, { on: false, offAt: 0 });
  }
  return { on: power.on, offInSeconds: power.offAt > 0 ? Math.ceil((power.offAt - Date.now()) / 1000) : 0 };
}

// The rules of src/web/PowerApi.cpp. False: the lamp refuses.
function switchPower({ power }, { on = "", offInMinutes = "" }) {
  if (offInMinutes !== "") {
    const minutes = /^\d{1,4}$/.test(offInMinutes) ? Number(offInMinutes) : NaN;
    if (!(minutes <= 720)) {
      return false;
    }
    if (minutes > 0 || power.offAt > 0) {
      Object.assign(power, { on: true, offAt: minutes > 0 ? Date.now() + minutes * 60_000 : 0 });
    }
    return true;
  }
  const wanted = { 1: true, true: true, 0: false, false: false, toggle: !power.on }[on];
  if (wanted === undefined) {
    return false;
  }
  Object.assign(power, { on: wanted, offAt: 0 });
  return true;
}

function getState(scenarioId) {
  if (!scenarioState.has(scenarioId)) {
    scenarioState.set(scenarioId, withDeviceDefaults(createMockState(scenarioId), scenarioId));
  }
  return scenarioState.get(scenarioId);
}

// Mock frame: a slow plasma plus a bright orbiting dot, so the preview has motion
// without a real lamp. Layout = GET /api/frame on the device (16 rows × 32 cols × RGB).
function hsvToRgbBytes(h, s, v) {
  const hue = (((h % 360) + 360) % 360) / 60;
  const c = v * s;
  const x = c * (1 - Math.abs((hue % 2) - 1));
  let r = 0;
  let g = 0;
  let b = 0;
  if (hue < 1) { r = c; g = x; } else if (hue < 2) { r = x; g = c; } else if (hue < 3) { g = c; b = x; }
  else if (hue < 4) { g = x; b = c; } else if (hue < 5) { r = x; b = c; } else { r = c; b = x; }
  const m = v - c;
  return [Math.round((r + m) * 255), Math.round((g + m) * 255), Math.round((b + m) * 255)];
}

export function buildMockFrame(nowMs = Date.now()) {
  const cols = 32;
  const rows = 16;
  const t = nowMs / 1000;
  const bytes = Buffer.alloc(cols * rows * 3);
  for (let row = 0; row < rows; row++) {
    for (let col = 0; col < cols; col++) {
      const nx = col / cols;
      const ny = row / (rows - 1);
      const hue = Math.sin(nx * Math.PI * 4 + t) * 30 + Math.cos(ny * 6 + t * 0.7) * 30 + t * 20;
      const value = 0.25 + 0.25 * Math.sin(nx * Math.PI * 2 + ny * 4 + t);
      const [r, g, b] = hsvToRgbBytes(hue, 1, value);
      const index = (row * cols + col) * 3;
      bytes[index] = r;
      bytes[index + 1] = g;
      bytes[index + 2] = b;
    }
  }
  const dotCol = Math.floor((((t * 6) % cols) + cols) % cols);
  const dotRow = Math.floor(8 + 5 * Math.sin(t * 1.3));
  const index = (dotRow * cols + dotCol) * 3;
  bytes[index] = 255;
  bytes[index + 1] = 240;
  bytes[index + 2] = 200;
  return bytes;
}

function resetState(scenarioId) {
  const seeded = withDeviceDefaults(createMockState(scenarioId), scenarioId);
  scenarioState.set(scenarioId, seeded);
  return seeded;
}

function sendJson(res, statusCode, payload) {
  res.statusCode = statusCode;
  res.setHeader("Content-Type", "application/json; charset=utf-8");
  res.end(JSON.stringify(payload));
}

function readBody(req) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    req.on("data", (chunk) => chunks.push(Buffer.isBuffer(chunk) ? chunk : Buffer.from(chunk)));
    req.on("end", () => resolve(Buffer.concat(chunks).toString("utf8")));
    req.on("error", reject);
  });
}

function parseJson(body) {
  if (!body.trim()) {
    return null;
  }

  try {
    return JSON.parse(body);
  } catch {
    return null;
  }
}

function parseRequestBody(body) {
  const json = parseJson(body);
  if (json) {
    return json;
  }

  const params = new URLSearchParams(body);
  const parsed = {};

  for (const [key, value] of params.entries()) {
    parsed[key] = value;
  }

  return parsed;
}

function createUpdateSnapshot(status, overrides = {}) {
  return {
    version: status.version,
    channel: status.channel,
    board: status.board,
    hardwareType: "c3-cylinder32x16",
    updateChannel: status.channel,
    updateState: "idle",
    availableVersion: "",
    updateError: "",
    ...overrides,
  };
}

function findPreset(state, presetId) {
  return state.presets.find((preset) => preset.id === presetId);
}

function findPlaylist(state, playlistId) {
  return state.playlists.find((playlist) => playlist.id === playlistId);
}

function buildDslResponse(scenarioId) {
  if (scenarioId === "dsl-error") {
    return {
      ok: false,
      errors: [
        {
          line: 4,
          column: 9,
          message: "Неизвестная функция hum(). Возможно, ты хотел humidity().",
        },
      ],
    };
  }

  return { ok: true, errors: [] };
}

export async function handleApi(req, res) {
  const url = new URL(req.url || "/", "http://localhost");
  const pathname = url.pathname;
  const method = req.method || "GET";
  const scenarioId = getScenarioId(req);
  const state = getState(scenarioId);

  if (pathname === "/__dev/reset" && method === "POST") {
    sendJson(res, 200, { ok: true, scenario: scenarioId, status: resetState(scenarioId).status });
    return true;
  }

  if (pathname.startsWith("/api/") && state.silentRequests > 0) {
    state.silentRequests -= 1;
    sendJson(res, 503, { error: "lamp-silent" });
    return true;
  }

  if (pathname === "/api/frame" && method === "GET") {
    res.statusCode = 200;
    res.setHeader("Content-Type", "application/octet-stream");
    res.setHeader("Cache-Control", "no-store");
    res.end(reportPower(state).on ? buildMockFrame() : Buffer.alloc(16 * 32 * 3));
    return true;
  }

  if (pathname === "/api/power" && (method === "GET" || method === "POST")) {
    if (method === "POST" && !switchPower(state, parseRequestBody(await readBody(req)))) {
      sendJson(res, 400, { error: "on=1, on=0, on=toggle or offInMinutes=0..720 is required" });
      return true;
    }
    sendJson(res, 200, reportPower(state));
    return true;
  }

  if (pathname === "/api/settings/display" && method === "GET") {
    sendJson(res, 200, state.display);
    return true;
  }

  if (pathname === "/api/settings/display" && method === "POST") {
    const body = parseRequestBody(await readBody(req));
    const requested = Number.parseInt(String(body.brightness ?? ""), 10);
    if (!Number.isFinite(requested)) {
      sendJson(res, 400, { error: "brightness is required" });
      return true;
    }
    state.display.brightness = Math.min(state.display.maxBrightness, Math.max(1, requested));
    sendJson(res, 200, state.display);
    return true;
  }

  if (pathname === "/api/status" && method === "GET") {
    comeCloserToHome(state);
    const uptimeSeconds = Math.floor((Date.now() - state.startedAt) / 1000);
    const { currentTime, syncStatus } = reportClock(state);
    const power = reportPower(state);
    sendJson(res, 200, { ...state.status, power, ...reportNetwork(state), currentTime, syncStatus, uptimeSeconds });
    return true;
  }

  if (pathname === "/api/time" && method === "GET") {
    sendJson(res, 200, reportClock(state));
    return true;
  }

  if (pathname === "/api/settings/network" && method === "GET") {
    sendJson(res, 200, describeNetworkSettings(state.networkSettings));
    return true;
  }

  if (pathname === "/api/settings/network" && method === "POST") {
    const payload = parseRequestBody(await readBody(req));
    const error = findNetworkMistake(payload);
    if (error) {
      sendJson(res, 400, { error });
      return true;
    }

    saveNetworkSettings(state.networkSettings, payload);
    moveLamp(state, scenarioId);
    sendJson(res, 200, describeNetworkSettings(state.networkSettings));
    return true;
  }

  if (pathname === "/api/settings/time" && method === "GET") {
    sendJson(res, 200, { timezone: state.timeSettings.timezone });
    return true;
  }

  if (pathname === "/api/settings/time" && method === "POST") {
    const { timezone } = parseRequestBody(await readBody(req));
    if (!timezoneNames.has(timezone)) {
      sendJson(res, 400, { error: "invalid timezone" });
      return true;
    }

    state.timeSettings.timezone = timezone;
    sendJson(res, 200, { timezone });
    return true;
  }

  if (pathname === "/api/settings/sensor" && (method === "GET" || method === "POST")) {
    if (method === "POST") {
      const error = setThermometer(state.status, parseRequestBody(await readBody(req)).actualC);
      if (error) {
        sendJson(res, 400, { error });
        return true;
      }
    }
    sendJson(res, 200, reportThermometer(state.status));
    return true;
  }

  if (pathname === "/api/update/current" && method === "GET") {
    sendJson(res, 200, state.update);
    return true;
  }

  if (pathname === "/api/update/settings" && method === "GET") {
    sendJson(res, 200, { channel: state.update.updateChannel });
    return true;
  }

  if (pathname === "/api/update/settings" && method === "POST") {
    const payload = parseRequestBody(await readBody(req));
    const channel = payload && (payload.channel === "stable" || payload.channel === "dev") ? payload.channel : "";
    if (!channel) {
      sendJson(res, 400, { error: "invalid update channel" });
      return true;
    }

    state.update.updateChannel = channel;
    sendJson(res, 200, { channel });
    return true;
  }

  if (pathname === "/api/update/check" && method === "POST") {
    const payload = parseRequestBody(await readBody(req));
    const channel = payload.channel === "stable" || payload.channel === "dev" ? payload.channel : state.update.updateChannel;
    const error = scenarioId === "offline-ish" ? "connection-failed" : "";
    const version = channel === "dev" && !error ? newDevVersion : "";
    const assetName = version ? `mylamp-${state.update.hardwareType}-${version}.bin` : "";
    const assetUrl = version ? `https://example.invalid/${version}/${assetName}` : "";

    state.update.updateState = error ? "error" : version ? "available" : "up-to-date";
    state.update.availableVersion = version;
    state.update.updateError = error;
    sendJson(res, 200, {
      hasUpdate: Boolean(version),
      channel,
      version,
      assetName,
      downloadUrl: assetUrl,
      checksumUrl: assetUrl && `${assetUrl}.sha256`,
      error,
    });
    return true;
  }

  if (pathname === "/api/update/install" && method === "POST") {
    const version = state.update.availableVersion;
    const error = !version ? "no-available-release" : scenarioId === "ota-error" ? "checksum-mismatch" : "";
    if (error) {
      state.update.updateState = "error";
      state.update.updateError = error;
      sendJson(res, 400, { success: false, error });
      return true;
    }

    // GitHub calls the build "dev-main-…", the lamp calls itself "main-…".
    restartWith(state, version.replace(/^dev-/, ""));
    sendJson(res, 200, { success: true, rebooting: true });
    return true;
  }

  if (pathname === "/api/update/upload" && method === "POST") {
    // Like the lamp, answer only when the whole file has gone through.
    await readBody(req);
    if (!req.headers["x-firmware-size"]) {
      sendJson(res, 403, { success: false, error: "upload-forbidden" });
      return true;
    }
    if (scenarioId === "ota-error") {
      sendJson(res, 400, { success: false, error: "firmware-other-hardware" });
      return true;
    }

    restartWith(state, uploadedVersion);
    sendJson(res, 200, { success: true, rebooting: true });
    return true;
  }

  if ((pathname === "/api/live/validate" || pathname === "/api/live/run") && method === "POST") {
    const response = buildDslResponse(scenarioId);
    if (pathname === "/api/live/run" && response.ok) {
      state.power.on = true;
      state.status.liveErrorSummary = "";
    }
    sendJson(res, 200, response);
    return true;
  }

  if (pathname === "/api/presets" && method === "GET") {
    sendJson(res, 200, { items: state.presets.map(({ id, name, updatedAt }) => ({ id, name, updatedAt })) });
    return true;
  }

  if (pathname === "/api/playlists" && method === "GET") {
    sendJson(res, 200, { items: state.playlists });
    return true;
  }

  if (pathname === "/api/presets" && method === "PUT") {
    const presetId = url.searchParams.get("id") || "";
    if (!presetId) {
      sendJson(res, 400, { error: "preset id is required" });
      return true;
    }

    const payload = parseJson(await readBody(req));
    if (!payload || !payload.name || !payload.source) {
      sendJson(res, 400, { error: "invalid preset payload" });
      return true;
    }
    const brightnessCap =
      payload.options && typeof payload.options.brightnessCap === "number"
        ? payload.options.brightnessCap
        : 0.35;
    const preset = {
      id: presetId,
      name: payload.name,
      source: payload.source,
      createdAt: payload.createdAt || new Date().toISOString(),
      updatedAt: new Date().toISOString(),
      tags: payload.tags || [],
      options: { brightnessCap },
    };
    const existingIndex = state.presets.findIndex((item) => item.id === presetId);
    if (existingIndex >= 0) {
      state.presets[existingIndex] = preset;
    } else {
      state.presets.push(preset);
    }
    sendJson(res, 200, preset);
    return true;
  }

  if (pathname.startsWith("/api/presets/")) {
    const suffix = pathname.slice("/api/presets/".length);
    if (suffix.endsWith("/activate") && method === "POST") {
      const presetId = suffix.slice(0, -"/activate".length);
      const preset = findPreset(state, presetId);
      if (!preset) {
        sendJson(res, 404, { error: "preset not found" });
        return true;
      }
      state.power.on = true;
      state.status.activePresetId = preset.id;
      state.status.activePresetName = preset.name;
      state.status.autoplayEnabled = false;
      state.status.activePlaylistId = "";
      sendJson(res, 200, { ok: true, activePresetId: preset.id, temporary: false, autoplayActive: false });
      return true;
    }

    if (method === "GET") {
      const preset = findPreset(state, suffix);
      sendJson(res, preset ? 200 : 404, preset || { error: "preset not found" });
      return true;
    }

    if (method === "PUT") {
      const payload = parseJson(await readBody(req));
      if (!payload || !payload.name || !payload.source) {
        sendJson(res, 400, { error: "invalid preset payload" });
        return true;
      }
      const brightnessCap =
        payload.options && typeof payload.options.brightnessCap === "number"
          ? payload.options.brightnessCap
          : 0.35;
      const preset = {
        id: suffix,
        name: payload.name,
        source: payload.source,
        createdAt: payload.createdAt || new Date().toISOString(),
        updatedAt: new Date().toISOString(),
        tags: payload.tags || [],
        options: { brightnessCap },
      };
      const existingIndex = state.presets.findIndex((item) => item.id === suffix);
      if (existingIndex >= 0) {
        state.presets[existingIndex] = preset;
      } else {
        state.presets.push(preset);
      }
      sendJson(res, 200, preset);
      return true;
    }

    if (method === "DELETE") {
      state.presets = state.presets.filter((preset) => preset.id !== suffix);
      sendJson(res, 200, { ok: true });
      return true;
    }
  }

  if (pathname.startsWith("/api/playlists/")) {
    if (pathname === "/api/playlists/stop" && method === "POST") {
      state.status.autoplayEnabled = false;
      state.status.activePlaylistId = "";
      sendJson(res, 200, { ok: true });
      return true;
    }

    const suffix = pathname.slice("/api/playlists/".length);
    if (suffix.endsWith("/start") && method === "POST") {
      const playlistId = suffix.slice(0, -"/start".length);
      const playlist = findPlaylist(state, playlistId);
      if (!playlist) {
        sendJson(res, 404, { error: "playlist not found" });
        return true;
      }
      state.status.activePlaylistId = playlist.id;
      state.status.autoplayEnabled = true;
      const firstEntry = playlist.entries.find((entry) => entry.enabled);
      const preset = firstEntry ? findPreset(state, firstEntry.presetId) : undefined;
      if (preset) {
        state.power.on = true;
        state.status.activePresetId = preset.id;
        state.status.activePresetName = preset.name;
      }
      sendJson(res, 200, {
        ok: true,
        activePlaylistId: playlist.id,
        active: true,
        autoplayActive: true,
        activeEntryIndex: 0,
      });
      return true;
    }

    if (method === "PUT") {
      const payload = parseJson(await readBody(req));
      if (!payload || !payload.name || !Array.isArray(payload.entries)) {
        sendJson(res, 400, { error: "invalid playlist payload" });
        return true;
      }
      const repeat = typeof payload.repeat === "boolean" ? payload.repeat : false;
      const playlist = {
        id: suffix,
        name: payload.name,
        repeat,
        entries: payload.entries.map((entry) => ({
          presetId: entry.presetId || "",
          durationSec: entry.durationSec || 60,
          enabled: typeof entry.enabled === "boolean" ? entry.enabled : true,
        })),
      };
      const existingIndex = state.playlists.findIndex((item) => item.id === suffix);
      if (existingIndex >= 0) {
        state.playlists[existingIndex] = playlist;
      } else {
        state.playlists.push(playlist);
      }
      sendJson(res, 200, playlist);
      return true;
    }

    if (method === "DELETE") {
      state.playlists = state.playlists.filter((playlist) => playlist.id !== suffix);
      sendJson(res, 200, { ok: true });
      return true;
    }
  }

  return false;
}

export function mockApiPlugin() {
  return {
    name: "mylamp-mock-api",
    apply: "serve",
    configureServer(server) {
      server.middlewares.use((req, res, next) => {
        void handleApi(req, res).then((handled) => {
          if (!handled) {
            next();
          }
        });
      });
    },
  };
}