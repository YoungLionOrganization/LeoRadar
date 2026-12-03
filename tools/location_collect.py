#!/usr/bin/env python3
"""Collect authorized AP station RSSI and atomically publish a LeoRadar ranging feed."""
import argparse
import concurrent.futures
import datetime
import json
import math
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time

TARGET = re.compile(r"[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,31}@[a-zA-Z0-9][a-zA-Z0-9.-]{0,252}")
IFACE = re.compile(r"[a-zA-Z0-9_.-]{1,32}")
MAC = re.compile(r"[0-9a-f]{2}(?::[0-9a-f]{2}){5}")
STATION = re.compile(r"^Station\s+([0-9a-fA-F:]{17})(?:\s|$)")
SIGNAL = re.compile(r"^\s*signal:\s*(-?\d+)(?:\s|$)")


def parse_stations(output):
    readings = {}
    current = None
    for line in output.splitlines():
        if line.startswith("Station"):
            match = STATION.match(line)
            current = match.group(1).lower() if match else None
            continue
        match = SIGNAL.match(line)
        if current and MAC.fullmatch(current) and match:
            dbm = int(match.group(1))
            if -127 <= dbm < 0:
                readings[current] = max(dbm, readings.get(current, -127))
    return readings


def finite(value, low, high):
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value) and low <= value <= high


def validate(config):
    if not isinstance(config.get("floor"), str) or not config["floor"]:
        raise ValueError("Set floor to an existing floor UUID from layout.json")
    for key in ("widthMeters", "heightMeters"):
        if not finite(config.get(key), 1, 500):
            raise ValueError("Invalid floor dimensions")
    anchors = config.get("anchors")
    if not isinstance(anchors, list) or not 1 <= len(anchors) <= 16:
        raise ValueError("Configure 1 to 16 authorized anchors")
    ids, endpoints = set(), set()
    for anchor in anchors:
        aid = anchor.get("id")
        if not isinstance(aid, str) or not aid or len(aid) > 100 or aid in ids:
            raise ValueError("Anchor IDs must be unique")
        ids.add(aid)
        target, interface = anchor.get("ssh", ""), anchor.get("interface", "")
        if (target and not TARGET.fullmatch(target)) or not IFACE.fullmatch(interface):
            raise ValueError("Invalid SSH target or interface")
        if (target, interface) in endpoints:
            raise ValueError("Duplicate measurement endpoint")
        endpoints.add((target, interface))
        if not finite(anchor.get("xMeters"), 0, config["widthMeters"]) or not finite(anchor.get("yMeters"), 0, config["heightMeters"]):
            raise ValueError("Anchor outside floor")
        calibration = anchor.get("calibration", {})
        if not isinstance(calibration, dict):
            raise ValueError("Calibration must be a per-MAC object")
        for mac, entry in calibration.items():
            if not MAC.fullmatch(mac) or not finite(entry.get("referenceDbmAt1m"), -100, -1) or not finite(entry.get("pathLossExponent"), 1, 6):
                raise ValueError("Invalid per-MAC calibration")


def collect(anchor):
    command = ["iw", "dev", anchor["interface"], "station", "dump"]
    if anchor.get("ssh"):
        command = ["ssh", "-oBatchMode=yes", "-oStrictHostKeyChecking=yes",
                   "-oConnectTimeout=3", "-oClearAllForwardings=yes", "-T",
                   anchor["ssh"], *command]
    try:
        result = subprocess.run(command, capture_output=True, text=True, timeout=5, check=True)
        if len(result.stdout) > 512 * 1024:
            return []
    except (OSError, subprocess.SubprocessError):
        print(f"Anchor {anchor['id']}: measurement unavailable", flush=True)
        return []
    observations = []
    for mac, dbm in parse_stations(result.stdout).items():
        entry = {"mac": mac, "anchor": anchor["id"], "rssiDbm": dbm}
        calibration = anchor.get("calibration", {}).get(mac)
        if calibration:
            entry.update(referenceDbmAt1m=calibration["referenceDbmAt1m"],
                         pathLossExponent=calibration["pathLossExponent"])
        observations.append(entry)
    return observations


def publish(config, output):
    # Timestamp at batch start; all anchors sampled concurrently.
    timestamp = datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")
    with concurrent.futures.ThreadPoolExecutor(max_workers=len(config["anchors"])) as pool:
        observations = [entry for batch in pool.map(collect, config["anchors"]) for entry in batch]
    feed = {"schema": 1, "floor": config["floor"], "measuredUtc": timestamp,
            "widthMeters": config["widthMeters"], "heightMeters": config["heightMeters"],
            "anchors": [{key: anchor[key] for key in ("id", "xMeters", "yMeters")}
                        | {"name": anchor.get("name", anchor["id"])} for anchor in config["anchors"]],
            "observations": observations[:16384]}
    output.parent.mkdir(parents=True, exist_ok=True)
    tmp = None
    try:
        with tempfile.NamedTemporaryFile("w", dir=output.parent, delete=False, encoding="utf-8") as file:
            tmp = Path(file.name)
            json.dump(feed, file, separators=(",", ":"), allow_nan=False)
        os.replace(tmp, output)
    finally:
        if tmp is not None and tmp.exists():
            tmp.unlink()
    print(f"Published {len(observations)} readings to {output}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path, help="LeoRadar physical-map/ranging.json")
    parser.add_argument("--once", action="store_true")
    args = parser.parse_args()
    config = json.loads(args.config.read_text(encoding="utf-8"))
    validate(config)
    try:
        while True:
            start = time.monotonic()
            publish(config, args.output)
            if args.once:
                break
            time.sleep(max(0.2, 5 - (time.monotonic() - start)))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
