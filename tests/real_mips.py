"""Assembles and links the random programs with GCC, runs them in QEMU, and compares what they print."""
import concurrent.futures
import json
import os
import pathlib
import subprocess
import sys

OUT = pathlib.Path("build/random")
LEGACY = "--legacy" in sys.argv


def run(case):
    base = OUT / case["name"]
    if LEGACY:  # writes its assembly next to a copy of the source
        old = OUT / f"old{case['name']}.sil"
        old.write_text(base.with_suffix(".sil").read_text())
        subprocess.run([os.environ["LEGACY_SIL"], old], capture_output=True)
        base = old
    exe = base.with_suffix(".mips")
    if not base.with_suffix(".s").exists():
        return "did not compile"
    built = subprocess.run(["mips-linux-gnu-gcc", "-static", "-no-pie", base.with_suffix(".s"), "-o", exe], capture_output=True, text=True)
    if built.returncode:
        return "did not assemble: " + built.stderr[:300]
    try:
        done = subprocess.run(["qemu-mips", exe], input=" ".join(map(str, case["input"])), capture_output=True, text=True, timeout=5)
    except subprocess.TimeoutExpired:
        return "did not finish"
    finally:
        exe.unlink()
    if case["stopped"]:
        return None if done.returncode != 0 else "should have stopped"
    return None if done.returncode == 0 and done.stdout.split() == [str(n) for n in case["output"]] else "wrong output"


cases = json.loads((OUT / "cases.json").read_text())
with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    wrong = [(c["name"], why) for c, why in zip(cases, pool.map(run, cases)) if why]
print(f"{len(cases) - len(wrong)} of {len(cases)} programs behave correctly on MIPS")
if not LEGACY:
    for w in wrong[:10]:
        print(*w)
    sys.exit(bool(wrong))
