# Agent instructions

This file provides guidance to coding agents when working with code in this repository. Keep `AGENTS.md` and `CLAUDE.md` identical.

## What this is

`ruby-gsl-reborn` is a drop-in fork of SciRuby/rb-gsl, a Ruby C extension for the GNU Scientific Library (GSL). Only the gem name differs from upstream. Keep `require "gsl"`, `lib/gsl.rb`, the `lib/` layout, and the `GSL` module unchanged.

## Coding rules

1. **Think before coding.** Surface assumptions and simpler options before writing code.
2. **Simplicity first.** Minimum code that solves the task. No speculative features.
3. **Surgical changes.** Every changed line traces to the task. No drive-by refactors.
4. **Goal-driven execution.** Plan as `[Step] -> verify: [check]`. Write a reproducing test first.

## Multi-agent harness

5. **One writer per file area.** Each task states a BOUNDARY.
6. **Five-field contract.** Every task and bead uses TASK, OUTPUT, TOOLS, BOUNDARY, DONE WHEN.
7. **Evidence-gated done.** Test or command output is required to call something done.
8. **Failures become harness rules.** When an agent mistake recurs, add a rule to `AGENTS.md` and `CLAUDE.md` via a pull request.

## Commands

Install GSL first: `brew install gsl` or `sudo apt-get install libgsl-dev`. The gemspec requires Bundler 2. Bundler 4 does not resolve the bundle.

```sh
bundle install
bundle exec rake compile
bundle exec rake test
bundle exec rake test TEST=test/gsl/vector_test.rb
bundle exec rake test TEST=test/gsl/vector_test.rb TESTOPTS="--name=test_addsub"
COVERAGE=1 bundle exec rake test
./scripts/gcov_coverage.sh
bundle exec rake build
GSL_SANITIZE=1 bundle exec rake compile
```

- `rake test` does not compile. Run `rake compile` after each change to C code.
- Run `rake clobber` before you compile with a different GSL version or different environment flags.
- `COVERAGE=1` measures Ruby code. `scripts/gcov_coverage.sh` measures C code and needs `lcov`.
- The build prints many compiler and Ruby warnings. Add `2>/dev/null` to see only the test result.
- `NARRAY=1` or `NMATRIX=1` enables the optional array library at install, compile, and test time. Do not set both.
- `NMATRIX=1` also adds `test/gsl/nmatrix_tests/` to the test run.
- `test.sh` runs the suite three times: with no array library, with NMatrix, and with NArray.
- Sanitizers are opt-in in `ext/gsl_native/extconf.rb`. `GSL_SANITIZE=1 bundle exec rake compile` adds address and undefined-behavior checks. Rakefile has no sanitize task. On Linux, preload libasan before the suite, as the `sanitize` and `sanitize-stack` jobs in `.github/workflows/ci.yml` do. A plain `bundle exec rake test` loads the sanitizer runtime too late and can stop before tests run.

```sh
LIBASAN=$(gcc -print-file-name=libasan.so)
LD_PRELOAD="$LIBASAN" \
  ASAN_OPTIONS=detect_leaks=0:use_sigaltstack=0:detect_stack_use_after_return=0 \
  UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
  bundle exec rake test
```

- Stack checks stay off unless `GSL_SANITIZE_STACK=1`, and only for a Ruby built with `--with-setjmp-type=_setjmp`. That job uses the same preload and options.
- The build must stay clean with `-DGSL_DISABLE_DEPRECATED`. Pass `CPPFLAGS="-DGSL_DISABLE_DEPRECATED"`.

## Architecture

Almost all behavior is in C, in `ext/gsl_native/`. Each GSL area has one `.c` file and one `Init_gsl_*` function.

- `Init_gsl_native` in `gsl.c` calls each `Init_gsl_*` function. The order matters, because a subclass needs its parent class first. For example, `Poly` needs `Vector`.
- The Ruby code in `lib/gsl/` is small. `oper.rb` patches `Integer` and `Float` so that `2 * vector` works. `interp2d_fix.rb` tests at load time whether GSL swaps the x and y values, and corrects for it.
- `error.c` converts GSL errors to Ruby exceptions with `rb_raise`. A GSL call can therefore exit a C function early and skip its cleanup code.

### Type templates

`*_source.h` files hold code that is compiled once for each element type. `vector.c`, `matrix.c`, `block.c`, `poly.c`, and `tensor.c` define `BASE_DOUBLE` or `BASE_INT`, then include `templates_on.h`, the source file, and `templates_off.h`.

- In these files, use `FUNCTION(a,b)`, `GSL_TYPE(x)`, `BASE`, and the `*_DATA_TYPE` macros. Do not write `gsl_vector` directly.
- A change in a `*_source.h` file applies to both the double type and the integer type. Test both.
- Type-specific code is in `vector_double.c`, `vector_int.c`, and their matrix equivalents. Complex types do not use the templates. See `vector_complex.c` and `matrix_complex.c`.

### TypedData and memory ownership

All wrapped structs use the TypedData API. `rb_gsl_types.c` defines each `rb_data_type_t`, and `include/rb_gsl_types.h` declares it. The type that you select controls what the garbage collector frees. A wrong type causes a double free or a leak.

- Owned objects use the plain type, for example `gsl_vector_data_type`. Its `dfree` calls the GSL free function.
- Views use a `*_view_data_type`. Its `dfree` frees only the view struct, not the data.
- Pointers into memory that a different object owns use a `*_borrowed_data_type`. The garbage collector does not free them.
- Stack-allocated structs, and vectors that a GSL workspace owns, use a `*_tmp_data_type`. The garbage collector does not free them.

Use the accessor macros in `include/rb_gsl_common.h`, such as `Data_Get_Vector` and `Data_Get_Matrix`, to read arguments. They check the class, unwrap views, and convert NArray objects.

### C-extension rules

- Use TypedData. `dmark` marks every Ruby `VALUE` held from C, including callbacks and the parent of a view. `dfree` frees only the memory this object owns.
- Use `RB_GC_GUARD` for a `VALUE` whose C pointer is used after further allocation.
- Validate a size or index once: a single `to_int` conversion, then a bounds check.
- Guard a newer GSL API with a `GSL_2_x_LATER` macro. `extconf.rb` defines `GSL_2_0_LATER`, `GSL_2_1_LATER`, and the later 2.x names from the linked GSL version. Guard one function or header with `HAVE_*`.
- The build must stay clean with `-DGSL_DISABLE_DEPRECATED`.
- Keep `require "gsl"`, `lib/gsl.rb`, and the `GSL` module unchanged. This gem is a drop-in for rb-gsl.
- C extension boundary contracts are listed in [docs/CONTRACTS.md](docs/CONTRACTS.md).
- Contract-first verification is recorded in [ADR 0001](docs/adr/0001-contract-first-verification.md).

### Build configuration

`extconf.rb` detects GSL features and writes `gsl_config.h`, which git ignores. Guard code that needs a GSL feature with one of these macros:

- `GSL_2_x_LATER` for a GSL version (`GSL_2_0_LATER` through `GSL_2_9_LATER`, plus the 1.x names `extconf.rb` defines).
- `HAVE_*` for one function or header, from a `have_func` or `gsl_have_header` call.

C code must compile with GCC 15, which uses C23 by default. Give each prototype an explicit parameter list, because `void fn();` declares a function with no arguments in C23.

## Tests

Tests use `test-unit`. Subclass `GSL::TestCase` from `test/test_helper.rb`, which supplies `assert_rel`, `assert_abs`, `assert_factor`, and `assert_tol` for numeric comparison.

Numeric results change between GSL versions and platforms. CI uses the GSL package from Ubuntu and from Homebrew, and these versions differ. When GSL corrects a reference value, select the expected value by the linked GSL version. See `gsl29` in `test/gsl/sf_test.rb`.

## Merge policy

A pull request merges only when all CI checks are green and the Greptile review is 5/5 on the head SHA. It may then be auto-merged. Use `gh pr merge --admin` only to clear the self-approval `REVIEW_REQUIRED` block, never to bypass failing or pending CI or a Greptile score below 5/5. No force-pushes.

Gem publishes, version tags, releases, and external posts require Lucas's explicit approval. Never push to or comment on upstream SciRuby/rb-gsl.

## Release

1. Change the version in `lib/gsl/version.rb` and add an entry to `CHANGELOG.md`.
2. Merge to `main`.
3. Push a `v*` tag that matches the version.

Publishing the gem or pushing that tag still requires Lucas's explicit approval. `.github/workflows/release.yml` then publishes the gem with RubyGems Trusted Publishing. There is no API key. The trusted publisher on RubyGems names this workflow file, so do not rename it.
