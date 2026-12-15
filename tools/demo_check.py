#!/usr/bin/env python3
"""Waits for both local instances, then runs the device simulator on each. Used by run_all.bat."""
import subprocess, sys, time, urllib.request
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
RUNS = [("ARIES", 8000, "aries_v3", "ARIES01", "seed_tokens_aries_v3.txt"), ("RA6E2", 8001, "ra6e2", "RA6E201", "seed_tokens_ra6e2.txt")]
def wait(port):
    for _ in range(40):
        try:
            urllib.request.urlopen(f"http://127.0.0.1:{port}/health", timeout=2); return True
        except Exception:
            time.sleep(1)
    return False
bad = 0
for name, port, prof, dev, tokf in RUNS:
    print(f"\n######## {name} instance (port {port})")
    if not wait(port):
        print("  server did not start: look at its window for the error"); bad += 1; continue
    tf = ROOT / "backend" / tokf
    if not tf.exists():
        print("  token file missing: run setup_all.bat"); bad += 1; continue
    tok = next(l.split("token=")[1].strip() for l in tf.read_text().splitlines() if l.startswith(dev))
    r = subprocess.run([sys.executable, str(ROOT / "tools" / "device_simulator.py"), "all", "--profile", prof, "--dev", dev, "--token", tok, "--url", f"http://127.0.0.1:{port}"], cwd=ROOT / "tools")
    bad += r.returncode != 0
print("\nALL GOOD" if not bad else f"\n{bad} instance(s) had problems")
sys.exit(1 if bad else 0)
