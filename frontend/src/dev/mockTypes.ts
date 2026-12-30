export type ScenarioId =
  | "happy-path"
  | "autoplay"
  | "dsl-error"
  | "offline-ish"
  | "ota-error"
  | "sensor-missing";

export type PowerPayload = {
  on: boolean;
  offInSeconds: number;
};

export type StatusPayload = {
  power: PowerPayload;
  version: string;
  channel: string;
  board: string;
  networkMode: string;
  networkStatus: string;
  networkLink: string;
  networkAddress: string;
  networkProblem: string;
  homeNetwork: string;
  ownNetwork: string;
  syncStatus: string;
  currentTime: string;
  sensorStatus: string;
  temperatureC: number | null;
  humidityPercent: number | null;
  activeEffect: string;
  activePresetId: string;
  activePresetName: string;
  autoplayEnabled: boolean;
  streaming?: boolean;
  activePlaylistId: string;
  liveErrorSummary: string;
  uptimeSeconds: number;
  resetReason: string;
  freeHeapBytes: number;
  minFreeHeapBytes: number;
  largestFreeBlockBytes: number;
  wifiRssiDbm: number | null;
  fps?: number;
  loopUs?: number;
  avgFrameTimeUs?: number;
  minFrameTimeUs?: number;
  maxFrameTimeUs?: number;
};

export type DisplaySettingsPayload = {
  brightness: number;
  maxBrightness: number;
};

export type LiveDiagnostic = {
  line: number;
  column: number;
  message: string;
};

export type LiveDiagnosticResponse = {
  ok: boolean;
  errors: LiveDiagnostic[];
};

export type UpdateState = "idle" | "checking" | "up-to-date" | "available" | "installing" | "completed" | "error";

export type UpdateCurrentPayload = {
  version: string;
  channel: string;
  board: string;
  hardwareType: string;
  updateChannel: string;
  updateState: UpdateState;
  availableVersion: string;
  updateError: string;
};

export type NetworkSettingsPayload = {
  mode: "ap" | "client";
  accessPointName: string;
  clientSsid: string;
  clientPasswordSaved: boolean;
};

export type TimeSettingsPayload = {
  timezone: string;
};

export type ThermometerPayload = {
  temperatureC: number | null;
  humidityPercent: number | null;
  rawC: number | null;
  rawHumidityPercent: number | null;
  offsetC: number | null;
};

export type ClockPayload = {
  currentTime: string;
  timezone: string;
  epoch: number;
  syncStatus: string;
  syncedAt: number;
};

export type PresetPayload = {
  id: string;
  name: string;
  source: string;
  createdAt: string;
  updatedAt: string;
  tags: string[];
  options: {
    brightnessCap: number;
  };
};

export type PresetListItem = Pick<PresetPayload, "id" | "name" | "updatedAt">;

export type PlaylistEntryPayload = {
  presetId: string;
  durationSec: number;
  enabled: boolean;
};

export type PlaylistPayload = {
  id: string;
  name: string;
  repeat: boolean;
  entries: PlaylistEntryPayload[];
};

export type ScenarioDefinition = {
  id: ScenarioId;
  label: string;
  description: string;
};
