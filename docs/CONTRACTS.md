# C extension boundary contracts

Every `ext/gsl_native` entry point must hold the invariants below. Each
section names the check that currently enforces the invariant, then one
merged change that made the invariant hold.

Job names below are the `name:` fields (or job ids) in
`.github/workflows/ci.yml` and `.github/workflows/cflite_pr.yml`. Fuzzer
names are the ClusterFuzzLite targets built from `fuzz/` by
`.clusterfuzzlite/build.sh`.

LeakSanitizer is not enabled in CI: the `Ruby 3.4 ASan/UBSan` jobs and
the ClusterFuzzLite targets set `detect_leaks=0`. Enabling LeakSanitizer
is planned.

The verification policy for these contracts is [ADR 0001: Contract-first verification](adr/0001-contract-first-verification.md).

## Bounded copies into fixed buffers

Every copy into a fixed buffer is bounded and raises on overflow.

Enforced by:

- Regression tests under `test/`. `test/gsl/string_input_test.rb` checks
  that an overlong type name or file name raises `ArgumentError` through
  `rb_gsl_copy_cstr`. `test/gsl/filescan_na_test.rb` checks the 256-byte
  token buffer; those tests omit unless NArray is compiled in, and the
  CI jobs in `ci.yml` do not set `NARRAY=1`.
- The `Ruby 3.4 ASan/UBSan` job and the
  `Ruby 3.4 ASan/UBSan with stack checks` job, which fail on a buffer
  overflow in a path the suite exercises.
- ClusterFuzzLite `io_fuzzer`, built with the address sanitizer. It
  calls `Vector.filescan`, which copies the file name with
  `RB_GSL_COPY_CSTR`. It does not call `filescan_na`.

Example: [#56](https://github.com/cardmagic/ruby-gsl-reborn/pull/56)
bounded the token copy in `str_scan_double` and `str_scan_int` to a
256-byte stack buffer and raises `ArgumentError` when a token would not
fit.

## Resource release on `rb_raise`

Any resource acquired before a call that can `rb_raise` (`FILE*`,
`malloc` / `ruby_xmalloc` buffers, `gsl_*_alloc` objects) is released
through `rb_ensure`.

Enforced by:

- Regression tests under `test/`. `test/gsl/file_close_on_error_test.rb`
  repeats failing file I/O and checks that the open descriptor count
  does not grow. `test/gsl/filescan_na_test.rb` does the same for the
  NArray filescan error path, and omits unless NArray is compiled in.
- ClusterFuzzLite `io_fuzzer`, which drives the file parsers under the
  address sanitizer.
- ClusterFuzzLite `typed_io_fuzzer`, built from `fuzz/typed_io_fuzzer.c`
  ([#60](https://github.com/cardmagic/ruby-gsl-reborn/pull/60)). It
  calls `SpMatrix.fscanf`, `fread`, `fprintf` and `fwrite` on COO, CCS
  and CRS storage, and `fscanf` / `fread` on `Matrix::Int`,
  `Matrix::Complex`, `Vector::Complex`, `Block::Int` and `Block::Byte`.
  That is path coverage under the address sanitizer. The harness turns
  the GSL error handler off, `gsl_fuzz_reset` closes leftover
  `/tmp/gsl_fuzz_*` descriptors, and the target sets `detect_leaks=0`,
  so it does not check that a raise released the `FILE*`. The
  descriptor-count tests above do that check.
- The `Ruby 3.4 ASan/UBSan` jobs catch use-after-free and similar
  sanitizer errors on those paths. They do not run LeakSanitizer.

Example: [#57](https://github.com/cardmagic/ruby-gsl-reborn/pull/57)
moved `FILE*` and column-pointer release in `GSL::Vector.filescan_na` to
`rb_ensure`. [#59](https://github.com/cardmagic/ruby-gsl-reborn/pull/59)
did the same for `FILE*` handles opened by the Vector, Matrix, Block,
and Histogram `fscanf` / `fread` / `fwrite` / `fprintf` family.

## Size, index, stride, and header checks

Sizes, indices, strides, array lengths and file-header sizes are checked
against the GSL object or a documented cap before any `gsl_*` call or
allocation.

Enforced by:

- Regression tests under `test/`. `test/gsl/hardening_test.rb` and
  `test/gsl/argument_checks_test.rb` cover sizes, indices, and strides.
  `test/gsl/spmatrix_test.rb` covers `SpMatrix.fscanf` header sizes and
  the 256 MiB allocation cap.
- ClusterFuzzLite `numeric_fuzzer`, which calls allocation, element
  access, and subvector views with sizes, indices, and strides taken
  from the input.
- ClusterFuzzLite `linalg_fuzzer`, built from `fuzz/linalg_fuzzer.c`.
  It caps the matrix, vector, permutation, and combination dimensions
  it builds at 8 and drives the LU, QR, SV, and Cholesky decompositions
  and solves, plus permutation and combination operations, with indices
  taken from the input.
- ClusterFuzzLite `typed_io_fuzzer`, built from `fuzz/typed_io_fuzzer.c`
  ([#60](https://github.com/cardmagic/ruby-gsl-reborn/pull/60)). It
  passes the fuzz input to `SpMatrix.fscanf` and `SpMatrix.fread`, and
  to `fscanf` / `fread` on `Matrix::Int`, `Matrix::Complex`,
  `Vector::Complex`, `Block::Int` and `Block::Byte`. The harness caps
  the matrix shapes it allocates; header sizes in the input file still
  go through `SpMatrix.fscanf`.
- ClusterFuzzLite `fft_interp_fuzzer`, built from
  `fuzz/fft_interp_fuzzer.c`. It caps FFT lengths, interpolation point
  counts, and 2-D grid sizes at small bounds and drives the complex,
  real, and half-complex FFT transforms and the FFT wavetable and
  workspace allocators with fuzz-chosen lengths and strided views,
  plus 1-D interpolation and spline alloc/init/eval/find paths and
  2-D interpolation and spline alloc/init/eval paths with fuzz-chosen
  sizes, array lengths, and query points, including the 2-D eval size
  mismatch checks.
- The `Ruby 3.4 ASan/UBSan` jobs, which fail if an unchecked size still
  produces an out-of-bounds access in a path the suite exercises.

Example: [#63](https://github.com/cardmagic/ruby-gsl-reborn/pull/63)
validates `SpMatrix.fscanf` text header sizes before GSL allocates.
[#65](https://github.com/cardmagic/ruby-gsl-reborn/pull/65) rejects a
header whose estimated allocation exceeds 256 MiB, still before the
`gsl_spmatrix_fscanf` call.

## Unchanged `require "gsl"` and GSL module API

`require "gsl"` and the GSL module API stay unchanged.

Enforced by:

- The `test` jobs in `ci.yml` (Ruby 3.2, 3.3, and 3.4 on Ubuntu, and
  Ruby 3.4 on macOS), plus `test-with-coverage` and `GSL 2.9`. The
  suite loads the library with `require 'gsl'` in `test/test_helper.rb`
  and calls the `GSL` module. `test/gsl/runtime_warnings_test.rb` also
  runs `require "gsl"` in a subprocess.
- The `Ruby 3.4 ASan/UBSan` jobs run the same suite.

There is no separate API-snapshot job. A renamed require path or a
removed `GSL` method fails the suite when a test still uses the old
name.

Example: [#55](https://github.com/cardmagic/ruby-gsl-reborn/pull/55),
[#56](https://github.com/cardmagic/ruby-gsl-reborn/pull/56),
[#57](https://github.com/cardmagic/ruby-gsl-reborn/pull/57),
[#59](https://github.com/cardmagic/ruby-gsl-reborn/pull/59),
[#63](https://github.com/cardmagic/ruby-gsl-reborn/pull/63), and
[#65](https://github.com/cardmagic/ruby-gsl-reborn/pull/65) changed C
sources and tests only. None of them changed `require "gsl"`,
`lib/gsl.rb`, or the `GSL` module API.
