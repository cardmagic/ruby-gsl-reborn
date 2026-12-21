---
name: ruby-gsl-reborn
description: >
  Use for Ruby numerical and scientific computing with ruby-gsl-reborn:
  migrating from the unmaintained gem "gsl" (rb-gsl) on Ruby 3.2–3.4 and
  GSL 2.7–2.9, and for linear algebra and SVD, FFTs, cubic splines,
  special functions, numerical integration, ODEs, and statistics.
---

# ruby-gsl-reborn

`ruby-gsl-reborn` is a maintained drop-in fork of SciRuby/rb-gsl. It wraps the GNU Scientific Library in a Ruby C extension. Install the gem, `require "gsl"`, and call the `GSL` module.

The last RubyGems release of `gsl` is rb-gsl `2.1.0.3` (April 2017). This fork keeps that API and is tested on Ruby 3.2, 3.3, and 3.4 with GSL 2.x through 2.9.

## Drop-in migration from `gem 'gsl'`

In the Gemfile, replace the dependency:

```Gemfile
gem "ruby-gsl-reborn"
```

Leave every `require "gsl"` and every `GSL::` call as they are. The require path, `lib/gsl.rb`, and the module name are unchanged. Only the gem name changes.

`Gem::Specification.find_all_by_name("gsl")` looks up the gem name, so it will not find `ruby-gsl-reborn`. The lookup is empty when only `ruby-gsl-reborn` is installed. If both gems are installed, it still matches the legacy `gsl` gem rather than `ruby-gsl-reborn`. Search for `"ruby-gsl-reborn"` when the code needs the installed specification.

```ruby
require "gsl"

puts GSL::Matrix.identity(2).class
puts GSL::GSL_VERSION
```

`GSL::Matrix.identity` returns `GSL::Matrix`. `GSL::GSL_VERSION` is the linked GSL version string, the same value as `GSL::VERSION`. `GSL::RUBY_GSL_VERSION` is the gem version.

## System prerequisites and install

The C extension compiles against a system GSL. Install the library before the gem.

Ubuntu or Debian:

```sh
sudo apt-get install libgsl-dev
```

macOS with Homebrew:

```sh
brew install gsl
```

Then add the gem:

```sh
bundle add ruby-gsl-reborn
```

Or install it directly:

```sh
gem install ruby-gsl-reborn
```

`extconf.rb` finds GSL with `pkg-config` and falls back to `gsl-config`. A library outside the default search path can be selected with `--with-gsl-dir`, `--with-gsl-version`, `--with-gsl-cflags`, or `--with-gsl-libs`.

## Verified working examples

These calls match the extension in this repository. Each program starts with `require "gsl"`.

### Dense matrix, SVD, and linear solve

`GSL::Matrix#SV_decomp` returns `U`, `V`, and the singular-value vector. `GSL::Linalg::SV.solve` solves `A x = b` from that factorization. `GSL::Matrix#LU_decomp` returns the LU factors, a `GSL::Permutation`, and the sign of the permutation. `GSL::Linalg::LU.solve` uses those factors. Neither decomposition overwrites the matrix you pass in.

For `A = [[2, 1], [1, 3]]` and `b = [5, 7]`, both solvers return `[1.6, 1.8]`. The singular values are `(5 ± sqrt(5)) / 2`.

```ruby
require "gsl"

a = GSL::Matrix[[2.0, 1.0], [1.0, 3.0]]
b = GSL::Vector[5.0, 7.0]

u, v, s = a.SV_decomp
x = GSL::Linalg::SV.solve(u, v, s, b)
puts format("%.12g %.12g", x[0], x[1])
puts format("%.12g %.12g", s[0], s[1])
puts format("%.12g %.12g", (a * x)[0], (a * x)[1])

lu, perm, sign = a.LU_decomp
x_lu = GSL::Linalg::LU.solve(lu, perm, b)
puts format("%.12g %.12g %d", x_lu[0], x_lu[1], sign)
```

```text
1.6 1.8
3.61803398875 1.38196601125
5 7
1.6 1.8 1
```

### 1D real FFT

`GSL::Vector#fft` is the mixed-radix real transform (`gsl_fft_real_transform`). It returns a new vector in GSL half-complex packing and leaves the receiver unchanged. The forward transform has no `1/n` factor. `halfcomplex_inverse` applies that factor and returns the original samples.

`GSL::Vector[1.0, 0.0, -1.0, 0.0]` is one period of a cosine of length 4. Its DC term is `0` and the real part of the first harmonic is `n/2` (`2`).

```ruby
require "gsl"

signal = GSL::Vector[1.0, 0.0, -1.0, 0.0]
spectrum = signal.fft
puts signal.to_a.inspect
puts spectrum.to_a.inspect
puts spectrum.halfcomplex_inverse.to_a.inspect
```

```text
[1.0, 0.0, -1.0, 0.0]
[0.0, 2.0, -0.0, 0.0]
[1.0, 0.0, -1.0, 0.0]
```

The `-0.0` entry is a signed zero in the packed coefficients. Radix-2 lengths can also call `radix2_transform`. That routine uses GSL's radix-2 half-complex layout, which differs from the layout `#fft` uses.

### Cubic spline interpolation

`GSL::Spline.alloc(x, y)` with no type argument builds a natural cubic spline (`gsl_interp_cspline`). `eval` takes one abscissa and returns a Float. A straight line is reproduced exactly inside the node range.

```ruby
require "gsl"

x = GSL::Vector[0.0, 1.0, 2.0, 3.0, 4.0]
y = GSL::Vector[0.0, 2.0, 4.0, 6.0, 8.0]
spline = GSL::Spline.alloc(x, y)
puts spline.name
puts spline.eval(1.5)
puts spline.eval(2.5)
```

```text
cspline
3.0
5.0
```

`GSL::Interp.alloc("cspline", x, y)` is the same interpolant with the accelerator kept separate. Pass the nodes again to `GSL::Interp#eval`.

### Special functions and adaptive quadrature

`GSL::Sf.bessel_J0` is the Bessel function of the first kind of order zero. `GSL::Integration.qags` is QAGS, the adaptive Gauss-Kronrod integrator used for integrands that are singular at an endpoint. It returns the estimate, the absolute-error estimate, the number of intervals, and a status code. `0` is `GSL::SUCCESS`.

The integral of `x^(-1/2)` from 0 to 1 is 2.

```ruby
require "gsl"

puts GSL::Sf.bessel_J0(0.0)
puts format("%.12f", GSL::Sf.bessel_J0(2.0))

f = GSL::Function.alloc { |x| 1.0 / Math.sqrt(x) }
result, abserr, intervals, status = GSL::Integration.qags(f, 0.0, 1.0)
puts format("%.12f %d %s", result, intervals, status == GSL::SUCCESS)
puts abserr < 1e-12
```

```text
1.0
0.223890779141
2.000000000000 6 true
true
```

The same call is `f.integration_qags(0.0, 1.0)` or `f.qags(0.0, 1.0)`. `integration_qng` is the non-adaptive QNG rule. It is the wrong routine for this endpoint singularity.

### ODE integration and random distributions

`GSL::Odeiv::System.alloc` takes the right-hand side and the dimension. The block writes `dy/dt` and returns `GSL::SUCCESS`. `evolve.apply` returns the updated time, the next step size, and a status code, and it updates the state vector in place.

The system below is `y'' = -y` with `y(0) = 1` and `y'(0) = 0`, so the solution is `y = cos(t)`, `y' = -sin(t)`. At `t = π/2` the state is `[0, -1]`.

```ruby
require "gsl"

system = GSL::Odeiv::System.alloc(lambda { |_t, y, dydt|
  dydt[0] = y[1]
  dydt[1] = -y[0]
  GSL::SUCCESS
}, 2)
step = GSL::Odeiv::Step.alloc(GSL::Odeiv::Step::RKF45, 2)
control = GSL::Odeiv::Control.y_new(1e-8, 0.0)
evolve = GSL::Odeiv::Evolve.alloc(2)
t = 0.0
tend = Math::PI / 2
h = 1e-3
y = GSL::Vector[1.0, 0.0]
status = nil
while t < tend
  t, h, status = evolve.apply(control, step, system, t, tend, h, y)
  break unless status == GSL::SUCCESS
end
puts format("%.6f %.6f %.6f %d", t, y[0], y[1], status)
```

```text
1.570796 0.000000 -1.000000 0
```

`GSL::Rng.alloc` takes a generator id and an integer seed. `GSL::Ran.gaussian(rng, sigma)` draws from the normal distribution. `GSL::Ran.gaussian_pdf(x, sigma)` is the density. At `x = 0` and `sigma = 1` that density is `1/sqrt(2π)`. The same draw is available as `rng.gaussian(sigma)`. A seeded generator repeats its sequence. The numeric draws follow the GSL release you linked, so prefer the closed-form density when you need a value that is stable across GSL versions.

```ruby
require "gsl"

rng = GSL::Rng.alloc(GSL::Rng::MT19937, 1)
draw = GSL::Ran.gaussian(rng, 1.0)
puts rng.name
puts draw.is_a?(Float)
puts format("%.16f", GSL::Ran.gaussian_pdf(0.0, 1.0))
```

```text
mt19937
true
0.3989422804014327
```

`GSL::RStat` accumulates mean, variance, and related moments. See the version note below before calling methods that exist only on GSL 2.8 or 2.9.

## Common pitfalls

**The GSL development library is missing.** `gem install` and `bundle exec rake compile` run `extconf.rb`. That script stops when `pkg-config` and `gsl-config` cannot supply headers and a link line. Install `libgsl-dev` or `brew install gsl` first, then install the gem again.

**Compile-time flags are fixed at install.** Set `NARRAY=1` or `NMATRIX=1` in the environment before `gem install` or `rake compile` when you want that array library. Set only one of them. The extension's behavior is undefined if both are set. After you change the system GSL, rebuild. In a checkout that is `bundle exec rake clobber` followed by `bundle exec rake compile`. `rake test` does not compile. Sanitizer builds are opt-in with `GSL_SANITIZE=1` on the compile command.

**Ruby 3.2–3.4 is the tested range.** CI runs those three versions on the Ubuntu GSL package, Ruby 3.4 on macOS, and Ruby 3.4 against GSL 2.9 built from source. The Gemfile name is `ruby-gsl-reborn`. Application code keeps `require "gsl"`.

**Check the linked GSL before calling a 2.6–2.9 API.** `GSL::GSL_VERSION` (and `GSL::VERSION`) is the version string of the library the extension was compiled against, such as `"2.7.1"`. Methods that GSL added in a later 2.x release are compiled in only when that version is present. `GSL::RStat#mean` is available on the 2.x line this fork tests. `GSL::RStat#norm` is defined for GSL 2.8 and later. `GSL::RStat#quantile` is defined for GSL 2.9 and later. `respond_to?` reports which of those methods this build has.

```ruby
require "gsl"

stat = GSL::RStat.alloc
stat.add(1.0)
stat.add(3.0)
puts GSL::GSL_VERSION
puts stat.mean
puts stat.respond_to?(:norm)
puts stat.respond_to?(:quantile)
```

On GSL 2.7.1 this prints `2.7.1`, `2.0`, `false`, and `false`. On GSL 2.8 `norm` is present. On GSL 2.9 `quantile` is present as well.
