"""Decide a program's builds from its source. The rules are in rules.toml."""

import re
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
RULES = tomllib.loads((HERE / "rules.toml").read_text())
C_EXT = {".c"}
CPP_EXT = {".cpp", ".cc", ".cxx"}
HEADER_EXT = {".h", ".hh", ".hpp", ".hxx"}
TAG = re.compile(r"(?://|/\*)[^\n]*@esw\b([^\n]*)")
# main's signature says nothing about what a program does
MAIN = re.compile(r"\bint\s+main\s*\([^)]*\)")
TOKEN = re.compile(r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])+'""", re.S)


def files(program, extensions):
    return sorted(p for p in program.rglob("*") if p.is_file() and p.suffix in extensions)


def sources(program):
    return files(program, C_EXT | CPP_EXT)


KNOWN_TRIGGERS = RULES["trigger"].keys() | RULES.get("raw", {}).keys()
TAG_ONLY = set(RULES.get("tag_only", []))  # triggers only a tag can switch on
TYPE_STRIP = re.compile(RULES["unsigned_types"]) if RULES.get("unsigned_types") else None
TYPE_STRIPPED_TRIGGERS = set(RULES.get("type_stripped", []))


def tags_of(text):
    """The words of every @esw line."""
    return {tag for found in TAG.findall(text) for tag in found.replace("*/", " ").split()}


def unconfirmed_tags(text):
    """Tags the regexes do not agree with: wrong, unless the code hides what they look for."""
    found, _ = scan(TAG.sub("", text))
    return {t for t in tags_of(text) if t in KNOWN_TRIGGERS and t not in found and t not in TAG_ONLY}


def scan(text):
    """(triggers that match, unknown @esw tags) for one program's source text."""
    known = KNOWN_TRIGGERS
    tags = tags_of(text)

    def blank(match, literals):
        token = match[0]
        if token.startswith("/"):
            return " "
        return token if literals else token[0] * 2

    plain = MAIN.sub("main()", TOKEN.sub(lambda m: blank(m, False), text))
    code = plain
    if TYPE_STRIP:
        # Keep a char suffix for a signed/unsigned char cast, so argv's cast check still sees it.
        code = TYPE_STRIP.sub(lambda m: "unsignedchar" if "char" in m[0] else " ", plain)
    raw = TOKEN.sub(lambda m: blank(m, True), text)
    hit = {
        name
        for name, pattern in RULES["trigger"].items()
        if re.search(pattern, code if name in TYPE_STRIPPED_TRIGGERS else plain)
    }
    hit |= {name for name, pattern in RULES.get("raw", {}).items() if re.search(pattern, raw)}
    return hit | (tags & known), tags - known


def profile(cc, name, flags, needs, common=()):
    return {
        "name": name,
        "cc": cc,
        "flags": [*common, *flags, *needs["flags"]],
        "pkg_config": needs["pkg_config"],
    }


def inspect(program):
    """What the sources say: language, triggers and what every build needs."""
    text = "\n".join(p.read_text(errors="replace") for p in files(program, C_EXT | CPP_EXT | HEADER_EXT))
    hit, unknown = scan(text)
    needs = {"flags": [], "pkg_config": []}
    code = TOKEN.sub(lambda m: " " if m[0].startswith("/") else m[0], text)
    for need in RULES["needs"]:
        if re.search(need["uses"], code):
            needs["flags"] += need.get("flags", [])
            needs["pkg_config"] += need.get("pkg_config", [])
    cpp = any(s.suffix in CPP_EXT for s in sources(program))
    return {"cpp": cpp, "triggers": hit, "unknown_tags": unknown, "unconfirmed_tags": unconfirmed_tags(text), "needs": needs}


def builds(info, every=False):
    """A program's builds, the most basic first: duplicates of those are dropped.

    every=True ignores the triggers and adds the optional add-ons, but still
    leaves out what cannot compile.
    """
    hit, needs = info["triggers"], info["needs"]
    ruled_out_by = hit | set(needs["pkg_config"])

    def applies(addon, cc):
        if addon.get("cc", cc) != cc or (addon.get("cpp") and not info["cpp"]):
            return False
        unless = addon.get("unless", [])
        if ruled_out_by.intersection([unless] if isinstance(unless, str) else unless):
            return False
        if every:
            return True
        when = addon.get("when")
        wanted = [when] if isinstance(when, str) else when
        return not addon.get("optional") and (not wanted or bool(hit.intersection(wanted)))

    found = [profile(cc, f"{cc}-{level}", [f"-{level}"], needs) for cc, levels in RULES["base"].items() for level in levels]
    for cc in RULES["base"]:
        combined, only_combined = [], False
        for addon in RULES["addon"]:
            if not applies(addon, cc):
                continue
            level = addon.get("level", "O2")
            flags = addon.get("flags", [])
            name = f"{cc}-{level}" if "level" in addon else f"{cc}-{level}-{addon['name']}"
            if every or addon.get("alone", True) in (True, cc):
                found.append(profile(cc, name, [f"-{level}", *flags], needs))
            else:
                only_combined = True
            if addon.get("combine") and not (every and addon.get("optional")):
                combined += flags
        if len(combined) > 1 or only_combined:
            found.append(profile(cc, f"{cc}-O2-all", ["-O2", *combined], needs))
    return found


def plan(program, every=False):
    """(builds, info) for the program in this directory."""
    info = inspect(program)
    if fixed := RULES.get("fixed", {}).get(program.name):
        none = {"flags": [], "pkg_config": []}
        return [profile(b["cc"], b["name"], b["flags"], none, fixed["common"]) for b in fixed["builds"]], info
    return builds(info, every), info


def known():
    """Every build name that can be asked for."""
    info = {"cpp": True, "triggers": set(), "needs": {"flags": [], "pkg_config": []}}
    names = {b["name"] for b in builds(info, every=True)}
    return names | {b["name"] for fixed in RULES.get("fixed", {}).values() for b in fixed["builds"]}
