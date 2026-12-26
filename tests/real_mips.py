"""Assembles and links the random programs with GCC, runs them in QEMU, and compares what they print."""
import concurrent.futures
import json
import os
import pathlib
import subprocess
import sys

OUT = pathlib.Path("build/random")


def run(job):
    case, level = job
    base = OUT / f"{case['name']}.{level}"
    assembly, exe = base.parent / f"{base.name}.s", base.parent / f"{base.name}.mips"
    built = subprocess.run(["mips-linux-gnu-gcc", "-static", "-no-pie", assembly, "-o", exe], capture_output=True, text=True)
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
jobs = [(c, level) for c in cases for level in ("O0", "O1")]
with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    wrong = [(c["name"], level, why) for (c, level), why in zip(jobs, pool.map(run, jobs)) if why]
print(f"{len(jobs) - len(wrong)} of {len(jobs)} builds, plain and optimised, behave correctly on MIPS")
for w in wrong[:10]:
    print(*w)
sys.exit(bool(wrong))
