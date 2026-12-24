"""Terminal output shared by build_dataset.py and select_builds.py."""

import os
import re
import shutil
import sys
import time
from pathlib import Path

TTY = sys.stdout.isatty()
COLOR = TTY and "NO_COLOR" not in os.environ and os.environ.get("TERM") != "dumb"


def paint(value, code):
    return f"\033[{code}m{value}\033[0m" if COLOR else str(value)


def heading(title):
    print(f"\n{paint(title, '1;36')}\n{paint('─' * 60, '2')}")


def row(label, value, note=""):
    print(f"  {label:<22}{value}" + (f"  {paint(note, '2')}" if note else ""))


def bar(part, whole, width=24):
    full = round(width * part / max(whole, 1))
    return paint("█" * full, "32") + paint("░" * (width - full), "2")


def counted(label, count, whole, code="0"):
    """One summary line: label, count, share of the whole and a bar."""
    print(f"  {label:<22}{paint(f'{count:>6}', code)}  {100 * count / max(whole, 1):5.1f}%  {bar(count, whole)}")


def duration(seconds):
    minutes, seconds = divmod(int(seconds), 60)
    return f"{minutes}m{seconds:02d}s" if minutes else f"{seconds}s"


def status(text):
    """Redraw the progress line in place."""
    room = shutil.get_terminal_size().columns - 1
    shown = []
    for part in re.split(r"(\033\[[0-9;]*m)", text):
        if part.startswith("\033"):
            shown.append(part)  # colour codes take no room
        else:
            shown.append(part[:room])
            room -= len(shown[-1])
    print("\r\033[K" + "".join(shown), end="", flush=True)


def temperature():
    """CPU temperature in °C from the kernel's sensors, or None if there is none."""
    for sensor in Path("/sys/class/hwmon").glob("hwmon*"):
        try:
            if (sensor / "name").read_text().strip() in ("k10temp", "zenpower", "coretemp"):
                return int((sensor / "temp1_input").read_text()) // 1000
        except (OSError, ValueError):
            continue
    return None


def progress(done, total, started, note=""):
    """The progress line of every long step; returns the temperature it showed.

    Redrawn in place on a terminal, printed every 10% into a log.
    """
    temp = temperature()
    if not TTY and done != total and 10 * done // total == 10 * (done - 1) // total:
        return temp
    elapsed = time.monotonic() - started
    heat = paint(f"{temp:3}°C", "31;1" if temp >= 90 else "33" if temp >= 75 else "32") + " " if temp is not None else ""
    line = (
        f"  {heat}{bar(done, total)} {100 * done // total:3}%  {done:{len(str(total))}}/{total}"
        f"  {duration(elapsed)}" + (f" (~{duration(elapsed / done * (total - done))} left)" if done else "")
    )
    if TTY:
        status(line + note)
        if done == total:
            print()
    else:
        print(line, flush=True)
    return temp
