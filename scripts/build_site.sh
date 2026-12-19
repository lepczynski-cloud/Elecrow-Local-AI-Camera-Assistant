#!/usr/bin/env bash
set -Eeuo pipefail

cd "$(dirname "$0")/.."

python3 --version
rm -rf .build-venv
python3 -m venv .build-venv
. .build-venv/bin/activate
python -m pip install --disable-pip-version-check --no-input \
  -r tools/requirements-build.txt
python -m pip check

rm -rf web/firmware
python scripts/generate_version.py
python -m platformio run -e elecrow_ai_camera
python tools/export_web.py

echo "Firmware and the static update site are ready in web/."
