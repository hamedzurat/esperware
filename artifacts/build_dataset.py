#!/usr/bin/env python3
"""Build dataset binaries from codes/<name>/ with the profiles in profiles.toml.

Which profiles each program gets is set in dataset.toml.

Each codes/<name>/ directory is one program: all its .c/.cpp files are compiled
and linked into one binary per profile.

Output: build/dataset/<name>/<profile>.{unstripped,stripped}.elf + manifest.jsonl.
A build is dropped when its code matches another one of the same program and compiler,
ignoring register names and addresses: Ghidra shows them as the same. O0 and O3 win.

select_builds.py later drops builds whose Ghidra pseudocode adds nothing, and
records the survivors in selected.toml. A program listed there is built straight
from that list, without Ghidra, until its sources, profiles or toolchain change.
"""

import argparse
import fnmatch
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
import tomllib
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import ui  # noqa: E402

CODES = HERE / "codes"
CPP_EXT = {".cpp", ".cc", ".cxx"}
PROFILES = tomllib.loads((HERE / "profiles.toml").read_text())
COMMON = PROFILES.get(
    "common", []
)  # flags before every profile's own; the profile's win
C_STANDARD = ["-std=c11"]
RUNTIME = re.compile(r"^(_([^Z].*)?|deregister_tm_clones|register_tm_clones|frame_dummy|set_fast_math|.*@plt)$")
REGISTER = re.compile(r"\b([re]?(ax|bx|cx|dx|si|di|bp|sp)|[abcd][lh]|(si|di|bp|sp)l|r([89]|1[0-5])[dwb]?)\b")
REWRITES = [
    (re.compile(r"\b[0-9a-f]+ <([^>@]*)@plt>"), r"\1@plt"),  # keep library call names
    (re.compile(r"\b[0-9a-f]+ <[^>]*>"), "T"),
    (re.compile(r"\[rip\+0x[0-9a-f]+\]"), "[G]"),
    (re.compile(r"0x[0-9a-f]{5,}"), "A"),
    (REGISTER, "R"),
    (re.compile(r"\b([xyz]mm)\d+"), r"\1"),
]


def functions(elf):
    """The program's own instructions per function, without registers, addresses or padding."""
    text = subprocess.run(
        ["objdump", "-d", "--no-show-raw-insn", "-j", ".text", "-M", "intel", str(elf)],
        capture_output=True,
        text=True,
        check=True,
    ).stdout
    funcs, body = {}, None
    for line in text.splitlines():
        if label := re.match(r"^[0-9a-f]+ <(.+)>:$", line):
            name = label[1]
            body = None if RUNTIME.match(name) else funcs.setdefault(name.split(".")[0], [])
            continue
        if body is None or "\t" not in line:
            continue
        ins = line.split("\t", 1)[1].split("#")[0].strip()
        if re.match(r"^(nop|data16|cs nop|xchg +ax,ax|int3|endbr64)", ins):
            continue
        for pattern, replacement in REWRITES:
            ins = pattern.sub(replacement, ins)
        body.append(" ".join(ins.split()))
    return funcs


def build(program, profile, out):
    sources = sorted(p for p in program.iterdir() if p.suffix in {".c"} | CPP_EXT)
    language_flags = [] if any(s.suffix in CPP_EXT for s in sources) else C_STANDARD
    out_dir = out / program.name
    out_dir.mkdir(parents=True, exist_ok=True)
    unstripped = out_dir / f"{profile['name']}.unstripped.elf"
    stripped = out_dir / f"{profile['name']}.stripped.elf"
    libs = ["-lm"]
    if any(s.suffix in CPP_EXT for s in sources):
        # gcc/clang pick the language per file, but not the C++ runtime
        libs.insert(0, "-lc++" if "-stdlib=libc++" in profile["flags"] else "-lstdc++")
    # Same output on any machine with the same toolchain: no checkout path, clock or random names.
    repro = [
        f"-ffile-prefix-map={program}=/src/{program.name}",
        f"-frandom-seed={program.name}",
    ]
    pkg_config = profile.get("pkg_config", [])
    pkg_cflags = pkg_libs = []
    if pkg_config:
        cflags = subprocess.run(
            ["pkg-config", "--cflags", *pkg_config], capture_output=True, text=True
        )
        if cflags.returncode != 0:
            return {
                "program": program.name,
                "profile": profile["name"],
                "seconds": 0,
                "error": cflags.stderr.strip(),
            }
        link_flags = subprocess.run(
            ["pkg-config", "--libs", *pkg_config], capture_output=True, text=True
        )
        if link_flags.returncode != 0:
            return {
                "program": program.name,
                "profile": profile["name"],
                "seconds": 0,
                "error": link_flags.stderr.strip(),
            }
        pkg_cflags = cflags.stdout.split()
        pkg_libs = link_flags.stdout.split()
    cmd = [
        profile["cc"],
        *COMMON,
        *profile["flags"],
        *language_flags,
        *pkg_cflags,
        *repro,
        "-g",
        *map(str, sources),
        "-o",
        str(unstripped),
        *libs,
        *pkg_libs,
    ]
    env = {**os.environ, "SOURCE_DATE_EPOCH": "0", "LC_ALL": "C"}
    # cwd is recorded in the debug info, so it must be the directory the prefix map covers.
    t0 = time.monotonic()
    res = subprocess.run(cmd, capture_output=True, text=True, env=env, cwd=program)
    seconds = time.monotonic() - t0
    if res.returncode != 0:
        return {
            "program": program.name,
            "profile": profile["name"],
            "seconds": seconds,
            "error": res.stderr.strip(),
        }
    subprocess.run(
        ["strip", "--strip-all", "-o", str(stripped), str(unstripped)], check=True
    )
    funcs = functions(unstripped)
    return {
        "program": program.name,
        "profile": profile["name"],
        "sources": [s.name for s in sources],
        "cc": profile["cc"],
        "flags": [*COMMON, *profile["flags"], *language_flags, *pkg_cflags, *pkg_libs],
        "pkg_config": pkg_config,
        "unstripped": str(unstripped.relative_to(HERE)),
        "stripped": str(stripped.relative_to(HERE)),
        "sha256": hashlib.sha256(stripped.read_bytes()).hexdigest(),
        "code": hashlib.sha256(json.dumps(funcs, sort_keys=True).encode()).hexdigest(),
        "size": stripped.stat().st_size,
        "seconds": seconds,
    }


def is_cpp(program):
    return any(f.suffix in CPP_EXT for f in program.iterdir())


def planned(program, config, profiles):
    """Profiles dataset.toml gives a program, in priority order; all if none."""

    def names(table):
        found = []
        for glob, entries in config.get(table, {}).items():
            if not fnmatch.fnmatch(program.name, glob):
                continue
            for entry in entries:
                both = [f"{cc}-{mid}{entry}" for cc in ("gcc", "clang") for mid in ("", "O2-")]
                expanded = [entry] if entry in profiles else [n for n in both if n in profiles]
                if not expanded:
                    sys.exit(f"dataset.toml [{table}] {glob!r}: unknown profile {entry!r}")
                found += expanded
        return found

    if only := names("only"):
        wanted = dict.fromkeys(only, True)
    else:
        wanted = dict.fromkeys(names("try"), False)
        wanted.update(dict.fromkeys(names("keep"), True))
    if not wanted:
        return list(profiles.values())
    return [{**profiles[n], "keep": True} if keep else profiles[n] for n, keep in wanted.items()]


def fingerprint(program, profiles, config):
    """Changes when anything that could change the selection of this program does."""
    container = HERE / "Containerfile"
    inputs = [
        COMMON,
        [[p.get(k) for k in ("name", "cc", "flags", "pkg_config", "shows", "keep")] for p in profiles],
        [config.get("drop_if_alike"), config.get("always_keep")],
        container.read_text() if container.exists() else "",
    ]
    h = hashlib.sha256(json.dumps(inputs).encode())
    for source in sorted(f for f in program.rglob("*") if f.is_file()):
        h.update(source.relative_to(program).as_posix().encode() + b"\0" + source.read_bytes() + b"\0")
    return h.hexdigest()[:16]


def plan(programs, config, profiles, refresh):
    """(jobs, fingerprints of the programs that still need Ghidra's judgement)."""
    saved = HERE / "selected.toml"
    frozen = tomllib.loads(saved.read_text()) if saved.exists() and not refresh else {}
    jobs, undecided = [], {}
    for program in programs:
        wanted = planned(program, config, profiles)
        inputs = fingerprint(program, wanted, config)
        entry = frozen.get(program.name)
        if entry and entry["inputs"] == inputs:
            jobs += [(program, {**p, "keep": True}) for p in wanted if p["name"] in entry["profiles"]]
        else:
            jobs += [(program, p) for p in wanted]
            undecided[program.name] = inputs
    return jobs, undecided


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument(
        "profiles",
        nargs="*",
        help="build these profiles instead of the dataset.toml plan",
    )
    ap.add_argument(
        "--all",
        action="store_true",
        help="build every profile instead of the dataset.toml plan",
    )
    ap.add_argument(
        "--refresh",
        action="store_true",
        help="ignore selected.toml and let Ghidra choose again",
    )
    ap.add_argument(
        "--drop-if-alike",
        type=float,
        metavar="0..1",
        help="use this instead of drop_if_alike in dataset.toml",
    )
    ap.add_argument("-v", "--verbose", action="store_true", help="one line per build")
    ap.add_argument(
        "--out", type=Path, default=Path("build/dataset"), help="output directory"
    )
    ap.add_argument(
        "-p",
        "--program",
        default="*",
        help="only programs whose name matches this glob",
    )
    args = ap.parse_args()
    OUT = (HERE / args.out).resolve()
    MANIFEST = OUT / "manifest.jsonl"

    profiles = {p["name"]: p for p in PROFILES["profile"]}
    if args.all and args.profiles:
        ap.error("give --all or profile names, not both")
    if unknown := [n for n in args.profiles if n not in profiles]:
        ap.error(f"unknown profile {unknown}; known: " + ", ".join(profiles))
    programs = (
        sorted(
            d
            for d in CODES.iterdir()
            if d.is_dir()
            and fnmatch.fnmatch(d.name, args.program)
            and any(f.suffix in {".c"} | CPP_EXT for f in d.iterdir())
        )
        if CODES.is_dir()
        else []
    )
    if not programs:
        sys.exit(
            f"no programs match {args.program!r}: put .c/.cpp files in {CODES}/<name>/"
        )

    cfg = HERE / "dataset.toml"
    config = tomllib.loads(cfg.read_text()) if cfg.exists() else {}
    if args.drop_if_alike is not None:
        config["drop_if_alike"] = args.drop_if_alike
    alike = config.get("drop_if_alike", 0.9)
    if not 0 <= alike <= 1:
        ap.error(f"drop_if_alike must be between 0 and 1, not {alike}")
    undecided = {}
    if args.all:
        jobs = [(prog, p) for prog in programs for p in profiles.values()]
    elif args.profiles:
        jobs = [(prog, profiles[n]) for prog in programs for n in args.profiles]
    else:
        jobs, undecided = plan(programs, config, profiles, args.refresh)

    # A profile with only = "c" / "cpp" is skipped for programs of the other language.
    jobs = [
        (prog, p)
        for prog, p in jobs
        if p.get("only") in (None, "cpp" if is_cpp(prog) else "c")
    ]

    versions = {}
    for cc in sorted({p["cc"] for _, p in jobs}):
        if not shutil.which(cc):
            sys.exit(f"{cc} not found")
        versions[cc] = subprocess.run(
            [cc, "--version"], capture_output=True, text=True
        ).stdout.splitlines()[0]
    ui.heading("Build")
    saved = len(programs) - len(undecided)
    ui.row("programs", len(programs), f"{saved} from selected.toml, {len(undecided)} for Ghidra to judge" if undecided or saved else "")
    ui.row("builds", len(jobs))
    for cc, version in versions.items():
        ui.row(cc, version)
    ui.row("drop_if_alike", alike, "from --drop-if-alike" if args.drop_if_alike is not None else "from dataset.toml")
    ui.heading("Compile")
    started = time.monotonic()
    hottest = None
    broken = 0
    with ThreadPoolExecutor() as pool:
        futures = [pool.submit(build, prog, p, OUT) for prog, p in jobs]
        total = len(jobs)
        for done, f in enumerate(as_completed(futures), 1):
            r = f.result()
            broken += "error" in r
            name = f"{r['program']}  {r['profile']}"
            if args.verbose:
                temp = ui.temperature()
                size = ui.paint("FAILED", "31;1") if "error" in r else f"{r['size'] / 1024:5.0f} KB"
                heat = f"{temp:3}°C " if temp is not None else ""
                print(f"{heat}[{done:{len(str(total))}}/{total}] {name}  {size}  {r['seconds']:.1f}s")
            else:
                fails = ui.paint(f"  {broken} failed", "31;1") if broken else ""
                temp = ui.progress(done, total, started, f"{fails}  {ui.paint(name, '2')}")
            if temp is not None:
                hottest = max(temp, hottest or temp)
    results = [
        f.result() for f in futures
    ]  # job order, so the duplicate choice is stable

    # Merge with earlier runs so building one profile keeps the others in the manifest.
    rebuilt = {(r["program"], r["profile"]) for r in results}
    kept = []
    if MANIFEST.exists():
        for line in MANIFEST.read_text().splitlines():
            r = json.loads(line)
            if (r["program"], r["profile"]) not in rebuilt and (
                HERE / r["stripped"]
            ).exists():
                kept.append(r)
    if not (args.all or args.profiles):
        # the plan is the whole truth for these programs: forget their other builds
        building = {prog.name for prog, _ in jobs}
        for r in [r for r in kept if r["program"] in building]:
            (HERE / r["stripped"]).unlink(missing_ok=True)
            (HERE / r["unstripped"]).unlink(missing_ok=True)
        kept = [r for r in kept if r["program"] not in building]
    seen = {(r["program"], r["cc"], r.get("code", r["sha256"])): r["profile"] for r in kept}
    # O0 and O3 first, so they are the copy that survives
    keep = {(prog.name, p["name"]) for prog, p in jobs if p.get("keep")}
    results.sort(
        key=lambda r: (
            not re.search(r"-O[03](-|$)", r["profile"]),
            (r["program"], r["profile"]) not in keep,
        )
    )
    failed = new = dupes = 0
    order = {(prog.name, p["name"]): i for i, (prog, p) in enumerate(jobs)}
    ui.heading("Duplicates")
    checking = time.monotonic()
    for done, r in enumerate(results, 1):
        if done % 50 == 0 or done == len(results):
            ui.progress(done, len(results), checking)
        if "error" in r:
            failed += 1
            print(f"\n{ui.paint('FAILED', '31;1')} {r['program']} [{r['profile']}]\n{r['error']}", file=sys.stderr)
            continue
        key = (r["program"], r["cc"], r["code"])
        if key in seen:
            dupes += 1
            (HERE / r["unstripped"]).unlink()
            (HERE / r["stripped"]).unlink()
            continue
        seen[key] = r["profile"]
        name = (r["program"], r["profile"])
        # profiles named on the command line are wanted as they are: no order, no filtering
        if not (args.all or args.profiles or name in keep):
            r["order"] = order[name]
            r["alike"] = alike
            if shows := profiles[r["profile"]].get("shows"):
                r["shows"] = shows
        r["cc_version"] = versions[r["cc"]]
        # a program with a failed build is judged again next time
        if r["program"] in undecided and not any(x["program"] == r["program"] and "error" in x for x in results):
            r["inputs"] = undecided[r["program"]]
        del r["seconds"]  # timing is for the log only; the manifest stays the same across runs
        kept.append(r)
        new += 1

    kept.sort(key=lambda r: (r["program"], r["profile"]))
    MANIFEST.write_text("".join(json.dumps(r) + "\n" for r in kept))

    per_program = sorted(Counter(r["program"] for r in kept).values()) or [0]
    ui.heading("Build summary")
    ui.counted("kept", new, len(results), "32")
    ui.counted("same code as another", dupes, len(results))
    ui.counted("failed", failed, len(results), "31;1" if failed else "0")
    ui.row("per program", f"{per_program[0]} min, {per_program[len(per_program) // 2]} median, {per_program[-1]} max")
    ui.row("time", ui.duration(time.monotonic() - started), f"CPU peak {hottest}°C" if hottest is not None else "")
    ui.row("manifest", MANIFEST, f"{len(kept)} entries")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
