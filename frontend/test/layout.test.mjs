import assert from "assert";

async function main() {
  const { renderShellMarkup } = await import("../.tmp-tests/shellTemplate.js");

  const html = renderShellMarkup({
    isDevServer: true,
    selectedScenario: "happy-path",
    scenarioOptions: '<option value="happy-path" selected>Happy Path</option>',
    starterSnippetList: '<li class="snippet-item">Snippet</li>',
    helpSections: '<section class="help-card">Help</section>',
    powerControlMarkup: '<button id="power-button"></button>',
    networkModalMarkup: '<div id="network-modal" hidden></div>',
    firmwareModalMarkup: '<div id="firmware-modal" hidden></div>',
    clockModalMarkup: '<div id="clock-modal" hidden></div>',
  });

  assert.match(html, /header-device-actions">\s*<button id="power-button"/, "the switch comes first");
  assert.match(html, /id="network-settings-button"/);
  assert.match(html, /aria-label="Настройка сети"/);
  assert.match(html, /title="Настройка сети"/);
  assert.match(html, /id="firmware-settings-button"/);
  assert.match(html, /aria-label="Прошивка"/);
  assert.match(html, /title="Прошивка"/);
  assert.match(html, /id="clock-settings-button"/);
  assert.match(html, /aria-label="Часы"/);
  assert.match(html, /title="Часы"/);
  assert.match(html, /header-device-actions/);
  assert.match(html, /<svg/);
  assert.match(html, /workspace__editor/);
  assert.match(html, /workspace__sidebar/);
  assert.match(html, /sidebar-tabs/);
  assert.match(html, /tab-presets/);
  assert.match(html, /tab-queue/);
  assert.match(html, /tab-help/);
  assert.match(html, /editor-bar__actions/);
  assert.match(html, /error-console__badge/);
  assert.match(html, /error-console/);
  assert.match(html, /editor-gutter/);
  assert.match(html, /editor-highlight/);
  assert.match(html, /id="statusbar-build"/);
  assert.match(html, /id="statusbar-network"/);
  assert.match(html, /id="statusbar-playlist"/);
  assert.match(html, /id="statusbar-clock-action"/);
  assert.match(html, /id="statusbar-temp"/);
  assert.match(html, /id="firmware-modal"/);
  assert.match(html, /id="clock-modal"/);
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});