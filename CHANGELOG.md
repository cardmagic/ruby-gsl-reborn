# Changelog

## Unreleased

- Add GSL 2.8 `GSL::BSpline` methods (`alloc_ncontrol`, knot initializers, basis and derivative evaluation, least squares, Gram matrices, and Hermite interpolation), guarded by `GSL_2_8_LATER`. Existing `alloc`, `knots`, `knots_uniform`, `eval`, and `ncoeffs` behavior is unchanged.
- Add `GSL::Interp2d#eval_extrap` and `#eval_extrap_e` for GSL 2.6, and `GSL::Spline2d#eval_extrap` and `#eval_extrap_e` for GSL 2.7.
- Add `GSL::Integration::Fixed` (GSL 2.4), `GSL::Integration::Romberg` (GSL 2.5), and `GSL::Integration::Lebedev` (GSL 2.8).
- Add GSL 2.9 `GSL::Deriv` adaptive, fixed, directional, gradient, and Jacobian methods. `GSL::Deriv.central`, `forward`, and `backward` are unchanged.
- Add the GSL 2.9 `GSL::Root::FSolver::APS` selector for `gsl_root_fsolver_aps`.

## 2.2.0

- Forked from [SciRuby/rb-gsl](https://github.com/SciRuby/rb-gsl) and published as the `ruby-gsl-reborn` gem.
- Drop-in install: depend on `ruby-gsl-reborn`, keep `require "gsl"`, `lib/gsl.rb`, and the `GSL` module unchanged.
- Includes the TypedData API migration so the C extension builds and runs on Ruby 3.4.
- Builds with GSL 2.7 and later. GSL 2.8 symbols `gsl_matrix_complex_conjugate` and `gsl_bspline_ncontrol` are used when present, with local fallbacks otherwise.
- Borrowed GSL objects (B-spline knots, vector and matrix blocks, complex subvector views, complex element pointers, and `GSL::Combination#data`) are no longer freed by the Ruby GC. That matches the pre-TypedData wrappers and avoids double-free crashes.
- `info` strings append with `snprintf` instead of overlapping `sprintf`, so class, dimension, and range lines are kept.
- C prototypes use explicit parameter lists so the extension builds with GCC 15's C23 default (`void fn();` is no longer an unspecified argument list).
- Continuous integration builds and tests on Ruby 3.2, 3.3, and 3.4.
- Locates libgsl with `pkg-config` when available, then `gsl-config`. `--with-gsl-dir` and explicit version, cflags, and libs overrides still apply.
- Defines `GSL_2_2_LATER` through `GSL_2_9_LATER` from the detected GSL version.
- CI builds GNU GSL 2.9 from source and runs the suite on Ruby 3.4 with address and undefined-behavior sanitizers (`GSL_SANITIZE=1`).
- Add `GSL::MovStat` and `GSL::Filter` for the GSL 2.5 moving-window statistics and digital filters. Builds against older GSL omit both modules.
- Add multivariate Gaussian (GSL 2.2), Wishart (GSL 2.5), robust statistics (GSL 2.5), running statistics (`GSL::RStat`, GSL 2.2, with 2.8 and 2.9 methods), weighted running statistics (`GSL::WRStat`, GSL 2.9), and histogram variance (GSL 2.9). Each group is compiled only when that GSL is present.
- Vector `join` builds its result in a Ruby string instead of reading an uninitialized buffer. Vector `zip` allocates one entry per argument.
- `GSL::Matrix::Complex#*` multiplies matrices, including non-square shapes, and reports inner-dimension mismatches. Element-wise `mul_elements` and scalar multiplication are unchanged.
- `GSL::Interp` created with a size is initialized from the arrays passed to `eval` when `init` has not been called yet. Sample vectors stay reachable for the duration of that call.
- `require "gsl"` no longer warns about T_DATA allocators on Ruby 3.2 and later.

Earlier history is in `ChangeLog`.
