#!/usr/bin/env python3
"""Report the last ownership evidence from the running systemd user service."""

import json
import subprocess
import sys
from datetime import datetime


UNIT = "voicebridge.service"


def output(*args):
    return subprocess.check_output(args, text=True)


def main():
    properties = output(
        "systemctl", "--user", "show", UNIT,
        "--property=ActiveState,SubState,MainPID,InvocationID,WorkingDirectory",
    )
    service = dict(line.split("=", 1) for line in properties.splitlines())
    print(f"{UNIT}  {service['ActiveState']}/{service['SubState']}  PID {service['MainPID']}")
    print(f"Deployment  {service['WorkingDirectory']}")
    if service["ActiveState"] != "active" or not service["InvocationID"]:
        return 1

    relevant = (
        "voicebridge service started|ha: (connected and synced|connection down)|"
        "satellite (connected|microphone claim pending|stream closed|reconnecting|"
        "connection failed|wake words|light tap)"
    )
    journal = output(
        "journalctl", "--user", "-u", UNIT, "_SYSTEMD_INVOCATION_ID=" + service["InvocationID"],
        "--grep", relevant, "-o", "json", "--output-fields=MESSAGE", "--no-pager",
    )
    expected = None
    ha = "unconfirmed"
    status = {}
    verified = set()
    words = {}
    taps = {}
    for line in journal.splitlines():
        entry = json.loads(line)
        parts = entry["MESSAGE"].split(maxsplit=2)
        if len(parts) != 3:
            continue
        event, separator, payload = parts[2].partition(" {")
        if not separator:
            continue
        fields = json.loads("{" + payload)
        timestamp = datetime.fromtimestamp(int(entry["__REALTIME_TIMESTAMP"]) / 1e6).astimezone()
        when = timestamp.isoformat(timespec="seconds")
        if event == "voicebridge service started":
            expected = fields.get("satellites")
        elif event == "ha: connected and synced":
            ha = "connected"
        elif event == "ha: connection down":
            ha = "disconnected"

        device = fields.get("satellite")
        if not device:
            continue
        if event == "satellite wake words":
            words[device] = ", ".join(fields.get("active", [])) or "none enabled"
        elif event in ("satellite light tap", "satellite light tap failed"):
            taps[device] = f"{event} at {when}"
        else:
            verified.discard(device)
            words.pop(device, None)
            if event == "satellite connected" and fields.get("microphone") == "verified":
                verified.add(device)
                detail = "microphone verified by " + fields["evidence"]
            elif event == "satellite connected":
                detail = "transport connected, microphone ownership unconfirmed"
            elif event == "satellite microphone claim pending":
                detail = f"microphone pending, {fields['error']}, retry in {fields['retry_in_ms']} ms"
            else:
                detail = event + " " + str(fields.get("error", ""))
            status[device] = f"{detail.strip()} at {when}"

    print(f"Home Assistant  {ha}")
    configured = expected if expected is not None else "unknown"
    print(f"Microphones  {len(verified)} verified, {configured} configured")
    for device, state in sorted(status.items()):
        print(f"  {device}  {state}")
        if device in words:
            print(f"    Active wake words  {words[device]}")
        if device in taps:
            print(f"    {taps[device]}")
    return 0 if ha == "connected" and len(verified) == expected else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, subprocess.CalledProcessError, ValueError, KeyError) as exc:
        sys.exit(f"Bridge status unavailable: {exc}")
