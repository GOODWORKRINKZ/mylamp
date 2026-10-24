export type ScenarioId =
  | "happy-path"
  | "autoplay"
  | "dsl-error"
  | "offline-ish"
  | "ota-error"
  | "sensor-missing";

export type StatusPayload = {
  version: string;
  channel: string;
  board: string;
  networkMode: string;
  networkStatus: string;
  clockStatus: string;
  syncStatus: string;
  currentTime: string;
  sensorStatus: string;
  temperatureC: number | null;
  humidityPercent: number | null;
  activeEffect: string;
  activePresetId: string;
  activePresetName: string;
  autoplayEnabled: boolean;
  activePlaylistId: string;
  liveErrorSummary: string;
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

export type UpdateSettingsPayload = {
  channel: "stable" | "dev";
};

export type UpdateCheckPayload = {
  hasUpdate: boolean;
  channel: string;
  version: string;
  assetName: string;
  downloadUrl: string;
  checksumUrl: string;
  error: string;
};

export type UpdateInstallPayload = {
  success: boolean;
  rebooting?: boolean;
  error?: string;
};

export type NetworkSettingsPayload = {
  mode: "ap" | "client";
  accessPointName: string;
  clientSsid: string;
};

export type TimeSettingsPayload = {
  timezone: string;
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

export type MockState = {
  status: StatusPayload;
  networkSettings: NetworkSettingsPayload;
  timeSettings: TimeSettingsPayload;
  display?: DisplaySettingsPayload;
  presets: PresetPayload[];
  playlists: PlaylistPayload[];
};