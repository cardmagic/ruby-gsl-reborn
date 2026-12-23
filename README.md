# ruby-gsl-reborn

## Why ruby-gsl-reborn?

**Upstream status.** The official `gsl` gem has not had a RubyGems release since April 2017 (`2.1.0.3`, about 632,000 downloads). [SciRuby/rb-gsl](https://github.com/SciRuby/rb-gsl) has not been pushed to since June 2024. Applications and gems on Ruby 3.3 and 3.4 have been stuck on that unmaintained release.

**Drop-in compatibility.** This fork keeps `require "gsl"` and the `GSL` module unchanged. Existing codebases and gems upgrade with one Gemfile line:

```ruby
gem "ruby-gsl-reborn"
```

**What you get.** Calls stay in-process, at GSL's C speed: linear algebra, sparse matrices, SVD, statistics, moving-window statistics, digital filters, FFTs, optimization, and numerical integration, with no Python sidecar. The extension uses the TypedData API and builds on Ruby 3.4.

**Compatibility.** GNU GSL 2.x, tested through GSL 2.9. The build finds libgsl with `pkg-config` when it is available and falls back to `gsl-config`. `--with-gsl-dir` and explicit `--with-gsl-version`, `--with-gsl-cflags`, and `--with-gsl-libs` overrides still apply. CI covers Ruby 3.2, 3.3, and 3.4, a GSL 2.9 build from source, and Ruby 3.4 jobs that compile with `GSL_SANITIZE=1` and run the suite with address and undefined-behavior checks, one of them with stack checks on.

Permission is granted to copy, distribute and/or modify this document under
the terms of the GNU Free Documentation License.

`ruby-gsl-reborn` is a maintained drop-in fork of [SciRuby/rb-gsl](https://github.com/SciRuby/rb-gsl).
It is a Ruby interface to the [GNU Scientific Library](https://www.gnu.org/software/gsl/)
(GSL), for numerical computing with [Ruby](https://www.ruby-lang.org/).

The fork includes the TypedData API migration, builds on Ruby 3.4, and is tested with GNU GSL 2.x through 2.9.
The require path, library layout, and module name are unchanged from rb-gsl:
install this gem, then `require "gsl"` and use `GSL` exactly as before.

## Installation

The GSL library must be installed before this gem can compile its C extension.

Debian/Ubuntu:

```sh
sudo apt-get install libgsl-dev
```

Fedora/SUSE: `gsl-devel`

Gentoo: `sci-libs/gsl`

macOS:

```sh
brew install gsl
```

If you built GSL from source, make sure the linker can see it, for example
`export LD_LIBRARY_PATH=/usr/local/lib`.

Add the gem to your Gemfile:

```ruby
gem "ruby-gsl-reborn"
```

Or install it directly:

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

Upstream notes on NMatrix-compatible methods are in the [SciRuby/rb-gsl docs](https://sciruby.github.com/rb-gsl).

## Reference

The Ruby/GSL reference manual follows and borrows large parts of the GSL reference manual.
See the files under `rdoc/`.

## Examples

See scripts in the `examples/` and `test/` directories.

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
