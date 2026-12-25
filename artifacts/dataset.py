#!/usr/bin/env python3
"""`just dataset`: build_dataset.py inside the pinned container. Press q to stop.

Everything is built in RAM; build/dataset is updated once, at the end. Stopping
(q or ctrl-c) leaves it as it was.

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

import build_dataset
import ui

ART = Path(__file__).resolve().parent
DATASET = ART / "build" / "dataset"
IMAGE = "esperware-dataset"
CONTAINER = f"esperware-build-{os.getpid()}"

stop = threading.Event()


def interrupt():
    """Stop the build; safe to call more than once."""
    stop.set()
    subprocess.run(["podman", "kill", CONTAINER], capture_output=True)


def watch_keys(finished):
    fd = sys.stdin.fileno()
    while not finished.is_set():
        if select.select([fd], [], [], 0.2)[0] and os.read(fd, 1) in (b"q", b"Q"):
            print(ui.paint("\n\n  stopping...", "33"), flush=True)
            interrupt()
            return


def check_stop():
    if stop.is_set():
        raise KeyboardInterrupt


def build(stage, args):
    """Run build_dataset.py with `stage` as its build/dataset; returns its exit status."""
    check_stop()
    terminal = ["-t", "-e", f"COLUMNS={shutil.get_terminal_size().columns}"] if sys.stdout.isatty() else []
    command = [
        "podman", "run", "--rm", "--network=none", "--name", CONTAINER, *terminal, "--tmpfs", "/tmp",
        "-v", f"{ART}:/work", "-v", f"{stage}:/work/build/dataset",
        "-w", "/work", IMAGE, "python3", "-B", "build_dataset.py", *args,
    ]  # fmt: skip
    status = subprocess.run(command, stdin=subprocess.DEVNULL).returncode
    check_stop()
    return status


def files(directory):
    return [f.relative_to(directory) for f in directory.rglob("*") if f.is_file()]


def copy(source, target, names):
    """Copy the files that differ, with a progress line; returns how many did."""
    started, written = time.monotonic(), 0
    for done, name in enumerate(names, 1):
        check_stop()
        if not ((target / name).is_file() and filecmp.cmp(source / name, target / name, shallow=False)):
            (target / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source / name, target / name)
            written += 1
        if done % 200 == 0 or done == len(names):
            ui.progress(done, len(names), started)
    return written


def load(stage):
    """Copy the existing dataset into RAM, so a `-p` run merges with it."""
    if DATASET.exists() and (names := files(DATASET)):
        ui.heading("Load")
        copy(DATASET, stage, names)


def save(stage):
    """Make build/dataset equal to the staged one, writing only what differs."""
    ui.heading("Save")
    names = files(stage)
    written = copy(stage, DATASET, names)
    stale = set(files(DATASET)) - set(names)
    for name in stale:
        (DATASET / name).unlink()
    for folder in DATASET.iterdir():
        if folder.is_dir() and not any(folder.iterdir()):
            folder.rmdir()
    ui.row("written", f"{written} files", f"{len(names) - written} unchanged, {len(stale)} stale removed")
    ui.row("dataset", DATASET)


def pipeline(stage, args):
    build_dataset.parse_args(args)  # a usage error exits here, before the dataset is loaded
    if {"-h", "--help", "--plan"} & set(args):
        return build(stage, args)  # nothing is written
    load(stage)
    failed = build(stage, args)
    if (stage / "manifest.jsonl").exists():
        save(stage)
    return failed


def main():
    if subprocess.run(["podman", "image", "exists", IMAGE]).returncode:
        sys.exit(f"no {IMAGE} image: run `just image`")

    keys = sys.stdin.isatty()
    finished = threading.Event()
    saved = termios.tcgetattr(sys.stdin) if keys else None
    signal.signal(signal.SIGTERM, lambda *_: interrupt())
    try:
        if keys:
            tty.setcbreak(sys.stdin)  # one key at a time, no echo; ctrl-c still works
            threading.Thread(target=watch_keys, args=(finished,), daemon=True).start()
            print(ui.paint("  press q to stop", "2"))
        with tempfile.TemporaryDirectory(prefix="esperware.") as stage:
            return pipeline(Path(stage), sys.argv[1:])
    except KeyboardInterrupt:
        interrupt()
        print(f"\n  stopped. {DATASET.relative_to(ART)}/ is unchanged.")
        return 0
    finally:
        finished.set()
        if saved:
            termios.tcsetattr(sys.stdin, termios.TCSADRAIN, saved)


if __name__ == "__main__":
    sys.exit(main())
