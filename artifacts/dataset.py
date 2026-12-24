#!/usr/bin/env python3
"""`just dataset`: compile, decompile with Ghidra, drop near-copies. Press q to stop.

Everything happens in RAM; build/dataset is replaced once, at the end. Stopping
(q or ctrl-c) leaves it as it was and keeps the pseudocode already decompiled.

Arguments are passed to build_dataset.py.
"""

import filecmp
import os
import select
import shutil
import signal
import subprocess
import sys
import tempfile
import termios
import threading
import time
import tty
from pathlib import Path

import ui

ART = Path(__file__).resolve().parent
DATASET = ART / "build" / "dataset"
IMAGE, GHIDRA_IMAGE = "esperware-dataset", "ghidra-mcp:local"

stop = threading.Event()
current = None  # (process, container name or None) of the running step


def interrupt():
    """Stop the running step; safe to call more than once."""
    stop.set()
    if current is None:
        return
    process, container = current
    if container:
        subprocess.run(["podman", "kill", container], capture_output=True)
    else:
        process.send_signal(signal.SIGINT)  # it stops its own container and saves results


def watch_keys(finished):
    fd = sys.stdin.fileno()
    while not finished.is_set():
        if select.select([fd], [], [], 0.2)[0] and os.read(fd, 1) in (b"q", b"Q"):
            print(ui.paint("\n\n  stopping...", "33"), flush=True)
            interrupt()
            return


def step(command, container=None):
    """Run one step to its end; returns its exit status."""
    global current
    if stop.is_set():
        raise KeyboardInterrupt
    process = subprocess.Popen(command, stdin=subprocess.DEVNULL)
    current = (process, container)
    status = process.wait()
    current = None
    if stop.is_set():
        raise KeyboardInterrupt
    return status


def in_container(name, stage, pseudo, script, *args):
    name_ = f"esperware-{name}-{os.getpid()}"
    terminal = ["-t", "-e", f"COLUMNS={shutil.get_terminal_size().columns}"] if sys.stdout.isatty() else []
    command = [
        "podman", "run", "--rm", "--network=none", "--name", name_, *terminal, "--tmpfs", "/tmp",
        "-v", f"{ART}:/work", "-v", f"{stage}:/work/build/dataset", "-v", f"{pseudo}:/pseudocode",
        "-w", "/work", IMAGE, "python3", "-B", script, *args,
    ]  # fmt: skip
    return step(command, name_)


def files(directory):
    return [f.relative_to(directory) for f in directory.rglob("*") if f.is_file()]


def load(stage):
    """Copy the existing dataset into RAM, so a `-p` run merges with it."""
    names = files(DATASET) if DATASET.exists() else []
    if not names:
        return
    ui.heading("Load")
    started = time.monotonic()
    for done, name in enumerate(names, 1):
        if stop.is_set():
            raise KeyboardInterrupt
        (stage / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(DATASET / name, stage / name)
        if done % 200 == 0 or done == len(names):
            ui.progress(done, len(names), started)


def save(stage):
    """Make build/dataset equal to the staged one, writing only what differs."""
    ui.heading("Save")
    started = time.monotonic()
    names, written = files(stage), 0
    for done, name in enumerate(names, 1):
        source, target = stage / name, DATASET / name
        if not (target.is_file() and filecmp.cmp(source, target, shallow=False)):
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
            written += 1
        if done % 200 == 0 or done == len(names):
            ui.progress(done, len(names), started)
    stale = set(files(DATASET)) - set(names)
    for name in stale:
        (DATASET / name).unlink()
    for folder in DATASET.iterdir():
        if folder.is_dir() and not any(folder.iterdir()):
            folder.rmdir()
    ui.row("written", f"{written} files", f"{len(names) - written} unchanged, {len(stale)} stale removed")
    ui.row("dataset", DATASET)


def pipeline(stage, pseudo, args):
    load(stage)
    failed = in_container("build", stage, pseudo, "build_dataset.py", *args)
    if "-h" in args or "--help" in args:
        return failed
    if failed and not (stage / "manifest.jsonl").exists():
        return failed
    decompile = [sys.executable, "-B", str(ART / "ghidra" / "decompile.py"), str(stage), str(pseudo)]
    status = step([*decompile, "--image", GHIDRA_IMAGE]) or in_container(
        "select", stage, pseudo, "select_builds.py", "--pseudocode", "/pseudocode"
    )
    if status:
        return status
    save(stage)
    return failed


def main():
    for image, how in ((IMAGE, "just image"), (GHIDRA_IMAGE, "just image in the repository root")):
        if subprocess.run(["podman", "image", "exists", image]).returncode:
            sys.exit(f"no {image} image: run `{how}`")

    keys = sys.stdin.isatty()
    finished = threading.Event()
    saved = termios.tcgetattr(sys.stdin) if keys else None
    signal.signal(signal.SIGTERM, lambda *_: interrupt())
    try:
        if keys:
            tty.setcbreak(sys.stdin)  # one key at a time, no echo; ctrl-c still works
            threading.Thread(target=watch_keys, args=(finished,), daemon=True).start()
            print(ui.paint("  press q to stop", "2"))
        with (
            tempfile.TemporaryDirectory(prefix="esperware.") as stage,
            tempfile.TemporaryDirectory(prefix="esperware-pseudo.") as pseudo,
        ):
            return pipeline(Path(stage), Path(pseudo), sys.argv[1:])
    except KeyboardInterrupt:
        interrupt()
        print(f"\n  stopped. {DATASET.relative_to(ART)}/ is unchanged; finished decompiles are cached.")
        return 0
    finally:
        finished.set()
        if saved:
            termios.tcsetattr(sys.stdin, termios.TCSADRAIN, saved)


if __name__ == "__main__":
    sys.exit(main())
