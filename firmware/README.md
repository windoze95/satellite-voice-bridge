# Satellite1 custom wake words

The overlay extends the stock Satellite1 firmware at tag `v0.2.1`, commit `d762ae9e6e7161379ef8489735710fed43f507b0`. The build script fetches and checks that revision. The overlay contains the custom wake-word manifests, models, Home Assistant switches and reconnect behavior. **Hey Robot** is the default. [Stock Satellite1 source](https://github.com/FutureProofHomes/Satellite1-ESPHome/tree/d762ae9e6e7161379ef8489735710fed43f507b0)

## What the overlay adds

- `micro_wake_word` model **computer** — Tater Totterson's
  [microWakeWords V5](https://github.com/TaterTotterson/Tater-Wake-Words)
  model, vendored under `overlay/config/common/wake_words/` (json + tflite).
  Its shipped calibration: probability cutoff 0.95, recall 0.992,
  0.0 false accepts/hour over 9.67 h of validation ambient audio.
  The vendored manifest is stripped to ESPHome's strict manifest schema (the
  repo's `.esphome.json` shape) — the raw Tater json carries extra keys
  (`label`, `tater_native`, `calibration`, …) that fail ESPHome validation
  with a misleading `[micro_wake_word] is an invalid option for [<root>]`.
- The device's configuration switches select which wake words are active.
  Only `Wake word: Hey Robot` defaults on. Saved settings take precedence on
  existing devices. The firmware applies the switches immediately and again
  whenever the bridge subscribes.
- The stock "Wake word sensitivity" select now also tunes the computer model
  (0.95 / 0.90 / 0.82 for slightly / moderately / very sensitive).
- The repository also includes the Hey Computer, Hey Robot and Computuh model files. Each manifest records its trainer or upstream source. Computuh is the locally trained model used in this overlay. [Model manifests and weights](overlay/config/common/wake_words/) · [Upstream Computer model license](WAKE-WORDS-LICENSE.txt)

## Build and flash

```sh
firmware/build.sh            # clone stock tag, overlay, validate, compile
DEVICE=satellite1-aabbcc.local firmware/build.sh --flash
```

Use Git, Bash, and Python 3.12–3.14 with venv support. Set `ESPHOME_PYTHON` to select an interpreter. The first build downloads the stock source, ESPHome 2026.7.3, external components and the ESP-IDF toolchain. Build products stay under `firmware/.build/v0.2.1/`. For an OTA update, substitute the hostname of your provisioned Satellite in `DEVICE`.

After flashing, the device reboots (~30–60 s). The bridge's esphome-client
reconnects and re-arms its voice-assistant subscription on its own — no
service restart needed. The API encryption key, WiFi credentials, and switch
states live in NVS and survive OTA.

## Caveats

- The HA **update entity still tracks stock releases**. Installing a stock
  update from HA replaces this build — wake word reverts to jarvis/nabu —
  until the overlay is rebuilt on the new tag. When upgrading the stock base, update `esp32_fw_version` in
  `overlay/config/satellite1.wakewords.yaml` and the matching stock revision in `build.sh`. The overlay pins the reported project version to the stock
  release version so the update entity stays quiet until a genuinely newer
  stock release exists.
- The XMOS DSP firmware is untouched: the overlay inherits the stock
  `xmos_fw_version: v1.0.3` embed, which matches what the device already runs,
  so the boot-time flasher sees a version match and does nothing.
- Recovery: `esphome upload` a stock build of `config/satellite1.yaml` from
  the same clone, or use FutureProofHomes' web installer over USB-C.
