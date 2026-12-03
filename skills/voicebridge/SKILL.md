---
name: voicebridge
description: Operate the Linux Home Assistant voice bridge. Use for bridge status, repairs, Satellite1 “Hey Robot” wake failures, M5 StickS3 push-to-talk or light taps, and questions about how these devices connect on Starforge or another bridge host.
---

# Voice bridge operations

Run checks on the host that owns the microphones. On Starforge the user service is `voicebridge.service` and its working directory is `~/voicebridge`. The service log and installed source describe the running release. The [public repository](https://github.com/windoze95/satellite-voice-bridge) contains deployment instructions, both firmware projects, regression tests, and this skill.

## Check the running bridge

Run the bundled helper from the skill directory returned by `skill_view`. A standard profile installation uses this path.

```sh
python3 "${HERMES_HOME:-$HOME/.hermes}/skills/devops/voicebridge/scripts/status.py"
```

The helper reads the current systemd invocation. It reports Home Assistant connectivity, each microphone's last ownership result, active Satellite wake words, and any M5 tap in that invocation. A nonzero exit means one of those readiness checks is unresolved. For timing across reconnects and host reboots, narrow the journal to the incident window.

```sh
journalctl --user -u voicebridge.service --since '2 hours ago' -o short-iso --no-pager \
  --grep 'microphone claim pending|satellite (stream closed|reconnecting|connected|wake words|light tap)|command finished|ha: connection down|ha: connected'
```

- **Microphone pending.** The network link can already be usable. The bridge retries the claim on that connection with increasing delays up to 30 seconds. Compare the same `client_id` on the pending and verified events. Repeated denials beyond the stale firmware session's roughly 150-second window warrant checking the named owner and duplicate bridge services. Check the Satellite's Assist entity in Home Assistant if HA is claiming it. The normal ESPHome integration supplies encryption and sensors.
- **Satellite1.** Ownership is verified from the device's wake-word configuration. Installed models remain visible when the operator disables every wake word. If ownership is verified and a wake gets no response, check the selected wake-word switch and both hardware and software mute states. A spoken “Hey Robot, never mind” exercises the microphone without requesting a household action.
- **M5 StickS3.** The stick uses its front button. Hold it until “Speak now”, speak, then release. A short tap uses a separate Home Assistant action. The bridge verifies an idle stick by matching the firmware's current microphone client to this connection's unique name. A duplicate-client diagnostic with that same name in both positions is the expected ownership check. A tap proves the tap path. A recorded voice command tests the audio path.
- **Home Assistant or model failures.** Start from the unit's working directory. Use its Node runtime (`.runtime/node/bin/node` on Starforge). `node dist/index.js text 'turn on the living room lights' --dry-run` checks a configured room through the model and policy engine. Substitute a real room from the deployment. The dry run uses the configured model account. A backend test bypasses both physical microphones.

## Restore and verify

Record the time, failing device, last ownership result, and any error before a repair. If the operator requested recovery and the bridge is stopped or wedged, use `systemctl --user restart voicebridge.service` and rerun the helper. Track automatic recovery through the next reported retry if another client is holding the microphone. A persistent competing owner needs identification before changing its configuration.

For a software repair, pass the failure window, device, and ownership evidence through the deployment's normal engineering workflow. Work from the public source and compare it with the installed version. The claim logic lives in `src/audio/satellite-manager.ts`. The busy-microphone, push-to-talk, and reconnect tests live in `test/unit/satellite-manager.test.ts`. Run `npm run typecheck`, `npm test`, and `npm run build` before deploying. On Starforge the bundled Node can also invoke `node_modules/typescript/bin/tsc --noEmit`, `node_modules/vitest/vitest.mjs run`, and `node_modules/typescript/bin/tsc -p tsconfig.build.json`. Use the helper on the live unit afterward. For firmware or a new installation, follow the repository's `firmware/README.md` and `firmware/sticks3/README.md`.

Keep deployment credentials, the house configuration, and command transcripts on the host. Report which checks passed, how recovery happened, and whether a physical voice command was observed.

For updates to this skill, run `hermes -p default skills check voicebridge` on Starforge. Use `hermes -p default skills update voicebridge` to install a published update. On another host, select the profile that operates the bridge.
