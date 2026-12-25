# Dataset builds

Compiles each program under `codes/` with the compiler flags its **source** calls for, to get binaries that decompile differently in Ghidra. Ghidra is not part of the build.

```sh
just image                    # once: the pinned toolchain
just dataset -p 'test-*'      # build some programs
just dataset                  # build all of them: about 13,500 builds
```

## How it works

```mermaid
flowchart LR
  A[codes/name/] --> B[triggers: regex + @esw tags]
  B --> C[base, add-on and combined builds]
  C --> D[compile + strip] --> E[drop byte-identical] --> F[build/dataset/]
```

| File | Does |
| --- | --- |
| `rules.toml` | **the rules**: base builds, triggers, add-ons, required flags |
| `plan.py` | reads the sources and picks the builds |
| `build_dataset.py` | compiles, strips, removes duplicates, writes `manifest.jsonl` |
| `dataset.py` | runs the build in the container (`q` stops it) |
| `prompt.md` | prompt for an agent that writes `@esw` tags |
| `dump.py` | exports Ghidra snapshots of built binaries |

## Which options are used when

Generated from `rules.toml`; a `// @esw <trigger>` tag switches a condition on by hand.

### Always

| Compiler | Builds |
| --- | --- |
| gcc | `-O0` `-O2` `-O3` `-Os` `-Og` |
| clang | `-O0` `-O2` `-O3` `-Os` `-Oz` |

### Added to every build of a program that needs it

| Source contains | Adds |
| --- | --- |
| `<pthread.h>` or `<threads.h>` | `-pthread` |
| `<glib...>` | GLib flags from `pkg-config` |
| `_mm_aes*` | `-maes` |
| `_mm_sha*` | `-msha` |
| `_mm_clmul*` | `-mpclmul` |
| `_mm_crc32*`, `_mm_popcnt*` | `-msse4.2` |
| `_mm_cvtph_ps`, `_mm_cvtps_ph` | `-mf16c` |
| `_mm*_gf2p8*` | `-mgfni` |
| `_mm256_*` | `-mavx2` |

### Add-ons, on top of `-O2`

"Own build" is a separate binary with that option. "In `-all`" means it goes into the one combined build per compiler. `-O1` replaces `-O2` instead of adding to it. An option with "no" in both columns is built only with `--all` or when named.

| Option | When | Compiler | Own build | In `-all` |
| --- | --- | --- | --- | --- |
| `-fno-inline` | every program | both | yes | yes |
| `-static` | every program, unless it uses GLib | both | yes | no |
| `-fno-plt` | every program | both | yes | yes |
| `-mcmodel=large` | every program | both | yes | no |
| `-O1` | every program | both | yes | no |
| `-flto` | every program | both | gcc only | no |
| `-fno-optimize-sibling-calls` | every program | both | no | no |
| `-ftracer` | every program | gcc | yes | no |
| `-fno-guess-branch-probability` | every program | gcc | yes | no |
| `-march=x86-64-v3` | has a loop | both | no | yes |
| `-march=x86-64-v4` | has a loop | both | yes | no |
| `-funroll-all-loops` | has a loop | gcc | yes | yes |
| `-fno-tree-loop-optimize` | has a loop | gcc | yes | no |
| `-fsplit-loops` `-fsplit-paths` | has a loop | gcc | no | no |
| `-floop-interchange` | has a loop | gcc | no | no |
| `-fno-unroll-loops` | has a loop | clang | yes | yes |
| `-fno-vectorize` | has a loop | clang | yes | yes |
| `-fno-jump-tables` | has a `switch` | both | clang only | yes |
| `-fno-bit-tests` | has a `switch` | gcc | no | yes |
| `-fno-tree-switch-conversion` | has a `switch` | gcc | yes | no |
| `-ftrapv` | uses `int`, `long` or `short` | both | yes | yes |
| `-fwrapv` | uses `int`, `long` or `short` | both | no | no |
| `-fsanitize=integer` | uses `int`, `long` or `short` | clang | yes | no |
| `-ffast-math` | uses `float`, `double` or `<math.h>` | both | yes | yes |
| `-mfpmath=387` | uses `float`, `double` or `<math.h>` | gcc | no | no |
| `-mpopcnt` `-mlzcnt` `-mbmi` `-mbmi2` | bit counting or `x & (x - 1)` | both | yes | no |
| `-mavx` | uses `float`, `double` or `<math.h>` | both | yes | no |
| `-mgeneral-regs-only` | every program, unless it uses floating point or uses `_mm*` intrinsics | clang | no | no |
| `-fPIC` `-ftls-model=global-dynamic` | thread-local variables | both | yes | no |
| `-fno-stack-protector` | arrays, `alloca`, `strcpy`/`strcat` | both | yes | yes |
| `-D_FORTIFY_SOURCE=2` | arrays, `alloca`, `strcpy`/`strcat` | both | gcc only | yes |
| `-fconserve-stack` | arrays, `alloca`, `strcpy`/`strcat` | gcc | no | no |
| `-fno-builtin` | calls `mem*`, `str*`, `printf`, `puts` | both | yes | yes |
| `-DNDEBUG` | calls `assert` | both | yes | yes |
| `-funsigned-char` | uses `char` | both | no | yes |
| `-fshort-enums` | uses `enum` | both | no | yes |
| `-fpack-struct=1` | has a `struct` or `class` | both | yes | yes |
| `-fshort-wchar` | uses `wchar_t` or `L"..."` | gcc | no | yes |
| `-fno-devirtualize` | C++, uses `virtual` | gcc | yes | no |
| `-fno-sized-deallocation` | C++, uses `virtual` | both | yes | yes |
| `-fno-threadsafe-statics` | C++, `static` variable inside a function | both | yes | yes |
| `-fno-use-cxa-atexit` | C++, `static` variable inside a function | both | no | no |
| `-fno-elide-constructors` | C++, `// @esw byvalue` tag only | both | yes | no |
| `-fno-exceptions` | every C++ program, unless it uses `try`/`throw` | both | no | no |

### Only with `--all` or when named

| Option | Compiler |
| --- | --- |
| `-finstrument-functions` | both |
| `-fprofile-generate` | both |
| `-fprofile-arcs` | both |
| `-fsanitize=memory` | clang |
| `-fsanitize=address` | both |
| `-fsanitize=thread` | both |
| `-fsanitize=undefined` | both |
| `-fstack-protector-all` | both |
| `-fharden-conditional-branches` | gcc |
| `-fharden-control-flow-redundancy` | gcc |
| `-mindirect-branch=thunk` `-mfunction-return=thunk` | gcc |
| `-fbasic-block-sections=all` | clang |

### `test-e2e-fixture` only

The end-to-end tests need these exact builds and no others. All get `-march=x86-64` `-mtune=generic` `-fno-pie` `-no-pie` `-fno-stack-protector` `-fno-stack-clash-protection` `-U_FORTIFY_SOURCE` `-fcf-protection=none` `-ffp-contract=off`.

| Build | Options |
| --- | --- |
| `gcc-O0` | `-O0` |
| `clang-O0` | `-O0` |
| `gcc-O1-noinline` | `-O1` `-fno-inline` |
| `gcc-O3` | `-O3` |
| `clang-O3` | `-O3` |

## Commands

| Command | Does |
| --- | --- |
| `just dataset --plan` | lists each program's triggers and builds, compiles nothing |
| `just dataset -p '<glob>'` | builds only the matching programs |
| `just dataset <build>...` | builds the named ones (`gcc-O2`, `clang-O2-no-inline`), keeping the others |
| `just dataset --all` | ignores the triggers and adds the hardening builds |
| `just dataset -j 6` | runs at most 6 compilers at once |
| `just host ...` | same, with this machine's compilers, into `build/host/` |
| `just clean` | removes `build/` |
| `python3 -B test_plan.py` | checks the planning rules |

The full dataset is staged in RAM before it is saved. Expect a few GB, mostly from `-static` builds, so build in batches with `-p` if memory is short.

## Adding a program

1. Put its `.c`/`.cpp` files in `codes/<name>/`. They are linked into one binary.
2. Add a tag line for what a regex cannot see (`prompt.md`):
   ```c
   // @esw loop byvalue
   ```
3. Check with `just dataset --plan -p '<name>'`.

## Adding a flag

Add an `[[addon]]` to `rules.toml`; the keys are described there. Add it only if it changes Ghidra's decompiled C on code that matches its trigger. If it needs something new in the source, add a `[trigger]` regex and a row in `prompt.md`.

## Output

`build/dataset/<name>/<build>.unstripped.elf` (with DWARF), `<build>.stripped.elf`, and one line per build in `build/dataset/manifest.jsonl`. Unchanged builds are skipped on the next run (`cache.jsonl` next to the manifest holds the keys: compiler version, command line, every file in the program's folder); `--no-cache` rebuilds everything. Build names are `<compiler>-<level>[-<add-on>]`; `-all` is every matched add-on together.

## Evidence

The flags were chosen with gcc 16.2.1, clang 23.1.7 and Ghidra 12.1.4, comparing decompiled C function by function. A function counted as new if its control flow or calls differed, its text was under 80% similar, or it disappeared.

- Decompiling the same binary twice gave identical output (12 of 12).
- `-mavx`, `-mgeneral-regs-only` and `-fPIC -ftls-model=global-dynamic` were added after they gave new output on `test-float-kernels`, `test-thread-local` and `test-integer-registers`.
- `-ftls-model=initial-exec` and `-momit-leaf-frame-pointer` changed little or nothing, so they are left out.
- `-funsigned-char`, `-fshort-enums` and `-fshort-wchar` gave no function that other builds did not, so they are applied only in the `-all` build.
- Add-ons that added the least distinct output for their number of builds have no build of their own (`alone` in `rules.toml`); `--all` builds them.

This rests on a handful of small programs. Retest after upgrading a compiler or Ghidra.

### Known gaps

- `array`, `char` and `signed` match almost every program with a `main(int argc, char **argv)`. It costs compile time only.
- Profile-guided builds are not included: they need a test run of each program.
- Two builds that differ in bytes but look alike in Ghidra are both kept.

## What Ghidra got wrong or hid

1. **Fused multiply-add is invisible.** `-march=x86-64-v3` produced `vfmadd` instructions and `-ffp-contract=off` removed them all, with no structural difference in the decompiled C.
2. **GCC return thunks break returns.** With `-mfunction-return=thunk`, `return x` shows up as a call to another function, and the function becomes `void`.
3. **Same instructions, different C.** `-O2` with and without `-ffunction-sections -fdata-sections` gave the same instructions for one float loop, apart from addresses and padding. Ghidra printed `pfVar1 == param_1 + param_2` for one and `param_1 + 1 == param_1 + param_2` for the other.
