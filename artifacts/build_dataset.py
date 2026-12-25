#!/usr/bin/env python3
"""Compile codes/<name>/ into the builds its source calls for.

plan.py reads the sources and rules.toml says which flags they need. Each
codes/<name>/ directory is one program: its .c/.cpp files make one binary per build.

Output: <out>/<name>/<build>.{unstripped,stripped}.elf and <out>/manifest.jsonl.
A build whose stripped binary is byte-identical to an earlier one is removed.

A build is skipped when nothing it depends on changed since the last run: the
compiler version, the command line and every file in the program's directory are
hashed into a key kept in <out>/cache.jsonl.
"""

import argparse
import fnmatch
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

import plan
import ui

HERE = Path(__file__).resolve().parent
CODES = HERE / "codes"


def parse_args(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("builds", nargs="*", help="only these (gcc-O2, clang-O2-no-inline, ...), keeping the others")
    ap.add_argument("--all", action="store_true", help="ignore the triggers and add the optional hardening builds")
    ap.add_argument("--plan", action="store_true", help="print each program's triggers and builds, compile nothing")
    ap.add_argument("-p", "--program", default="*", help="only programs whose name matches this glob")
    ap.add_argument("-j", "--jobs", type=int, default=os.cpu_count(), help="compilers running at once (default: all cores)")
    ap.add_argument("--no-cache", action="store_true", help="build everything again, even if nothing changed")
    ap.add_argument("-v", "--verbose", action="store_true", help="one line per build")
    ap.add_argument("--out", type=Path, default=Path("build/dataset"), help="output directory")
    args = ap.parse_args(argv)
    if args.all and args.builds:
        ap.error("give --all or build names, not both")
    if unknown := sorted(set(args.builds) - plan.known()):
        ap.error(f"unknown build {', '.join(unknown)}; known: {', '.join(sorted(plan.known()))}")
    if args.jobs < 1:
        ap.error("--jobs must be at least 1")
    args.out = (HERE / args.out).resolve()
    if not args.out.is_relative_to(HERE):
        ap.error(f"--out must be inside {HERE}")
    return args


def planned(programs, args):
    """[(program, build)] to compile, and each program's triggers."""
    jobs, triggers = [], {}
    for program in programs:
        # a named build is looked up among everything the program could have
        builds, info = plan.plan(program, every=args.all or bool(args.builds))
        jobs += [(program, b) for b in builds if not args.builds or b["name"] in args.builds]
        triggers[program.name] = sorted(info["triggers"])
        if unknown := sorted(info["unknown_tags"]):
            print(ui.paint(f"  {program.name}: unknown @esw tags: {' '.join(unknown)}", "33"), file=sys.stderr)
        if info["unconfirmed_tags"]:
            tags = " ".join(sorted(info["unconfirmed_tags"]))
            print(ui.paint(f"  {program.name}: @esw tags the source does not show: {tags}", "33"), file=sys.stderr)
    return jobs, triggers


def pkg_config(option, libraries):
    result = subprocess.run(["pkg-config", option, *libraries], capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(result.stderr.strip())
    return result.stdout.split()


def cache_key(program, command, version):
    """Hash of everything a build depends on: compiler, command line, the program's files."""
    h = hashlib.sha256(json.dumps([version, command]).encode())
    for f in sorted(p for p in program.rglob("*") if p.is_file()):
        h.update(f.relative_to(program).as_posix().encode() + b"\0")
        h.update(f.read_bytes())
    return h.hexdigest()


def compile_one(program, build, out, versions, cache):
    """Compile and strip one build; the record says what was made, or why not.

    `cache` maps (program, build) to the last run's entry; a matching key reuses it."""
    started = time.monotonic()
    sources = plan.sources(program)
    cpp = any(s.suffix in plan.CPP_EXT for s in sources)
    record = {"program": program.name, "profile": build["name"]}
    unstripped = out / program.name / f"{build['name']}.unstripped.elf"
    stripped = out / program.name / f"{build['name']}.stripped.elf"
    try:
        flags = [*build["flags"], *([] if cpp else [f"-std={plan.RULES['c_standard']}"])]
        libraries = [*(["-lstdc++"] if cpp else []), "-lm"]
        if build["pkg_config"]:
            flags += pkg_config("--cflags", build["pkg_config"])
            libraries += pkg_config("--libs", build["pkg_config"])
        command = [
            build["cc"],
            *flags,
            # the same output on any machine with the same toolchain
            f"-ffile-prefix-map={program}=/src/{program.name}",
            f"-frandom-seed={program.name}",
            "-Wl,--build-id=none",  # it would differ between otherwise identical binaries
            "-g",
            *map(str, sources),
            "-o", str(unstripped),
            *libraries,
        ]  # fmt: skip
        key = cache_key(program, [c if c != str(unstripped) else "OUT" for c in command], versions[build["cc"]])
        record["key"] = key
        if (hit := cache.get((program.name, build["name"]))) and hit["key"] == key:
            # a build removed as a duplicate has no files; the caller checks it still is one
            if (unstripped.exists() and stripped.exists()) or hit["dropped"]:
                record = {**hit["record"], "cached": True}
                record["seconds"] = time.monotonic() - started
                return record
        env = {**os.environ, "SOURCE_DATE_EPOCH": "0", "LC_ALL": "C"}
        # the debug info records the working directory, so it is the mapped one
        result = subprocess.run(command, capture_output=True, text=True, env=env, cwd=program)
        if result.returncode:
            raise RuntimeError(result.stderr.strip())
        subprocess.run(["strip", "--strip-all", "-o", str(stripped), str(unstripped)], check=True)
        record |= {
            "cc": build["cc"],
            "flags": [*flags, *libraries],
            "pkg_config": build["pkg_config"],
            "sources": [s.relative_to(program).as_posix() for s in sources],
            "unstripped": str(unstripped.relative_to(HERE)),
            "stripped": str(stripped.relative_to(HERE)),
            "sha256": hashlib.sha256(stripped.read_bytes()).hexdigest(),
            "size": stripped.stat().st_size,
        }
    except (RuntimeError, OSError, subprocess.CalledProcessError) as error:
        record["error"] = str(error)
    record["seconds"] = time.monotonic() - started
    return record


def compile_all(jobs, versions, cache, args):
    """Records in job order (base builds first), and the hottest CPU reading."""
    ui.heading("Compile")
    started = time.monotonic()
    hottest, broken, total = None, 0, len(jobs)
    pool = ThreadPoolExecutor(args.jobs)
    try:
        futures = [pool.submit(compile_one, program, build, args.out, versions, cache) for program, build in jobs]
        for done, future in enumerate(as_completed(futures), 1):
            r = future.result()
            broken += "error" in r
            name = f"{r['program']}  {r['profile']}"
            if args.verbose:
                temp = ui.temperature()
                size = ui.paint("FAILED", "31;1") if "error" in r else f"{r['size'] / 1024:5.0f} KB"
                heat = f"{temp:3}°C " if temp is not None else ""
                print(f"{heat}[{done:{len(str(total))}}/{total}] {name}  {size}  {r['seconds']:.1f}s")
            else:
                failures = ui.paint(f"  {broken} failed", "31;1") if broken else ""
                temp = ui.progress(done, total, started, f"{failures}  {ui.paint(name, '2')}")
            if temp is not None:
                hottest = max(temp, hottest or temp)
    finally:
        pool.shutdown(cancel_futures=True)  # ctrl-c: do not start the rest
    return [f.result() for f in futures], hottest


def read_manifest(path):
    return [json.loads(line) for line in path.read_text().splitlines()] if path.exists() else []


def read_cache(path):
    entries = [json.loads(line) for line in path.read_text().splitlines()] if path.exists() else []
    return {(e["record"]["program"], e["record"]["profile"]): e for e in entries}


def remove(record):
    for key in ("unstripped", "stripped"):
        (HERE / record[key]).unlink(missing_ok=True)


def main():
    args = parse_args()
    programs = sorted(
        d for d in CODES.iterdir() if d.is_dir() and fnmatch.fnmatch(d.name, args.program) and plan.sources(d)
    )
    if not programs:
        sys.exit(f"no programs match {args.program!r}: put .c/.cpp files in {CODES}/<name>/")
    jobs, triggers = planned(programs, args)

    if args.plan:
        for program in programs:
            names = [b["name"] for p, b in jobs if p == program]
            ui.heading(program.name)
            ui.row("triggers", " ".join(triggers[program.name]))
            ui.row("builds", len(names))
            print(*(f"    {n}" for n in names), sep="\n")
        return
    if not jobs:
        sys.exit("nothing to build: none of the named builds applies to these programs")

    versions = {}
    for cc in sorted({b["cc"] for _, b in jobs}):
        if not shutil.which(cc):
            sys.exit(f"{cc} not found")
        versions[cc] = subprocess.run([cc, "--version"], capture_output=True, text=True).stdout.splitlines()[0]
    ui.heading("Build")
    ui.row("programs", len(programs))
    ui.row("builds", len(jobs))
    for cc, version in versions.items():
        ui.row(cc, version)

    # A full plan replaces everything these programs had; named builds only themselves.
    manifest = args.out / "manifest.jsonl"
    cache_path = args.out / "cache.jsonl"
    building = {(program.name, build["name"]) for program, build in jobs}
    replaced = {program.name for program, _ in jobs}
    old_cache = read_cache(cache_path)
    # Builds being redone keep their files until they are rebuilt or found unchanged.
    kept = []
    for r in read_manifest(manifest):
        if (r["program"], r["profile"]) in building:
            continue
        if not args.builds and r["program"] in replaced:
            remove(r)
        elif (HERE / r["stripped"]).exists():
            kept.append(r)
    new_cache = {
        pair: e for pair, e in old_cache.items()
        if pair not in building and (args.builds or pair[0] not in replaced)
    }  # fmt: skip
    for program in replaced:
        (args.out / program).mkdir(parents=True, exist_ok=True)

    started = time.monotonic()
    results, hottest = compile_all(jobs, versions, {} if args.no_cache else old_cache, args)

    seen = {(r["program"], r["sha256"]) for r in kept}
    new = identical = failed = reused = 0
    for (program, build), r in zip(jobs, results):
        if r.get("cached") and not (HERE / r["stripped"]).exists() and (r["program"], r["sha256"]) not in seen:
            r = compile_one(program, build, args.out, versions, {})  # it was a duplicate last time, not now
        if "error" in r:
            failed += 1
            print(f"\n{ui.paint('FAILED', '31;1')} {r['program']} [{r['profile']}]\n{r['error']}", file=sys.stderr)
            remove({k: f"{args.out}/{r['program']}/{r['profile']}.{k}.elf" for k in ("unstripped", "stripped")})
            continue
        key = (r["program"], r["sha256"])
        reused += r.pop("cached", False)
        entry = {"record": {k: v for k, v in r.items() if k != "seconds"}, "key": r["key"], "dropped": False}
        new_cache[(r["program"], r["profile"])] = entry
        if key in seen and not args.builds:  # builds asked for by name are wanted as they are
            identical += 1
            entry["dropped"] = True
            remove(r)
            continue
        seen.add(key)
        r["cc_version"] = versions[r["cc"]]
        r["triggers"] = triggers[r["program"]]
        del r["seconds"]  # the manifest stays the same across runs
        del r["key"]
        kept.append(r)
        new += 1

    kept.sort(key=lambda r: (r["program"], r["profile"]))
    args.out.mkdir(parents=True, exist_ok=True)
    manifest.write_text("".join(json.dumps(r) + "\n" for r in kept))
    cache_path.write_text("".join(json.dumps(e) + "\n" for _, e in sorted(new_cache.items())))

    per_program = sorted(Counter(r["program"] for r in kept).values()) or [0]
    ui.heading("Build summary")
    ui.counted("kept", new, len(results), "32")
    ui.counted("unchanged, skipped", reused, len(results))
    ui.counted("identical to another", identical, len(results))
    ui.counted("failed", failed, len(results), "31;1" if failed else "0")
    ui.row("per program", f"{per_program[0]} min, {per_program[len(per_program) // 2]} median, {per_program[-1]} max")
    ui.row("time", ui.duration(time.monotonic() - started), f"CPU peak {hottest}°C" if hottest is not None else "")
    ui.row("manifest", manifest, f"{len(kept)} entries")
    if len(programs) > 1:
        ui.heading("Programs per trigger")
        for name, count in Counter(t for p in programs for t in triggers[p.name]).most_common():
            ui.counted(name, count, len(programs))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(130)
