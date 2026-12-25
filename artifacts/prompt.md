# Task: add `@esw` tags to C/C++ programs

Each directory in `artifacts/codes/` is one program. Its tags decide which compiler builds it gets. Add one tag line to each program you are given.

**Programs to tag:** <!-- fill in, for example: codes/basic-a* -->

## The line

```c
// @esw loop switch byvalue
```

- Read **all** `.c`, `.cpp` and header files of the program. The tags describe the whole program.
- Put exactly one line at the very top of the file that contains `main`. If no file has `main`, use the first `.c` or `.cpp`.
- If the program already has an `@esw` line, correct it instead of adding another.

## Tags

Use only these words. Any other word is ignored and reported as a mistake.

| Tag | Add it when the program has |
| --- | --- |
| `loop` | any loop, including recursion, loops hidden in macros or templates, and STL algorithms |
| `switch` | a `switch`, also one hidden in a macro |
| `signed` | arithmetic on signed integers (a plain comparison or cast does not count) |
| `array` | arrays or buffers it indexes or copies into |
| `libc` | calls to C library memory, string or print functions (not pthread or GLib) |
| `assert` | `assert`, or a macro that wraps it |
| `float` | `float`, `double`, `long double` or `<math.h>` |
| `virtual` | virtual classes, including ones inherited from a library header |
| `static_local` | a `static` variable **inside a function body** (not a `static` function or global) |
| `char` | plain `char` values it compares or does arithmetic on |
| `enum` | enums |
| `struct` | structs or classes |
| `wchar` | `wchar_t` or `L"..."` |
| `bits` | bit counting (popcount, leading or trailing zeros) or tricks like `x & (x - 1)` |
| `thread_local` | per-thread variables (`thread_local`, `_Thread_local`, `__thread`), also behind a macro |
| `byvalue` | a class or struct **returned by value** (C++) |

There is no `static` tag.

## Rules

- Decide by reading the code. Do not generate tags with a regex or a script that guesses from keywords.
- Add a tag only if you can point to the line of code that justifies it.
- Change nothing else: no reformatting, no fixes, no other comments. The diff is one line per program.
- Skip `codes/test-e2e-fixture`. Its builds are fixed.
- Do not commit.

## Check your work

From `artifacts/`:

```sh
just dataset --plan -p '<program or glob>'
```

It compiles nothing. It must print no `unknown @esw tags` warning, and each program's `triggers` line must include your tags.

## Report

One line per program: `name: tags`. List any program you were unsure about and why.
