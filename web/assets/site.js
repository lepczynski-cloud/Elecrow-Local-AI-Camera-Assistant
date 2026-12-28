'use strict';

const byId = id => document.getElementById(id);
const expected = [
  {id: 'factory', file: 'local-desk-ai.factory.bin', manifest: 'manifest.json', offset: 0},
  {id: 'update', file: 'local-desk-ai.update.bin', manifest: 'manifest-update.json', offset: 0x10000}
];

function state(id, ready, text) {
  const status = byId(id + 'Status');
  const actions = byId(id + 'Actions');
  if (!status || !actions) return;
  status.textContent = text;
  status.classList.toggle('ready', ready);
  status.classList.toggle('missing', !ready);
  actions.hidden = !ready;
}

function validDigest(value) {
  return typeof value === 'string' && /^[0-9a-f]{64}$/.test(value);
}

function validFile(info, name) {
  const file = info.files && info.files[name];
  return file && Number.isInteger(file.bytes) && file.bytes > 0 && validDigest(file.sha256);
}

async function getJson(path) {
  const response = await fetch(path, {cache: 'no-store'});
  if (!response.ok) throw new Error('HTTP ' + response.status);
  return response.json();
}

async function checkRelease() {
  try {
    const info = await getJson('./firmware/build-info.json');
    if (info.name !== 'Local Desk AI Assistant' || info.chip !== 'ESP32-S3' ||
        info.environment !== 'crowpanel_v12_local_ai' ||
        !/^0\.6\.\d+(?:\+g[0-9a-f]{7})?$/.test(info.version || '')) {
      throw new Error('Unexpected release metadata');
    }

    for (const option of expected) {
      const manifest = await getJson('./firmware/' + option.manifest);
      const build = manifest.builds && manifest.builds[0];
      const part = build && build.parts && build.parts[0];
      if (manifest.version !== info.version || build.chipFamily !== 'ESP32-S3' ||
          !part || part.path !== option.file || part.offset !== option.offset ||
          !validFile(info, option.file)) {
        throw new Error('Invalid or mismatched installer manifest');
      }
    }

    byId('releaseVersion').textContent = 'Firmware v' + info.version;
    byId('releaseVersion').classList.add('ready');
    for (const option of expected) {
      const sizeMiB = (info.files[option.file].bytes / 1048576).toFixed(2);
      state(option.id, true, 'Firmware ready · ' + sizeMiB + ' MiB');
    }
    byId('releaseLinks').hidden = false;

    if (!window.isSecureContext || !('serial' in navigator)) {
      document.querySelectorAll('[data-enable]').forEach(button => { button.hidden = true; });
      byId('browserStatus').textContent = 'Browser flashing requires HTTPS and desktop Chrome or Edge with Web Serial. The binaries remain available for download.';
    }
  } catch (error) {
    byId('releaseVersion').textContent = 'Firmware not available yet';
    byId('releaseVersion').classList.remove('ready');
    for (const option of expected) {
      state(option.id, false, 'No verified firmware in this deployment.');
    }
    byId('releaseLinks').hidden = true;
  }
}

let loading = false;
async function enableInstaller() {
  if (loading) return;
  loading = true;
  const buttons = [...document.querySelectorAll('[data-enable]')];
  buttons.forEach(button => {
    button.disabled = true;
    button.textContent = 'Loading installer…';
  });

  try {
    await import('https://unpkg.com/esp-web-tools@10.4.0/dist/web/install-button.js?module');
    if (!customElements.get('esp-web-install-button')) {
      throw new Error('Installer did not initialize');
    }
    document.querySelectorAll('esp-web-install-button').forEach(element => { element.hidden = false; });
    buttons.forEach(button => { button.hidden = true; });
    byId('browserStatus').textContent = 'Browser installer ready. Choose Factory installation or Update firmware above.';
  } catch (error) {
    buttons.forEach(button => {
      button.disabled = false;
      button.textContent = 'Retry browser installer';
    });
    byId('browserStatus').textContent = 'Browser installer could not load. Download the .bin or try again.';
    loading = false;
  }
}

document.querySelectorAll('[data-enable]').forEach(button => {
  button.addEventListener('click', enableInstaller);
});

checkRelease();
