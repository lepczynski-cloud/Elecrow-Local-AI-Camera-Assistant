#!/usr/bin/env python3
"""Export browser-installable ESP32-S3 firmware and release metadata."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENVIRONMENT = "elecrow_ai_camera"
PRODUCT_NAME = "Elecrow Local AI Camera Assistant"
FACTORY_NAME = "local-vision.factory.bin"
UPDATE_NAME = "local-vision.update.bin"
BOOTLOADER_NAME = "local-vision.bootloader.bin"
PARTITIONS_NAME = "local-vision.partitions.bin"
BOOT_APP0_NAME = "local-vision.boot_app0.bin"
APP_OFFSET = 0x10000
FLASH_SIZE = 16 * 1024 * 1024
MAX_APP_SIZE = 0x7F0000
MANIFEST_SCHEMA = "https://esphome.github.io/esp-web-tools/manifest.schema.json"
BROWSER_FLASH_MODE = "dio"
RELEASE_URL = "https://local-vision.lepczynski.it/"


def release_version(root: Path = ROOT) -> str:
    value = (root / "VERSION").read_text(encoding="utf-8").strip()
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+(?:[-+][0-9A-Za-z.-]+)?", value):
        raise ValueError(f"Invalid VERSION value: {value!r}")
    return value


def source_revision(root: Path = ROOT) -> str:
    supplied = (
        os.environ.get("SOURCE_REVISION")
        or os.environ.get("CF_PAGES_COMMIT_SHA")
    )
    if supplied and re.fullmatch(r"[0-9a-fA-F]{7,40}", supplied):
        return supplied[:12].lower()
    try:
        result = subprocess.run(
            ["git", "rev-parse", "--short=12", "HEAD"],
            cwd=root,
            capture_output=True,
            text=True,
            check=False,
        )
        if result.returncode == 0 and re.fullmatch(r"[0-9a-fA-F]{7,12}", result.stdout.strip()):
            return result.stdout.strip().lower()
    except OSError:
        pass
    return "source-package"


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def validate_esp_image(path: Path, minimum_size: int) -> None:
    if not path.is_file() or path.stat().st_size < minimum_size:
        raise ValueError(f"Missing or unexpectedly small firmware component: {path}")
    with path.open("rb") as stream:
        if stream.read(1) != b"\xe9":
            raise ValueError(f"Not an ESP image: {path}")


def find_framework(root: Path = ROOT) -> Path:
    candidates = (
        Path.home() / ".platformio" / "packages" / "framework-arduinoespressif32",
        root / ".platformio" / "packages" / "framework-arduinoespressif32",
    )
    for candidate in candidates:
        if candidate.is_dir():
            return candidate
    raise FileNotFoundError("PlatformIO Arduino framework package is missing. Build the firmware first.")


def find_boot_app0(framework: Path) -> Path:
    candidates = (
        framework / "tools" / "partitions" / "boot_app0.bin",
        framework / "tools" / "sdk" / "esp32s3" / "bin" / "boot_app0.bin",
    )
    for candidate in candidates:
        if candidate.is_file() and candidate.stat().st_size >= 128:
            return candidate
    raise FileNotFoundError("boot_app0.bin was not found in the installed framework")


def base_manifest(version: str, summary: str) -> dict:
    return {
        "$schema": MANIFEST_SCHEMA,
        "name": PRODUCT_NAME,
        "version": version,
        "summary": summary,
        "release_url": RELEASE_URL,
        "new_install_improv_wait_time": 0,
    }


def factory_manifest(version: str) -> dict:
    manifest = base_manifest(
        version,
        "Clean installation for the Elecrow Local AI Camera Assistant. Device settings are reset.",
    )
    # ESP Web Tools erases data automatically for a new installation when
    # this flag is false. This clean-install manifest is intentionally the
    # explicit reset path offered by the website.
    manifest["new_install_prompt_erase"] = False
    manifest["builds"] = [
        {
            "chipFamily": "ESP32-S3",
            "parts": [{"path": FACTORY_NAME, "offset": 0}],
        }
    ]
    return manifest


def update_manifest(version: str) -> dict:
    manifest = base_manifest(
        version,
        "Firmware update. Leave erase disabled to keep Wi-Fi, LocalAI and device settings.",
    )
    # ESP Web Tools cannot identify this firmware through Improv Serial, so it
    # presents it as a new installation. Let the user leave erase disabled to
    # preserve NVS. If erase is explicitly selected, all boot components are
    # restored and the device remains bootable.
    manifest["new_install_prompt_erase"] = True
    manifest["builds"] = [
        {
            "chipFamily": "ESP32-S3",
            "parts": [
                {"path": BOOTLOADER_NAME, "offset": 0x0000},
                {"path": PARTITIONS_NAME, "offset": 0x8000},
                {"path": BOOT_APP0_NAME, "offset": 0xE000},
                {"path": UPDATE_NAME, "offset": APP_OFFSET},
            ],
        }
    ]
    return manifest


def merge_command(
    python_executable: str,
    factory: Path,
    bootloader: Path,
    partitions: Path,
    boot_app0: Path,
    firmware: Path,
) -> list[str]:
    return [
        python_executable,
        "-m",
        "esptool",
        "--chip",
        "esp32s3",
        "merge-bin",
        "--flash-mode",
        BROWSER_FLASH_MODE,
        "--flash-freq",
        "80m",
        "--flash-size",
        "16MB",
        "-o",
        str(factory),
        "0x0",
        str(bootloader),
        "0x8000",
        str(partitions),
        "0xe000",
        str(boot_app0),
        "0x10000",
        str(firmware),
    ]


def browser_bootloader_command(
    python_executable: str, output: Path, bootloader: Path
) -> list[str]:
    # Browser installers do not patch image headers the way write-flash does.
    # Publish a DIO-header copy for reliable ROM boot, while the firmware can
    # still switch the supported board to its configured QIO mode afterwards.
    return [
        python_executable,
        "-m",
        "esptool",
        "--chip",
        "esp32s3",
        "merge-bin",
        "--flash-mode",
        BROWSER_FLASH_MODE,
        "--flash-freq",
        "80m",
        "--flash-size",
        "16MB",
        "-o",
        str(output),
        "0x0",
        str(bootloader),
    ]


def export(root: Path = ROOT, python_executable: str = sys.executable, dry_run: bool = False) -> dict:
    build = root / ".pio" / "build" / ENVIRONMENT
    firmware = build / "firmware.bin"
    bootloader = build / "bootloader.bin"
    partitions = build / "partitions.bin"
    output = root / "web" / "firmware"
    factory = output / FACTORY_NAME
    update = output / UPDATE_NAME

    browser_bootloader = output / BOOTLOADER_NAME

    if dry_run:
        placeholder = Path("<framework>") / "boot_app0.bin"
        return {
            "factory_command": merge_command(
                python_executable, factory, bootloader, partitions, placeholder, firmware
            ),
            "bootloader_command": browser_bootloader_command(
                python_executable, browser_bootloader, bootloader
            ),
            "version": release_version(root),
            "update_parts": [
                BOOTLOADER_NAME,
                PARTITIONS_NAME,
                BOOT_APP0_NAME,
                UPDATE_NAME,
            ],
        }

    validate_esp_image(firmware, 65536)
    validate_esp_image(bootloader, 2048)
    if firmware.stat().st_size > MAX_APP_SIZE:
        raise ValueError("Application image exceeds the factory partition")
    if not partitions.is_file() or not 512 <= partitions.stat().st_size <= 4096:
        raise ValueError(f"Invalid partition table: {partitions}")

    framework = find_framework(root)
    boot_app0 = find_boot_app0(framework)
    command = merge_command(
        python_executable, factory, bootloader, partitions, boot_app0, firmware
    )

    if output.exists():
        shutil.rmtree(output)
    output.mkdir(parents=True)
    subprocess.run(command, cwd=root, check=True)
    subprocess.run(
        browser_bootloader_command(
            python_executable, browser_bootloader, bootloader
        ),
        cwd=root,
        check=True,
    )

    component_sources = {
        UPDATE_NAME: firmware,
        PARTITIONS_NAME: partitions,
        BOOT_APP0_NAME: boot_app0,
    }
    for name, source in component_sources.items():
        shutil.copy2(source, output / name)

    validate_esp_image(factory, 65536)
    validate_esp_image(update, 65536)
    validate_esp_image(browser_bootloader, 2048)
    if factory.stat().st_size >= FLASH_SIZE:
        raise ValueError("Merged factory image exceeds configured flash size")

    version = release_version(root)
    factory_data = factory_manifest(version)
    update_data = update_manifest(version)
    (output / "manifest.json").write_text(
        json.dumps(factory_data, indent=2) + "\n", encoding="utf-8"
    )
    (output / "manifest-update.json").write_text(
        json.dumps(update_data, indent=2) + "\n", encoding="utf-8"
    )

    published = [factory.name, BOOTLOADER_NAME, *component_sources.keys()]
    checksums = {name: sha256_file(output / name) for name in published}
    (output / "SHA256SUMS.txt").write_text(
        "".join(f"{checksums[name]}  {name}\n" for name in published),
        encoding="ascii",
    )
    build_info = {
        "name": PRODUCT_NAME,
        "version": version,
        "revision": source_revision(root),
        "chip": "ESP32-S3",
        "hardware_product": "Elecrow AI Camera Development Board",
        "hardware_model": "SAD00006D",
        "hardware_revision": "V1.1",
        "product_url": "https://www.elecrow.com/ai-camera-development-board-vision-sensor-board-powered-by-esp32.html",
        "flash_size": "16MB",
        "browser_flash_mode": BROWSER_FLASH_MODE,
        "factory_sha256": checksums[FACTORY_NAME],
        "update_sha256": checksums[UPDATE_NAME],
        "settings_partition": "nvs@0x9000",
        "normal_update_preserves_settings": True,
    }
    (output / "build-info.json").write_text(
        json.dumps(build_info, indent=2) + "\n", encoding="utf-8"
    )
    print(f"Published firmware v{version} to {output}")
    for name in published:
        print(f"  {checksums[name]}  {name}")
    return {"factory": factory_data, "update": update_data, "info": build_info}


def main() -> int:
    parser = argparse.ArgumentParser(description="Export browser-installable ESP32-S3 firmware")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    try:
        result = export(dry_run=args.dry_run)
        if args.dry_run:
            print(json.dumps(result, indent=2))
    except (OSError, ValueError, FileNotFoundError, subprocess.CalledProcessError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
