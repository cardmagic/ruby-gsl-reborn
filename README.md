# ruby-gsl-reborn

[![CI](https://img.shields.io/github/actions/workflow/status/cardmagic/ruby-gsl-reborn/ci.yml?branch=main&label=CI)](https://github.com/cardmagic/ruby-gsl-reborn/actions/workflows/ci.yml) [![Gem Version](https://img.shields.io/gem/v/ruby-gsl-reborn)](https://rubygems.org/gems/ruby-gsl-reborn) [![Gem Downloads](https://img.shields.io/gem/dt/ruby-gsl-reborn)](https://rubygems.org/gems/ruby-gsl-reborn) [![License](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Frubygems.org%2Fapi%2Fv1%2Fgems%2Fruby-gsl-reborn.json&query=%24.licenses%5B0%5D&label=license)](https://github.com/cardmagic/ruby-gsl-reborn/blob/main/COPYING)

You typed `gem install gsl` on a modern Ruby, and the build died:

```text
./include/rb_gsl_common.h:29:1: error: unknown type name 'EXTERN'
EXTERN ID rb_gsl_id_beg, rb_gsl_id_end, rb_gsl_id_excl, rb_gsl_id_to_a;
```

That is the stale `gsl` gem: its last RubyGems release was `2.1.0.3` in
April 2017, and [SciRuby/rb-gsl](https://github.com/SciRuby/rb-gsl) has not
been pushed to since June 2024. It supports GNU GSL only through 2.1, and
its sources do not build with current Ruby toolchains.

`ruby-gsl-reborn` is the maintained drop-in fork: a Ruby interface to the
[GNU Scientific Library](https://www.gnu.org/software/gsl/) (GSL) for
numerical computing with [Ruby](https://www.ruby-lang.org/). Install it,
keep `require "gsl"`, and your existing code runs unchanged against GNU GSL
2.x (tested through 2.9) on Ruby 3.2–3.4. Only the gem name changes.

## Errors from the stale `gsl` gem, and their fixes

Every error below is quoted from a reproduction or a cited upstream report.
The fix for all of them is the same one Gemfile line.

| Error | Where it is reported | Fix |
| --- | --- | --- |
| `error: unknown type name 'EXTERN'` while the native extension builds (`rb_gsl_common.h:29`, `rb_gsl_array.h:39`) | Reproduced 2026-12-26 with `gem install gsl` on Ruby 3.3.6, Apple clang 21, GSL 2.9 (macOS arm64); also [SciRuby/rb-gsl#69](https://github.com/SciRuby/rb-gsl/issues/69) on Ruby 3.3 with GSL 2.7.1 | `gem "ruby-gsl-reborn", "~> 2.4"` — the fork declares those globals with standard `extern`, and the extension compiles cleanly on the same stack |
| `error: incompatible function pointer types ... [-Wincompatible-function-pointer-types]` | Clang 16 makes this warning an error by default; [SciRuby/rb-gsl#68](https://github.com/SciRuby/rb-gsl/issues/68) | Same Gemfile line |
| `error: use of undeclared identifier 'rb_cFixnum'` | Ruby 2.4 unified `Fixnum` and `Bignum` into `Integer`; [SciRuby/rb-gsl#44](https://github.com/SciRuby/rb-gsl/issues/44) | Same Gemfile line |

## Why ruby-gsl-reborn?

**Drop-in compatibility.** This fork keeps `require "gsl"` and the `GSL` module unchanged. Existing codebases and gems upgrade with one Gemfile line:

```ruby
gem "ruby-gsl-reborn", "~> 2.4"
```

**What you get.** Calls stay in-process, at GSL's C speed: linear algebra, sparse matrices, SVD, statistics, moving-window statistics, digital filters, FFTs, optimization, and numerical integration, with no Python sidecar. The extension uses the TypedData API and builds on Ruby 3.4.

**Compatibility.** GNU GSL 2.x, tested through GSL 2.9. The build finds libgsl with `pkg-config` when it is available and falls back to `gsl-config`. `--with-gsl-dir` and explicit `--with-gsl-version`, `--with-gsl-cflags`, and `--with-gsl-libs` overrides still apply. CI covers Ruby 3.2, 3.3, and 3.4, a GSL 2.9 build from source, and Ruby 3.4 jobs that compile with `GSL_SANITIZE=1` and run the suite with address and undefined-behavior checks, one of them with stack checks on.

Permission is granted to copy, distribute and/or modify this document under
the terms of the GNU Free Documentation License.

## When to use ruby-gsl-reborn

Use it when:

* You have an existing codebase or gem that does `require "gsl"` and uses the `GSL` module: switch one Gemfile line and change no code.
* You need the GSL API or specific GSL routines in-process, at C speed, with no Python sidecar.

Skip it when:

* Your needs are pure Ruby: this gem is a C extension and needs a system GSL library at install time.
* [Numo](https://github.com/ruby-numo/numo-narray) (Numo::NArray, Numo::Linalg) already covers your numerical work and you do not need the GSL API or the specific GSL routines you call.

## Quickstart

One pass from zero to a running GSL script:

1. Install the GSL library. The gem compiles its C extension against it:

   * Debian/Ubuntu: `sudo apt-get install libgsl-dev`
   * Fedora/SUSE: `gsl-devel`
   * macOS: `brew install gsl`

2. Add the gem to your Gemfile, then install:

   ```ruby
   gem "ruby-gsl-reborn", "~> 2.4"
   ```

   ```sh
   bundle install
   ```

   Or install it directly with `gem install ruby-gsl-reborn`.

3. Save the following as `demo.rb`, then run `bundle exec ruby demo.rb` if you installed through Bundler, or `ruby demo.rb` if you installed the gem directly:

   ```ruby
   require "gsl"

   puts "GNU GSL #{GSL::VERSION}, ruby-gsl-reborn #{GSL::RUBY_GSL_VERSION}"

   # Vectors: create, do arithmetic, read results.
   v = GSL::Vector[1.0, 2.0, 3.0]
   w = GSL::Vector[4.0, 5.0, 6.0]
   puts "v + w   = #{(v + w).to_a.inspect}"
   puts "norm(v) = #{v.norm}"

   # Matrices: solve a 2x2 system with an LU decomposition.
   m = GSL::Matrix.alloc([2.0, 1.0], [1.0, 3.0])
   b = GSL::Vector[3.0, 4.0]
   x = m.LU_solve(b)
   puts "x       = #{x.to_a.inspect}"
   puts "m * x   = #{(m * x.col).to_a.inspect}"

   # Special functions.
   puts "J0(1.0) = #{GSL::Sf.bessel_J0(1.0)}"
   ```

## Installation

The Quickstart above covers the system packages for Debian/Ubuntu,
Fedora/SUSE, and macOS. Gentoo: `sci-libs/gsl`.

If you built GSL from source, make sure the linker can see it, for example
`export LD_LIBRARY_PATH=/usr/local/lib`.

To install the gem directly, without a Gemfile:

```sh
gem install ruby-gsl-reborn
```

Then use the original API:

```ruby
require "gsl"

puts GSL::VERSION          # GNU Scientific Library version
puts GSL::RUBY_GSL_VERSION # gem version
```

`require "gsl"`, `lib/gsl.rb`, and the `GSL` module are the same as in SciRuby/rb-gsl.
Only the gem name changes.

Note: code that detects GSL by gem name, for example `Gem::Specification.find_all_by_name('gsl')`, does not see `ruby-gsl-reborn`. Change that check to look for `ruby-gsl-reborn`, or just `require "gsl"`.

It is recommended to install the [GNU plotutils](https://www.gnu.org/software/plotutils/plotutils.html)
package. Some of the example scripts in the `examples/` directory use the
`graph` utility included in the package to plot the results. Windows Cygwin
binaries of GNU plotutils and related packages are available
[here](http://gnuwin32.sourceforge.net/packages/plotutils.htm).

## NMatrix and NArray usage

Ruby/GSL works with [NMatrix](https://github.com/SciRuby/nmatrix) and [NArray](https://github.com/masa16/narray) for a variety of methods.

### Basic installation

To compile with NMatrix, install NMatrix first and set `NMATRIX` before installing this gem:

```sh
gem install nmatrix
export NMATRIX=1
gem install ruby-gsl-reborn
```

To compile with NArray:

```sh
gem install narray
export NARRAY=1
gem install ruby-gsl-reborn
```

Setting both `NMATRIX` and `NARRAY` leads to undefined behaviour. Only one can be used at a time.

### NMatrix basic usage

Convert an NMatrix 1D vector to `GSL::Vector`:

```ruby
require "gsl"

nm = NMatrix.new([5], [1, 2, 3, 4, 5], dtype: :float64)
#=> [1.0, 2.0, 3.0, 4.0, 5.0]
nm.to_gslv
# => GSL::Vector
# [ 1.000e+00 2.000e+00 3.000e+00 4.000e+00 5.000e+00 ]
```

Convert an integer 2D NMatrix to `GSL::Matrix::Int`:

```ruby
require "gsl"

nm = NMatrix.new([3, 3], [2] * 9, dtype: :int32)
nm.to_gslm
#=> GSL::Matrix::Int
```

Convert `GSL::Vector` to a 1D NMatrix:

```ruby
g = GSL::Vector.alloc(1, 2, 3, 4)
g.to_nm
# => [1.0, 2.0, 3.0, 4.0]
```

`to_nm` can be used on `GSL::Vector` and `GSL::Matrix` objects to convert them to NMatrix.

Upstream notes on NMatrix-compatible methods are in the [SciRuby/rb-gsl docs](https://github.com/SciRuby/rb-gsl).

## Reference

The Ruby/GSL reference manual follows and borrows large parts of the GSL reference manual.
See the files under [`rdoc/`](https://github.com/cardmagic/ruby-gsl-reborn/tree/main/rdoc).

## Examples

See scripts in the [`examples/`](https://github.com/cardmagic/ruby-gsl-reborn/tree/main/examples) and [`test/`](https://github.com/cardmagic/ruby-gsl-reborn/tree/main/test) directories.

## Related projects

* [SciRuby/rb-gsl](https://github.com/SciRuby/rb-gsl): the project this fork continues.
* [ruby-gsl](http://ruby-gsl.sourceforge.net/): an earlier Ruby binding by Arno Erpenbeck.

## Licence

Ruby/GSL is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License.
This library is distributed in the hope that it will be useful, but
WITHOUT ANY WARRANTY.

## Bug reports

Report bugs on the [issue tracker](https://github.com/cardmagic/ruby-gsl-reborn/issues).

## Testing and contributing

```sh
git clone https://github.com/cardmagic/ruby-gsl-reborn.git
cd ruby-gsl-reborn
bundle install
bundle exec rake compile
bundle exec rake test
```

Compile with address and undefined-behavior checks when you want that instrumentation:

```sh
GSL_SANITIZE=1 bundle exec rake compile
```

Stack checks are off by default, because Ruby's own `setjmp` handling confuses them. With a Ruby built using `--with-setjmp-type=_setjmp`, add `GSL_SANITIZE_STACK=1` to keep them on.

`bash test.sh` also runs the suite with and without NMatrix and NArray.

## Links

* Source code: https://github.com/cardmagic/ruby-gsl-reborn
* Bug tracker: https://github.com/cardmagic/ruby-gsl-reborn/issues
* Changelog: https://github.com/cardmagic/ruby-gsl-reborn/blob/main/CHANGELOG.md
* RubyGems: https://rubygems.org/gems/ruby-gsl-reborn
* Upstream: https://github.com/SciRuby/rb-gsl

## Authors

`ruby-gsl-reborn` is a maintained fork of SciRuby/rb-gsl. Original authors:

* Yoshiki Tsunesada
* David MacMahon
* Jens Wille

Further contributors are listed in `AUTHORS` and `THANKS`.
