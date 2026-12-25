#!/usr/bin/env python3
"""Checks of the trigger scan, the planning rules and the programs: python3 -B test_plan.py

Every [trigger] and [[needs]] rule in rules.toml needs at least one source snippet
that must match it and one that must not, below. Adding a rule without them fails.
"""

import re
import shutil
import subprocess
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import plan

HERE = Path(__file__).resolve().parent


def hits(text):
    return plan.scan(text)[0]


def names(cpp=False, triggers=(), pkg_config=(), **kwargs):
    info = {"cpp": cpp, "triggers": set(triggers), "needs": {"flags": [], "pkg_config": list(pkg_config)}}
    return [b["name"] for b in plan.builds(info, **kwargs)]


def needs_of(text):
    with tempfile.TemporaryDirectory() as directory:
        (Path(directory) / "main.c").write_text(text)
        return plan.inspect(Path(directory))["needs"]


# trigger -> (snippets that must trigger it, snippets that must not)
TRIGGERS = {
    "loop": (
        ["for (;;) {}", "while (x) {}", "do { x++; } while (x);"],
        ["int before, forward, domain;", 'puts("for while do");', "// for (;;)\nint x;"],
    ),
    "switch": (["switch (x) { default: break; }", "switch(x){}"], ["int switch_count;", "// switch (x)"]),
    "signed": (
        [
            "int x;", "long y;", "short s;", "int32_t a;", "ptrdiff_t d;", "void f(int a) {}",
            "for (int i = 0;;) {}", "signed int x;", "int const x;", "long long x;", "static const int x;",
        ],
        [
            "unsigned int x;",
            "unsigned long long y;",
            "unsigned long long int y;",
            "unsigned short int z;",
            "long unsigned int w;",
            "unsigned  int x;",
            "unsigned\nint x;",
            "const unsigned int x;",
            "unsigned const int x;",
            "long const unsigned int x;",
            "char unsigned c;",
            "uint32_t a; b = (int)a;",
            "n = sizeof(int);",
            "p = (long long)a;",
            "q = (const int *)p;",
            "r = (long int)a;",
            "long double d;",
            "const long double d;",
            "uint8_t b;",
            "int main(int argc, char **argv) {}",
        ],
    ),
    "array": (
        ["int a[4];", "m[i][j] = 0;", "alloca(8);", "strcpy(d, s);", "strcat(d, s);"],
        ["x = argv[1];", "y = argv[0][0];", "// a[0]\nint x;", "void f(void) {}"],
    ),
    "libc": (
        [
            "memcpy(a, b, n);", "memset(a, 0, n);", "strlen(s);", "strcmp(a, b);", "strtol(s, 0, 10);",
            "printf(x);", "fprintf(f, x);", "snprintf(b, n, x);", "vsnprintf(b, n, x, v);", "puts(x);",
            "putchar(c);", "malloc(8);", "calloc(1, 8);", "realloc(p, 8);", "free(p);", "std::strtoul(s, 0, 10);",
        ],
        [
            "strassen_multiply(a, b);", "stretch_contrast(a);", "string_length(s);", "g_free(p);", "g_strdup(s);",
            "free_list(p);", "my_printf(x);", "memory_copy(a, b);", "x = free;", "sqrt(x);",
        ],
    ),
    "external": (
        [
            "malloc(8);", "printf(x);", "fprintf(f, x);", "snprintf(b, n, x);", "puts(x);", "free(p);",
            "strlen(s);", "memcpy(dst, src, n);", "sqrt(x);", "fmod(x, y);", "atoi(s);", "qsort(a, n, 4, cmp);",
            "pthread_create(&t, 0, f, 0);", "g_malloc(4);", "std::strtoul(s, 0, 10);", "open(path, flags);",
        ],
        [
            "strassen_multiply(a, b);", "stretch_contrast(a);", "string_length(s);", "my_printf(x);",
            "free_list(p);", "memory_copy(a, b);", "x = free;", "sqrt_of(x);", "memcpy(&bits, &value, sizeof bits);",
            "memset(&state, 0, sizeof state);", 'char *s = "malloc(8)";', "// printf(x);",
        ],
    ),
    "fortify": (
        [
            "printf(x);", "fprintf(f, x);", "sprintf(b, x);", "snprintf(b, n, x);", "vprintf(x, ap);",
            "vsnprintf(b, n, x, ap);", "strcpy(dst, src);", "strncpy(dst, src, n);", "strcat(dst, src);",
            "memcpy(dst, src, n);", "memset(dst, 0, n);", "fgets(buf, n, f);", "wmemcpy(dst, src, n);",
        ],
        [
            "memcpy(&bits, &value, sizeof bits);", "memset(&state, 0, sizeof state);", "strlen(s);",
            "malloc(8);", "printf_like(x);", "// printf(x);", 'puts("printf(x)");',
        ],
    ),
    "packed_struct": (
        [
            "struct S { char a; int b; };", "typedef struct { short a; long b; } T;",
            "struct S { int a; void *p; };", "class C { char c; double d; };",
            "struct S { uint8_t a; uint32_t b; };", "struct S { unsigned char a; unsigned int b; };",
            "struct S { char name[4]; int count; };",
        ],
        [
            "struct S { int a; int b; };", "struct S { double a; double b; };",
            "struct S { uint32_t a; uint32_t b; };", "struct S { char a; char b; };",
            "struct S *make(void) { char c; int i; return 0; }", "// struct S { char a; int b; };",
            'puts("struct S { char a; int b; }");',
        ],
    ),
    "assert": (["assert(x);", "assert (x > 0);"], ["static_assert(x, \"\");", "int assertion;"]),
    "float": (
        ["float f;", "double d;", "#include <math.h>", "#include <cmath>", "long double l;"],
        ["int x;", "int float_value;", "// double d;", "x = 1.5;"],
    ),
    "virtual": (["virtual void f();", "virtual ~A() {}"], ["int virtualize;", "// virtual void f();"]),
    "static_local": (
        ["void f(void) {\n  static int n;\n}", "void f(void) {\n  if (1) {}\n  static int n = 3;\n}"],
        ["static int f(void) {\n  return 1;\n}", "static int counter = 0;", "static int f(int x);"],
    ),
    "char": (
        ["char c;", "const char *s;", "char **names;", "char const c;", "x = argv[0][0] + 1;", "v = (uint32_t)argv[0][0];"],
        [
            "unsigned char c;", "signed char c;", "unsigned  char c;", "unsigned\nchar c;", "char unsigned c;",
            "const unsigned char c;", "x = (unsigned char)argv[0][0];", "if (argv[0][0] == 0) {}",
            "if (argv[0][0] != 0) {}", "if (argv[0][0]) {}", "uint8_t b;", "int main(int argc, char **argv) {}",
        ],
    ),
    "enum": (["enum { A, B };", "enum class K { A };"], ["int enumerate;", "// enum x"]),
    "struct": (["struct s { int x; };", "class A {};"], ["int structure;", "// struct s"]),
    "bits": (
        [
            "x &= x - 1;", "y = x & (x - 1u);", "v &= v - 1ULL;", "n = __builtin_popcount(x);",
            "n = __builtin_clzll(x);", "n = __builtin_ctz(x);", "low = i & -i;", "x &= -x;",
        ],
        [
            "i = (i + 1) & (N - 1);", "y = x & 0xff;", "z = x >> 1;", "a & (b - 1);", "x = a & -b;",
            "h = (h + 1u) & (SIZE - 1u);", "x - 1;", "if (a && b - 1) {}",
        ],
    ),
    "exceptions": (["try { f(); } catch (...) {}", "throw 1;"], ["int retry;", "// try"]),
    "intrinsics": (
        ["_mm_add_epi32(a, b);", "__m128i v;", "x = _mm256_set1_epi8(1);", "__m512 z;"],
        ["int _mmap;", "// _mm_add_epi32"],
    ),
    "thread_local": (
        ["_Thread_local int x;", "__thread int y;", "thread_local int z;"],
        ["int thread_local_count;", "// _Thread_local int x;"],
    ),
    "floating": (
        ["x = 1.5;", "y = 2.0f;", "z = 1e5;", "w = 3E-2;", "v = .5;", "float f;", "#include <math.h>"],
        ['puts("v1.5");', "a[1] = s.x;", "x = 10;", "x = 0x1e5;", "// 1.5\nint y;"],
    ),
    "byvalue": ([], ["Foo make();", "struct S f(void);"]),  # a tag only
    "switch_const": ([], ["switch (x) { case 0: return 1; case 1: return 2; default: return 0; }"]),  # a tag only
    "wchar": (
        ["wchar_t w;", 'x = L"hi";', "y = L'a';"],
        ['puts("L");', 'puts("URL");', "int L = 3;", "// wchar_t"],
    ),
}

# [[needs]] rule -> (source that must add exactly these flags or libraries, source that must add none)
NEEDS = [
    ("#include <pthread.h>", ["-pthread"], [], "// #include <pthread.h>"),
    ("#include <threads.h>", ["-pthread"], [], 'puts("#include <threads.h>");'),
    ("#include <glib.h>", [], ["glib-2.0"], "// #include <glib.h>"),
    ("#include <glib/gstdio.h>", [], ["glib-2.0"], "int g_free;"),
    ("x = _mm_aesenc_si128(a, b);", ["-maes"], [], "int aes;"),
    ("x = _mm_sha256msg1_epu32(a, b);", ["-msha"], [], "int sha;"),
    ("x = _mm_clmulepi64_si128(a, b, 0);", ["-mpclmul"], [], "int clmul;"),
    ("x = _mm_crc32_u8(c, d);", ["-msse4.2"], [], "x = _mm_add_epi32(a, b);"),
    ("x = _mm_cmpistri(a, b, 0);", ["-msse4.2"], [], "x = _mm_add_epi32(a, b);"),
    ("x = _mm_cvtps_ph(a, 0);", ["-mf16c"], [], "x = _mm_cvtss_f32(a);"),
    ("x = _mm_gf2p8mul_epi8(a, b);", ["-mgfni"], [], "x = _mm_mul_ps(a, b);"),
    ("x = _mm256_add_epi32(a, b);", ["-mavx2"], [], "x = _mm_add_epi32(a, b);"),
    ("x = _mm_hadd_ps(a, b);", ["-msse3"], [], "x = _mm_add_ps(a, b);"),
    ("x = _mm_shuffle_epi8(a, b);", ["-mssse3"], [], "x = _mm_shuffle_epi32(a, 0);"),
    ("x = _mm_blend_epi16(a, b, 3);", ["-msse4.1"], [], "x = _mm_extract_epi16(a, 0);"),
    ("x = _mm_fmadd_ps(a, b, c);", ["-mfma"], [], "x = _mm_mul_ps(a, b);"),
    ("x = _mm512_add_epi32(a, b);", ["-mavx512f", "-mavx512bw", "-mavx512vl", "-mavx512dq", "-mavx512cd"], [], "x = _mm256_castsi256_si128(a);"),
    ("n = _popcnt32(x);", ["-mpopcnt"], [], "n = popcount(x);"),
    ("n = _lzcnt_u32(x);", ["-mlzcnt"], [], "n = lzcnt(x);"),
    ("n = _tzcnt_u32(x);", ["-mbmi"], [], "n = tzcnt(x);"),
    ("n = _pdep_u64(x, m);", ["-mbmi2"], [], "n = pdep(x, m);"),
    ("_rdrand32_step(&x);", ["-mrdrnd"], [], "rdrand(&x);"),
    ("_rdseed64_step(&x);", ["-mrdseed"], [], "rdseed(&x);"),
]


class Triggers(unittest.TestCase):
    def test_every_trigger_has_examples(self):
        self.assertEqual(set(TRIGGERS), plan.KNOWN_TRIGGERS)

    def test_triggers_match_their_examples(self):
        for name, (yes, no) in TRIGGERS.items():
            for text in yes:
                with self.subTest(trigger=name, matches=text):
                    self.assertIn(name, hits(text))
            for text in no:
                with self.subTest(trigger=name, ignores=text):
                    self.assertNotIn(name, hits(text))


class Needs(unittest.TestCase):
    def test_every_rule_has_examples(self):
        for rule in plan.RULES["needs"]:
            with self.subTest(rule=rule["uses"]):
                self.assertTrue(
                    any(f == rule.get("flags", []) and l == rule.get("pkg_config", []) for _, f, l, _ in NEEDS)
                )

    def test_needs_match_their_examples(self):
        for text, flags, libraries, nothing in NEEDS:
            with self.subTest(source=text):
                found = needs_of(text)
                self.assertTrue(set(flags) <= set(found["flags"]) and set(libraries) <= set(found["pkg_config"]))
            with self.subTest(ignores=nothing):
                found = needs_of(nothing)
                self.assertFalse(set(flags) & set(found["flags"]) or set(libraries) & set(found["pkg_config"]))


class Scan(unittest.TestCase):
    def test_comments_and_strings_do_not_trigger(self):
        self.assertNotIn("switch", hits('// switch (x)\n/* switch (y) */\nchar *s = "switch (z)";'))

    def test_main_signature_does_not_trigger(self):
        self.assertEqual(hits("int main(int argc, char **argv) {}"), set())

    def test_tags_add_triggers_and_report_unknown_ones(self):
        found, unknown = plan.scan("/* @esw byvalue lop */\nint x;")
        self.assertIn("byvalue", found)
        self.assertEqual(unknown, {"lop"})

    def test_tags_the_regexes_do_not_see_are_reported(self):
        self.assertEqual(plan.unconfirmed_tags("// @esw loop bits\nfor (;;) {}"), {"bits"})
        self.assertEqual(plan.unconfirmed_tags("// @esw byvalue\nint x;"), set())  # only a tag can say it
        self.assertEqual(plan.unconfirmed_tags("// @esw switch_const\nint x;"), set())  # only a tag can say it
        self.assertEqual(plan.unconfirmed_tags("// @esw loop signed\nfor (int i;;) {}"), set())


class Builds(unittest.TestCase):
    def test_triggers_choose_addons(self):
        self.assertNotIn("clang-O2-no-jump-tables", names())
        self.assertIn("clang-O2-no-jump-tables", names(triggers=["switch"]))
        self.assertNotIn("gcc-O2-no-switch-conversion", names(triggers=["switch"]))
        self.assertIn("gcc-O2-no-switch-conversion", names(triggers=["switch_const"]))

    def test_addon_alone_on_one_compiler_only(self):
        chosen = names(triggers=["switch"])
        self.assertNotIn("gcc-O2-no-jump-tables", chosen)
        self.assertIn("gcc-O2-no-jump-tables", names(triggers=["switch"], every=True))

    def test_cpp_and_exceptions(self):
        self.assertNotIn("gcc-O2-no-exceptions", names(every=False))
        self.assertIn("gcc-O2-no-exceptions", names(cpp=True, every=True))
        self.assertNotIn("gcc-O2-no-exceptions", names(cpp=True, triggers=["exceptions"], every=True))

    def test_no_static_glib(self):
        self.assertNotIn("gcc-O2-static", names(pkg_config=["glib-2.0"], every=True))

    def test_integer_only_builds_need_no_floating_point(self):
        self.assertNotIn("gcc-O2-general-regs", names(triggers=["floating"]))
        self.assertNotIn("clang-O2-general-regs", names(triggers=["floating"]))
        self.assertNotIn("clang-O2-general-regs", names(triggers=["intrinsics"]))

    def test_combined_only_addons(self):
        chosen = names(triggers=["enum"])
        self.assertNotIn("gcc-O2-short-enums", chosen)
        self.assertIn("gcc-O2-all", chosen)
        self.assertIn("gcc-O2-short-enums", names(every=True))

    def test_optional_only_on_request(self):
        self.assertNotIn("gcc-O2-sanitize-address", names())
        self.assertIn("gcc-O2-sanitize-address", names(every=True))

    def test_names_are_unique(self):
        everything = names(cpp=True, every=True)
        self.assertEqual(len(everything), len(set(everything)))

    def test_an_addon_is_planned_exactly_when_its_trigger_hits(self):
        """Generic check of every [[addon]]: with its trigger it is built, without it it is not."""
        everything = [t for t in plan.KNOWN_TRIGGERS]
        for addon in plan.RULES["addon"]:
            when = addon.get("when")
            if not when or addon.get("optional") or addon.get("alone", True) is False:
                continue
            wanted = [when] if isinstance(when, str) else when
            for cc in ("gcc", "clang"):
                if addon.get("cc", cc) != cc or addon.get("alone", True) not in (True, cc):
                    continue
                level = addon.get("level", "O2")
                name = f"{cc}-{level}" if "level" in addon else f"{cc}-{level}-{addon['name']}"
                with self.subTest(addon=name):
                    self.assertIn(name, names(cpp=True, triggers=wanted))
                    self.assertNotIn(name, names(cpp=True, triggers=set(everything) - set(wanted) - plan.TAG_ONLY))


class RulesFile(unittest.TestCase):
    ADDON_KEYS = {"name", "flags", "when", "cc", "cpp", "unless", "combine", "alone", "optional", "level"}

    def test_addons_are_well_formed(self):
        seen = set()
        for addon in plan.RULES["addon"]:
            with self.subTest(addon=addon["name"]):
                self.assertLessEqual(set(addon), self.ADDON_KEYS)
                self.assertNotIn(addon["name"], seen)
                seen.add(addon["name"])
                self.assertIn(addon.get("cc", "gcc"), plan.RULES["base"])
                self.assertIn(addon.get("alone", True), (True, False, "gcc", "clang"))
                self.assertTrue(addon.get("flags") or "level" in addon)
                for key in ("when", "unless"):
                    value = addon.get(key, [])
                    for trigger in [value] if isinstance(value, str) else value:
                        self.assertTrue(trigger in plan.KNOWN_TRIGGERS or trigger == "glib-2.0", trigger)

    def test_every_addon_flag_is_in_the_readme(self):
        readme = (HERE / "README.md").read_text()
        for addon in plan.RULES["addon"]:
            for flag in addon.get("flags", []):
                with self.subTest(flag=flag):
                    self.assertIn(f"`{flag}`", readme)

    def test_every_needs_flag_is_in_the_readme(self):
        readme = (HERE / "README.md").read_text()
        for rule in plan.RULES["needs"]:
            for flag in rule.get("flags", []):
                with self.subTest(flag=flag, rule=rule["uses"]):
                    self.assertIn(f"`{flag}`", readme)

    def test_every_trigger_is_documented_in_the_prompt(self):
        prompt = (HERE / "prompt.md").read_text()
        for trigger in plan.KNOWN_TRIGGERS:
            with self.subTest(trigger=trigger):
                self.assertIn(f"`{trigger}`", prompt)

    def test_every_trigger_regex_compiles(self):
        for name, pattern in plan.RULES["trigger"].items():
            with self.subTest(trigger=name):
                re.compile(pattern)
        if pattern := plan.RULES.get("unsigned_types"):
            re.compile(pattern)

    def test_tag_only_triggers_exist(self):
        self.assertLessEqual(plan.TAG_ONLY, plan.KNOWN_TRIGGERS)


@unittest.skipUnless(shutil.which("gcc") and shutil.which("clang"), "needs gcc and clang")
class Flags(unittest.TestCase):
    def test_every_flag_is_accepted_by_its_compiler(self):
        """A flag a compiler update drops or a typo would fail every build that has it."""
        info = {"cpp": True, "triggers": set(plan.KNOWN_TRIGGERS), "needs": {"flags": [], "pkg_config": []}}
        builds = plan.builds(info, every=True)
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "t.cpp"
            source.write_text("int main() { return 0; }\n")

            def check(build):
                command = [build["cc"], "-x", "c++", *build["flags"], "-c", str(source), "-o", "/dev/null"]
                return build["name"], subprocess.run(command, capture_output=True, text=True).stderr.strip()

            with ThreadPoolExecutor() as pool:
                failed = [(n, e) for n, e in pool.map(check, builds) if "unrecognized" in e or "unknown" in e or "error" in e]
        self.assertEqual(failed, [])


class Programs(unittest.TestCase):
    """The programs in codes/ and the tags written for them."""

    programs = sorted(d for d in (HERE / "codes").iterdir() if d.is_dir() and plan.sources(d)) if (HERE / "codes").exists() else []

    def test_tags_are_known_and_confirmed_by_the_source(self):
        problems = []
        for program in self.programs:
            if program.name in plan.RULES.get("fixed", {}):
                continue
            info = plan.inspect(program)
            if info["unknown_tags"]:
                problems.append((program.name, "unknown", sorted(info["unknown_tags"])))
            if info["unconfirmed_tags"]:
                problems.append((program.name, "not in the source", sorted(info["unconfirmed_tags"])))
        self.assertEqual(problems, [])

    def test_every_program_gets_the_base_builds_and_no_duplicate_names(self):
        base = sum(len(levels) for levels in plan.RULES["base"].values())
        for program in self.programs:
            if program.name in plan.RULES.get("fixed", {}):
                continue
            builds, _ = plan.plan(program)
            chosen = [b["name"] for b in builds]
            with self.subTest(program=program.name):
                self.assertEqual(len(chosen), len(set(chosen)))
                self.assertGreaterEqual(len(chosen), base)


if __name__ == "__main__":
    unittest.main()
