#!/usr/bin/env python3
"""Checks of the trigger scan and the planning rules: python3 -B test_plan.py"""

import unittest

import plan


def hits(text):
    return plan.scan(text)[0]


def names(cpp=False, triggers=(), pkg_config=(), **kwargs):
    info = {"cpp": cpp, "triggers": set(triggers), "needs": {"flags": [], "pkg_config": list(pkg_config)}}
    return [b["name"] for b in plan.builds(info, **kwargs)]


class Scan(unittest.TestCase):
    def test_comments_and_strings_do_not_trigger(self):
        self.assertNotIn("switch", hits('// switch (x)\n/* switch (y) */\nchar *s = "switch (z)";'))

    def test_wchar_is_found_in_literals(self):
        self.assertIn("wchar", hits('x = L"hi";'))

    def test_static_local_is_not_a_static_function(self):
        self.assertIn("static_local", hits("void f(void) {\n  if (1) {}\n  static int n;\n}"))
        self.assertNotIn("static_local", hits("static int f(void) {\n  return 1;\n}"))

    def test_main_signature_does_not_trigger(self):
        self.assertEqual(hits("int main(int argc, char **argv) {}"), set())

    def test_tags_add_triggers_and_report_unknown_ones(self):
        found, unknown = plan.scan("/* @esw byvalue lop */\nint x;")
        self.assertIn("byvalue", found)
        self.assertEqual(unknown, {"lop"})


class Builds(unittest.TestCase):
    def test_triggers_choose_addons(self):
        self.assertNotIn("clang-O2-no-jump-tables", names())
        self.assertIn("clang-O2-no-jump-tables", names(triggers=["switch"]))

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
        self.assertIn("floating", hits("x = y * 1.5;"))
        self.assertNotIn("floating", hits('puts("v1.5"); a[1] = s.x;'))
        self.assertNotIn("gcc-O2-general-regs", names(triggers=["floating"]))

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


if __name__ == "__main__":
    unittest.main()
