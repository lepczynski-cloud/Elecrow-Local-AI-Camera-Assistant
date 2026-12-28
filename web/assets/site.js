'use strict';

const options = {
  update: {
    manifest: './firmware/manifest-update.json',
    expectedParts: [
      ['local-vision.bootloader.bin', 0],
      ['local-vision.partitions.bin', 32768],
      ['local-vision.boot_app0.bin', 57344],
      ['local-vision.update.bin', 65536]
    ]
  },
  factory: {
    manifest: './firmware/manifest.json',
    expectedParts: [['local-vision.factory.bin', 0]]
  }
};

async function fetchJson(path) {
  const response = await fetch(new URL(path, window.location.href), { cache: 'no-store' });
  if (!response.ok) throw new Error('HTTP ' + response.status);
  return response.json();
}

function sameParts(actual, expected) {
  if (!Array.isArray(actual) || actual.length !== expected.length) return false;
  return expected.every(([path, offset], index) =>
    actual[index] && actual[index].path === path && actual[index].offset === offset
  );
}

async function validateInstaller(id, option, info) {
  const status = document.getElementById(id + 'Status');
  const button = document.getElementById(id + 'Button');
  const download = document.getElementById(id + 'Download');
  status.classList.remove('ready', 'missing');
  button.hidden = true;
  download.hidden = true;

  try {
    const manifest = await fetchJson(option.manifest);
    const build = Array.isArray(manifest.builds) ? manifest.builds[0] : null;
    if (manifest.name !== 'Elecrow Local AI Camera Assistant' ||
        manifest.version !== info.version ||
        !build || build.chipFamily !== 'ESP32-S3' ||
        !sameParts(build.parts, option.expectedParts)) {
      throw new Error('release metadata mismatch');
    }
    status.textContent = 'Firmware v' + manifest.version + ' is ready.';
    status.classList.add('ready');
    button.hidden = false;
    download.hidden = false;
  } catch (error) {
    status.textContent = 'Installer unavailable: ' +
      (error instanceof Error ? error.message : 'unknown error') + '.';
    status.classList.add('missing');
  }
}

async function initializeInstallers() {
  const meta = document.getElementById('buildMeta');
  const hero = document.getElementById('heroRelease');
  try {
    const info = await fetchJson('./firmware/build-info.json');
    await Promise.all(Object.entries(options).map(([id, option]) =>
      validateInstaller(id, option, info)
    ));
    meta.textContent = 'Published release: v' + info.version +
      ' · SAD00006D / ESP32-S3 · SHA-256 checksums included';
    hero.textContent = 'Latest published firmware: v' + info.version;
  } catch (error) {
    Object.keys(options).forEach((id) => {
      const status = document.getElementById(id + 'Status');
      status.textContent = 'Installer unavailable: release metadata is missing.';
      status.classList.add('missing');
    });
    meta.textContent = 'No firmware build is available in this deployment.';
    hero.textContent = 'Firmware build is not available yet.';
  }
}

initializeInstallers();
