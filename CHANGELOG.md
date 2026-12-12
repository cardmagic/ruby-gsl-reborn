# Changelog

## 2.2.0

- Forked from [SciRuby/rb-gsl](https://github.com/SciRuby/rb-gsl) and published as the `ruby-gsl-reborn` gem.
- Drop-in install: depend on `ruby-gsl-reborn`, keep `require "gsl"`, `lib/gsl.rb`, and the `GSL` module unchanged.
- Includes the TypedData API migration so the C extension builds and runs on Ruby 3.4.
- Builds with GSL 2.7 and later. GSL 2.8 symbols `gsl_matrix_complex_conjugate` and `gsl_bspline_ncontrol` are used when present, with local fallbacks otherwise.
- Borrowed GSL objects (B-spline knots, vector and matrix blocks, complex subvector views, complex element pointers, and `GSL::Combination#data`) are no longer freed by the Ruby GC. That matches the pre-TypedData wrappers and avoids double-free crashes.
- `info` strings append with `snprintf` instead of overlapping `sprintf`, so class, dimension, and range lines are kept.
- C prototypes use explicit parameter lists so the extension builds with GCC 15's C23 default (`void fn();` is no longer an unspecified argument list).
- Continuous integration builds and tests on Ruby 3.2, 3.3, and 3.4.

Earlier history is in `ChangeLog`.
