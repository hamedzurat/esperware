# Task: check the `@esw` tag lines of C/C++ programs

Each directory in `artifacts/codes/` is one program. Which compiler builds it gets is decided from its source, in this order:

1. **Regexes** in `rules.toml` read all `.c`, `.cpp` and header files and find almost everything on their own: loops, `switch`, signed integers, arrays, libc and other external calls, fortifiable calls, padded structs, `float`, `enum`, bit tricks, intrinsics and so on.
2. **Tags** add what a regex cannot see. A tag the source does not support adds builds that change nothing, so a wrong tag is worse than a missing one.

**The default is no tag line.** Most programs need none. Add a line only for the cases below, and only after reading the code that justifies it.

## The line

```c
// @esw byvalue
```

- One line at the very top of the file that contains `main`. If no file has `main`, use the first `.c` or `.cpp`.
- Words are separated by spaces. Use only the words in the tables below. Any other word is ignored and reported as a mistake.
- If the program already has an `@esw` line, correct it instead of adding another. Delete the line when no tag is left.
- Read **all** `.c`, `.cpp` and header files of the program. The tags describe the whole program.

## When a tag is right

| Tag | Add it only when | Why the regex cannot see it |
| --- | --- | --- |
| `byvalue` | a C++ class or struct is **returned by value** | it needs the types, not the text |
| `switch_const` | a `switch`, or a dense chain of `if` comparisons on one value, maps several values to compile-time constants: at least three different non-default constant results, case values close together (their range is at most 8× the number of labels), and every arm only returns a constant or assigns a constant to the same variable (the default does the same) | a regex cannot count cases, compare their range, or check that every arm maps to a constant |
| `virtual` | a class has virtual functions only through a base class from a library header, such as `: public std::exception`, and no source file contains the word `virtual` | the keyword is not in the program |
| any other tag below | the construct exists but is produced by a macro defined **outside** the program's folder (a library header) | the text is not in the program |

Everything else in the next table is found by the regex from the text. **Do not add those tags to be safe, to describe the program, or to match the table.** The check below reports a tag the regex does not find, and the answer is to delete it.

## What each trigger means

The regex counts exactly this. Tag a hidden case only if it means the same thing.

| Tag | Counts | Does **not** count |
| --- | --- | --- |
| `loop` | `for`, `while`, `do` | recursion |
| `switch` | `switch (...)` | `if`/`else` chains |
| `signed` | `int`, `long`, `short`, `int8_t`..`int64_t`, `ssize_t`, `ptrdiff_t`, `intptr_t`, `intmax_t` outside a cast or `sizeof` | `unsigned` or `signed char`, `(int)x` casts, `long double`, `int main(...)` |
| `array` | an array or buffer the program indexes (`a[i]`), `alloca`, `strcpy`, `strcat` | `argv[i]` |
| `libc` | `memcpy`/`memmove`/`memset`/`memcmp`/`memchr`, the listed standard `str*` functions (such as `strlen`, `strcmp`, `strcpy`, `strcat`, `strchr`, `strstr`, `strtok`, `strtol`, `strtod`), the `printf` family, `puts`/`fputs`, `putc`/`fputc`, `putchar`, `fwrite`, `perror`, `malloc`/`calloc`/`realloc`/`free` | math, pthread, GLib, your own `str...` functions, `g_free`/`g_strdup` |
| `external` | a call to a standard C/POSIX, math, printf/string/memory/allocation, ctype, file or process function listed in `rules.toml`, or to `pthread_*`, `g_*`, `std::*` | local functions, functions that only look like library names, `memcpy`/`memset`/`memmove`/`mempcpy` whose first argument is `&name` (a bit-cast or zeroing) |
| `fortify` | a call to the `printf` family (`printf`, `fprintf`, `sprintf`, `snprintf`, `dprintf`, `asprintf` and their `v`/`w` forms), `strcpy`/`strcat`/`strncpy`/`strncat`/`stpcpy`/`stpncpy`, `wcs*`/`wmem*`, `gets`/`fgets`/`fread`/`read`/`getcwd`/`realpath`/`readlink`/`syslog` | `memcpy`/`memset`/`memmove`/`mempcpy` whose first argument is `&name`, and other libc calls |
| `assert` | `assert(...)` | `static_assert` |
| `float` | `float`, `double`, `<math.h>`, `<cmath>` | float literals alone |
| `char` | plain `char`, and `argv[i][j]` read without a cast to unsigned or a `==`/`!=` test | `unsigned char`, `signed char`, `uint8_t` |
| `enum` | `enum` | |
| `struct` | `struct`, `class` | |
| `packed_struct` | a `struct` or `class` definition whose fields mix 8-bit (`char`, `bool`), 16-bit (`short`), 32-bit (`int`, `float`, `unsigned`) and 64-bit (`long`, `double`, `size_t`, pointers) size classes | same-size fields (`int` and `int`, `double` and `double`), function definitions that return a struct, strings and comments |
| `bits` | `__builtin_popcount`/`clz`/`ctz`, `x & (x - 1)`, `x & -x` on the same variable | masks like `i & (N - 1)`, shifts, SWAR constants |
| `wchar` | `wchar_t`, `L"..."`, `L'.'` | |
| `thread_local` | `thread_local`, `_Thread_local`, `__thread` | |
| `static_local` | a `static` variable **inside a function body** | a `static` function or global |
| `virtual` | the keyword `virtual` | |

There is no `static`, `exceptions`, `intrinsics` or `floating` tag: the regex finds them.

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
python3 -B test_plan.py
```

`--plan` compiles nothing. Its `triggers` line shows what the regexes and your tags found together. It must print neither warning:

- `unknown @esw tags`: you used a word that is not in the tables. Fix the spelling.
- `@esw tags the source does not show`: the regex does not find that tag in the code. Delete it, unless it is a case from "When a tag is right". Then keep it and say why in the report.

`test_plan.py` must pass.

## If a rule looks wrong

If the `triggers` line misses something the code clearly does, or shows something it does not, **do not work around it with a tag**. List the program and the line of code in the report so the rule can be fixed.

## New programs, intrinsics or headers

When generating a new program later, check its `needs` as well as its tags:

- If it uses an intrinsic, instruction set, or header that needs a compiler flag or library to compile, add a matching `[[needs]]` entry to `rules.toml` (`uses` regex, `flags` and/or `pkg_config`), document the flag in `README.md`, and add a positive/negative example to `test_plan.py`.
- Tags only switch add-on builds on; they do not add required compile flags. Do not use a tag to hide a missing `[[needs]]` rule.
- For semantic triggers only a tag can see (`byvalue`, `switch_const`), follow the criteria above and tag only real matches. Check the new program with `just dataset --plan -p '<name>'` and keep it warning-free.

## Report

One line per program you changed: `name: tags` (or `name: no tag` when you deleted the line). Then list every tag you kept that the check reported, and every program you were unsure about, with the reason.
