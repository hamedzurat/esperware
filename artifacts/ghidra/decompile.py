#!/usr/bin/env python3
"""Write the Ghidra pseudocode of the builds select_builds.py still has to judge.

Runs on the host; only Ghidra itself runs in its container. Results are cached as
build/ghidra-cache/<program>/<profile>.<hash>.c, where the hash is the stripped
binary's, so a rebuild only decompiles what changed. Delete that folder after
updating Ghidra or DumpPseudocode.java.

Usage: decompile.py <dataset-dir> <pseudocode-dir> [--image NAME]
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parent
ART = SCRIPTS.parent
CACHE = ART / "build" / "ghidra-cache"
sys.path.insert(0, str(ART))
import ui  # noqa: E402

CHUNK = 100  # binaries per JVM; its project is deleted when it finishes
HEAP = 600  # MB per JVM; it uses about 800 MB in total
RUNTIME = re.compile(r"^(_([^Z].*)?|deregister_tm_clones|register_tm_clones|frame_dummy|set_fast_math)$")

# in the container: batches of binaries through Ghidra, one ESPDOT line per finished one
CONTAINER = r"""
h=$(ls -d /opt/ghidra*/support/analyzeHeadless | head -1)
sed "s/^MAXMEM=.*/MAXMEM=$HEAP""M/" "$h" > "${h}Small"
chmod +x "${h}Small"
export H="${h}Small"
find /stage/in -type f -print0 | xargs -0 -n "$CHUNK" -P "$JOBS" bash -c '
  project=$(mktemp -d)
  "$H" "$project" p -import "$@" -scriptPath /scripts \
    -postScript DumpPseudocode.java /stage/out /stage/skip \
    -deleteProject -max-cpu 1 2>&1 | grep --line-buffered ESPDOT
  rm -rf -- "$project" "$@"
' _
"""


def skipped(unstripped):
    """Addresses Ghidra need not decompile: runtime code, and main (the test
    driver, ignored by select_builds.py) unless it is the only function."""
    # Ghidra loads position-independent executables at 0x100000
    base = 0x100000 if unstripped.read_bytes()[16] == 3 else 0
    out = subprocess.run(["nm", "-f", "sysv", str(unstripped)], capture_output=True, text=True, check=True).stdout
    runtime, main, others = [], None, False
    for line in out.splitlines():
        fields = [f.strip() for f in line.split("|")]
        if len(fields) != 7 or fields[6] != ".text":
            continue
        name, address = fields[0], int(fields[1], 16) + base
        if RUNTIME.match(name):
            runtime.append(address)
        elif name == "main":
            main = address
        else:
            others = True
    return runtime + ([main] if others and main is not None else [])


def undecided(manifest):
    """Records of programs that have builds not yet judged."""
    records = [json.loads(line) for line in manifest.read_text().splitlines()]
    programs = {r["program"] for r in records if "order" in r and not r.get("selected")}
    return [r for r in records if r["program"] in programs]


def keep(results):
    """Move finished pseudocode into the cache, replacing older versions."""
    for result in results.iterdir():
        if result.suffix == ".part":
            continue
        program, rest = result.name.split("__", 1)
        profile = rest.rsplit(".", 1)[0]
        (CACHE / program).mkdir(parents=True, exist_ok=True)
        for old in (CACHE / program).glob(f"{profile}.*.c"):
            old.unlink()
        shutil.move(result, CACHE / program / f"{rest}.c")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("dataset", type=Path)
    ap.add_argument("pseudocode", type=Path)
    ap.add_argument("--image", default="ghidra-mcp:local")
    args = ap.parse_args()

    records = undecided(args.dataset / "manifest.jsonl")
    if not records:
        ui.heading("Decompile")
        print("  nothing to do: selected.toml covers every program")
        return

    with tempfile.TemporaryDirectory(prefix="esperware-ghidra.") as stage:
        stage = Path(stage)
        for name in ("in", "skip", "out"):
            (stage / name).mkdir()

        def prepare(r):
            """Find one build in the cache, or queue it for Ghidra."""
            elf = args.dataset / r["program"] / f"{r['profile']}.stripped.elf"
            digest = hashlib.sha256(elf.read_bytes()).hexdigest()[:12]
            cached = CACHE / r["program"] / f"{r['profile']}.{digest}.c"
            target = args.pseudocode / r["program"] / f"{r['profile']}.c"
            if not (cached.exists() and cached.stat().st_size):
                job = f"{r['program']}__{r['profile']}.{digest}"
                shutil.copyfile(elf, stage / "in" / job)
                addresses = skipped(elf.with_name(f"{r['profile']}.unstripped.elf"))
                (stage / "skip" / job).write_text("".join(f"{a}\n" for a in addresses))
            return cached, target

        ui.heading("Prepare")
        started = time.monotonic()
        wanted = []
        pool = ThreadPoolExecutor()
        try:
            for done, found in enumerate(pool.map(prepare, records), 1):
                wanted.append(found)
                ui.progress(done, len(records), started)
        finally:
            pool.shutdown(cancel_futures=True)

        todo = len(os.listdir(stage / "in"))
        free = int(re.search(r"MemAvailable:\s+(\d+)", Path("/proc/meminfo").read_text())[1]) // 1024
        # one JVM per core, but never more than fit in free RAM: swapping is far slower
        jobs = max(1, min(os.cpu_count(), (free - 1500) // (HEAP + 200)))

        ui.heading("Decompile")
        ui.row("binaries", len(records))
        ui.row("already decompiled", len(records) - todo)
        ui.row("for Ghidra", todo)
        ui.row("cache", f"{CACHE.relative_to(ART)}/")
        if todo:
            ui.row("Ghidra processes", jobs)
            print()
            name = f"esperware-ghidra-{os.getpid()}"
            run = [
                "podman", "run", "--rm", "--network=none", "--name", name, "--tmpfs", "/tmp",
                "-v", f"{stage}:/stage", "-v", f"{SCRIPTS}:/scripts:ro",
                "-e", f"HEAP={HEAP}", "-e", f"CHUNK={CHUNK}", "-e", f"JOBS={jobs}",
                "--entrypoint", "bash", args.image, "-c", CONTAINER,
            ]  # fmt: skip
            started, done = time.monotonic(), 0
            ui.progress(0, todo, started, "  starting Ghidra")
            ghidra = subprocess.Popen(run, stdout=subprocess.PIPE, text=True)
            try:
                for _ in ghidra.stdout:
                    done += 1
                    ui.progress(done, todo, started)
                if ghidra.wait():
                    print(ui.paint("\n  some Ghidra runs failed", "31;1"), file=sys.stderr)
            finally:
                if ghidra.poll() is None:  # ctrl-c: take the container down too
                    subprocess.run(["podman", "kill", name], capture_output=True)
                keep(stage / "out")  # also what finished before a stop

    for cached, target in wanted:
        if cached.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(cached, target)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(130)
