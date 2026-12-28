#!/usr/bin/env bash
set -Eeuo pipefail

# Cloudflare Pages build command: bash scripts/build_site.sh
# Cloudflare Pages output directory: web
cd "$(dirname "$0")/.."
trap 'echo "Build failed at line ${LINENO}." >&2' ERR

for required in VERSION platformio.ini web/index.html tools/requirements-build.txt; do
  if [[ ! -f "$required" ]]; then
    echo "Missing required repository file: $required" >&2
    exit 1
  fi
done

python3 --version
rm -rf .build-venv .pio web/firmware
python3 -m venv .build-venv
. .build-venv/bin/activate
python -m pip install --disable-pip-version-check --no-input \
  -r tools/requirements-build.txt
python -m pip check
python -m platformio --version

python scripts/generate_version.py
python -m platformio run -e elecrow_ai_camera
python tools/export_web.py

for published in \
  web/firmware/manifest.json \
  web/firmware/manifest-update.json \
  web/firmware/build-info.json \
  web/firmware/SHA256SUMS.txt; do
  if [[ ! -s "$published" ]]; then
    echo "Missing generated release file: $published" >&2
    exit 1
  fi
done

echo "Firmware and the static update site are ready in web/."
