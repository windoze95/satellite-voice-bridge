# M5Stack StickS3 voice remote

This firmware targets the **StickS3** with the M5PM1 power controller, ES8311 audio codec, and ST7789 display. A short front-button press toggles a light through the bridge. Holding the button for 400 ms starts push-to-talk. Speak when the screen shows “Speak now” and release to send. The side button wakes the display.

## Build and provision

Use a Python 3.11 environment with ESPHome 2026.4.5, DejaVu Sans regular and bold fonts, and a USB data cable for installation. From this directory, create the environment and a private configuration.

```sh
python3.11 -m venv .venv
. .venv/bin/activate
python -m pip install 'esphome==2026.4.5'
install -m 600 secrets.example.yaml secrets.yaml
```

Fill in the Wi-Fi network and password in `secrets.yaml`. Generate the ESPHome API key with `openssl rand -base64 32` and store it as `api_key`. The same value goes in the bridge's private `.env` as `STICKS3_PTT_ENCRYPTION_KEY`.

```sh
esphome config sticks3-ptt.yaml >/dev/null
esphome compile sticks3-ptt.yaml
```

The default font paths match Debian and Ubuntu with `fonts-dejavu-core` installed. Other hosts can set `font_regular` and `font_bold` in the YAML substitutions or pass absolute paths before the ESPHome command. On a host with Fontconfig, the following command finds both fonts.

```sh
esphome -s font_regular "$(fc-match -f '%{file}' 'DejaVu Sans')" \
  -s font_bold "$(fc-match -f '%{file}' 'DejaVu Sans:style=Bold')" \
  compile sticks3-ptt.yaml
```

To install the compiled firmware, connect the intended StickS3 over USB and run `esphome upload sticks3-ptt.yaml --device /dev/ttyACM0`, substituting its serial port and using the same font substitutions. The build includes the board's light-sleep and battery management code. [Board support](sticks3_idle.h)

## Connect to the bridge

Enable the `sticks3-ptt` example in the bridge's `voicebridge.yaml`. Use a hostname or DHCP reservation reachable from the bridge, set `push_to_talk: true`, and select the Home Assistant area. Set `tap_light_entity` to the entity the front-button tap should toggle. Set `room_label` in the firmware substitutions to change the on-screen room name.

Use the Hermes status helper to check the microphone owner. To test voice input without changing a light, hold the front button, say “never mind” and release. To test the separate tap action, tap once and check the target light. [Bridge configuration](../../voicebridge.example.yaml) · [Operations skill](../../skills/voicebridge/SKILL.md)
