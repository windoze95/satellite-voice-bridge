#!/usr/bin/env bash
# Build (and optionally OTA-flash) the custom Satellite1 firmware:
# stock FutureProofHomes Satellite1-ESPHome at $TAG plus the overlay/ files
# (custom wake words and per-wake-word switches).
#
#   firmware/build.sh            # validate + compile only
#   firmware/build.sh --flash    # compile, then OTA to $DEVICE
#
# The stock tag pins ESPHome via its requirements.txt.
set -euo pipefail

case "${1:-}" in
  "") ;;
  --flash) : "${DEVICE:?Set DEVICE to your Satellite1 hostname or address for OTA upload}" ;;
  *) echo "Usage: firmware/build.sh [--flash]" >&2; exit 2 ;;
esac
DIR="$(cd "$(dirname "$0")" && pwd)"
TAG="$(awk '$1 == "esp32_fw_version:" {print $2}' "$DIR/overlay/config/satellite1.wakewords.yaml")"
STOCK_REVISION=d762ae9e6e7161379ef8489735710fed43f507b0
[[ "$TAG" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "Invalid stock firmware tag: $TAG" >&2; exit 1; }
BUILD="$DIR/.build/$TAG"
REPO="$BUILD/Satellite1-ESPHome"

mkdir -p "$BUILD"
if [[ ! -d "$REPO" ]]; then
  git clone --depth 1 --branch "$TAG" https://github.com/FutureProofHomes/Satellite1-ESPHome "$REPO"
fi
if [[ "$(git -C "$REPO" rev-parse HEAD)" != "$STOCK_REVISION" ]]; then
  echo "Expected stock Satellite1 revision $STOCK_REVISION for $TAG" >&2
  exit 1
fi

# ESPHome 2026.7.3 publishes packages for Python 3.12 through 3.14.
python_bin="${ESPHOME_PYTHON:-$(command -v python3.13 || command -v python3.12 || command -v python3.14 || command -v python3 || true)}"
if [[ -z "$python_bin" ]] || ! "$python_bin" -c 'import sys; sys.exit(not (3, 12) <= sys.version_info[:2] <= (3, 14))'; then
  echo "Set ESPHOME_PYTHON to a Python 3.12, 3.13 or 3.14 interpreter." >&2
  exit 1
fi
VENV="$BUILD/venv-$("$python_bin" -c 'import sys; print(sys.implementation.cache_tag)')"
if [[ ! -d "$VENV" ]]; then
  "$python_bin" -m venv "$VENV"
fi
# shellcheck disable=SC1091
source "$VENV/bin/activate"
pip install --quiet --upgrade pip
pip install --quiet -r "$REPO/requirements.txt"

# Overlay: adds files only; stock files are never modified, so a git-clean
# checkout plus the overlay is always exactly "stock + this diff".
cp -R "$DIR/overlay/config/." "$REPO/config/"

esphome config "$REPO/config/satellite1.wakewords.yaml" > /dev/null
echo "config valid"
esphome compile "$REPO/config/satellite1.wakewords.yaml"

if [[ "${1:-}" == "--flash" ]]; then
  esphome upload "$REPO/config/satellite1.wakewords.yaml" --device "$DEVICE"
fi
