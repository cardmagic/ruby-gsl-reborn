# Changelog

## Unreleased

- `GSL::Spline#init`, `GSL::Interp2d#init`, and `GSL::Spline2d#init` raise `ArgumentError` when an input is longer or shorter than the interpolation object or when `z` does not hold `xsize * ysize` values. `Spline.alloc` rejects unequal `x`/`y` lengths and a size argument that disagrees with them, and `Spline.alloc`, `Spline#init`, `Interp2d.alloc`, `Interp2d#init`, `Spline2d.alloc`, and `Spline2d#init` reject non-contiguous vector views. `Spline#init` accepts contiguous `GSL::Vector::View` inputs as well as `GSL::Vector`, `Array`, `NArray`, and `NMatrix` data. The data-array `Interp2d.alloc` and `Spline2d.alloc` forms also reject a `z` length other than `sizex * sizey`. GSL's spline initialization copies every input element, so a short `y` vector in `Spline#init` or a short `z` vector in `Spline2d.alloc` and `Spline2d#init` previously read past the Ruby vector's allocation.
- `GSL::Interp#find`, `GSL::Interp::Accel#find`, and `GSL::Spline#find` raise `ArgumentError` for a vector with fewer than two elements or that is not contiguous instead of reading past its buffer or ignoring the stride. The accelerator cache is reset whenever the index would be out of range for the vector or for the interpolation data that later `eval` calls reuse, so a shorter vector or a lookup on a longer vector no longer leaves `eval` reading past its array.
- The accelerator wrappers returned by `Interp#accel` and `Spline#accel` borrow the accelerator owned by their parent interpolation object and keep the parent alive. Collecting a wrapper no longer frees the parent's accelerator, which could double-free it.
- `GSL::SpMatrix.fscanf` checks the text header before GSL allocates. It scans the same 1024-byte chunks as `gsl_spmatrix_fscanf`, then rejects a header whose fields overflow, are negative, or exceed the matrix size. A file with no header raises `ArgumentError` instead of wrapping into a huge allocation.
- File I/O methods for `Vector`, `Matrix`, `Block`, `Histogram`, `Histogram2d`, `Histogram3d`, and the complex `Vector` and `Matrix` types no longer leak the `FILE` handle when a GSL error raises partway through the call. This covers `fscanf`, `fread`, `fwrite`, `fprintf`, and the `fread2`/`fwrite2` block variants where a type defines them. Each runs its GSL call under an `rb_ensure` guard that closes the handle it opened on every exit path, and a `File` object passed in by the caller is left open.

## 2.5.0

- The 2.5.0 GitHub release attaches a matching SLSA provenance file
  named `ruby-gsl-reborn-2.5.0.gem.intoto.jsonl`. You can download that asset
  from the release and check the gem with
  `gh attestation verify ruby-gsl-reborn-2.5.0.gem --repo cardmagic/ruby-gsl-reborn --bundle ruby-gsl-reborn-2.5.0.gem.intoto.jsonl`.
  RubyGems publishing is unchanged.
- `GSL::Vector.filescan_na` and `NArray.filescan` raise `ArgumentError` for a numeric token longer than 255 bytes instead of writing past a stack buffer.
- On that error path the file is closed and the buffer is freed, so repeated failures no longer leak a file descriptor or memory.
- The interp2d z-size mismatch error message uses `%zu`, so the reported sizes are correct on 64-bit builds.
- `GSL::Vector::Int#axpby(alpha, x, beta)` updates an integer vector in place to `alpha * x + beta * y` (GSL 2.6).
- `GSL::Matrix::Complex#axpby(alpha, x, beta)` updates a complex matrix in place to `alpha * x + beta * y` (GSL 2.9).
- The gemspec summary and description identify the maintained drop-in fork and modern Ruby support, and add a `documentation_uri`. The README opens with the stale `gsl` gem build errors and their Gemfile fix, and the NMatrix notes link now points at SciRuby/rb-gsl on GitHub.
- Continuous integration runs CodeQL code scanning and ClusterFuzzLite fuzzing.

## 2.4.0

- New version-guarded bindings for functions added in GSL 2.5 through 2.9. Each is compiled in only when the linked GSL is new enough, so builds against older GSL versions are unchanged.
  - `GSL::Linalg::SV.solve2` solves `A x = b` from SVD factors, truncating singular values at most a tolerance times the largest, and `GSL::Linalg::SV.lssolve` solves the Tikhonov-regularized least-squares problem and returns `[x, rnorm]` (GSL 2.8).
  - `GSL::Matrix#norm1` returns the one-norm (the maximum absolute column sum), and `GSL::Matrix#scale_rows(v)` and `#scale_columns(v)` scale each row or column in place (GSL 2.7).
  - `GSL::Vector#axpby(alpha, x, beta)` updates the vector in place to `alpha * x + beta * y` (GSL 2.6).
  - `GSL::Vector::Complex#axpby(alpha, x, beta)` does the same for complex vectors (GSL 2.6), and `GSL::Vector::Complex#div_real(b)` divides each element in place by the matching element of a real vector (GSL 2.8).
  - `GSL::Sf.sin_pi`, `sin_pi_e`, `cos_pi`, and `cos_pi_e` compute `sin(pi*x)` and `cos(pi*x)` (GSL 2.5).
  - `GSL::Matrix#axpby(alpha, x, beta)` updates a matrix in place to `alpha * x + beta * y` (GSL 2.9).
  - `GSL::Matrix::Int#axpby(alpha, x, beta)` does the same for integer matrices (GSL 2.9).
  - `GSL::Sf.erfcx` and `erfcx_e` compute the scaled complementary error function (GSL 2.9).
  - `GSL::Sf.exp2` and `exp2_e` compute `2**x` (GSL 2.9).
  - `GSL::Sf.beta_inc_Q` and `beta_inc_Q_e` compute the complement of the normalized incomplete beta function, and `GSL::Sf.lngamma1p` and `lngamma1p_e` compute `log(Gamma(1+x))` accurately for small `x` (GSL 2.9).
  - `GSL::Sf.log1p`, `log1p_e`, `log1pmx`, and `log1pmx_e` expose the GSL 2.9 replacements for `log_1plusx` and `log_1plusx_mx` (GSL 2.9).
  - `GSL::Sf.hyperg_1F1_renorm` and `hyperg_1F1_renorm_e` compute the renormalized confluent hypergeometric function (GSL 2.9).
- NArray-enabled builds (`NARRAY=1`) compile and link again. The integer-vector view type behind `NArray#to_gv_int_view` and `GSL::Vector::Int.to_gv_view` was never defined, the NMatrix dispatch branches in `Dht` and `Spline` were guarded by the NArray feature macro instead of the NMatrix one, and `narray.h` is now found at the narray gem root as well as under `ext/`. An integer NArray can be wrapped as a `GSL::Vector::Int::View` that reads and writes the NArray's data in place, and the NArray stays alive while a view borrows it.
- Adds an installable Agent Skill (`skills/ruby-gsl-reborn/SKILL.md` with the plugin manifest `.claude-plugin/plugin.json`) covering the Gemfile swap from `gsl`, system GSL packages, and working examples.
- The README notes that code which detects GSL by gem name does not see `ruby-gsl-reborn`, and that such checks should look for `ruby-gsl-reborn` or simply `require "gsl"`.
- Continuous integration runs the macOS tests on `macos-15-intel` instead of `macos-latest`.

## 2.3.0

- `info` and `inspect` build their text as Ruby strings instead of printing the class name into a small stack buffer, so a subclass with a long name no longer writes past the buffer. `GSL::Sf::Result#to_s` and `Result_e10#to_s` no longer overflow for values with three-digit exponents. Plot commands for `Vector.plot`, `Vector.graph`, `Histogram#graph`, and `GSL::Graph` are built with a length check and raise `ArgumentError` when an option does not fit, and `Vector.plot` starts gnuplot only after its arguments are checked.
- `Rng#dirichlet(alpha, out)`, `Ran.dirichlet_pdf`, and `Ran.dirichlet_lnpdf` require the second vector to be as long as `alpha`, and raise `ArgumentError` instead of writing or reading past its end. `Rng#shuffle` and `Ran.shuffle` raise `ArgumentError` when the count is larger than the vector or permutation, accept an empty one, and the two-argument instance form no longer raises `ArgumentError` after shuffling. `Vector#delete` returns the deleted value as a Ruby number instead of a raw C value that crashed Ruby. BLAS level 2 and 3 methods raise `ArgumentError` for a transpose, uplo, diag, or side flag outside the CBLAS constants instead of letting CBLAS abort the process. `Matrix#power` uses repeated squaring, so a huge exponent returns instead of hanging, and `Matrix::Int` products wrap on overflow instead of being undefined behavior. `Rng#negative_binomial` and `Rng#pascal` raise `ArgumentError` for a probability outside (0, 1] and `RangeError` for a mean larger than 1073741823 instead of hanging. `GSL::Dht.alloc` rejects a negative or too-large size, `x_sample`, `k_sample`, `sample`, `num`, and `coef` raise `RangeError` for an index outside 0...size, and `apply` requires vectors of at least `size` elements, so none of them reads or writes past the transform's buffers. `Vector#histogram(n)` raises `ArgumentError` for an empty vector instead of reading its missing minimum and maximum. `Rng#beta` raises `ArgumentError` unless both shapes are positive, `Rng#gaussian_tail` raises `RangeError` when `a/sigma` is too large to square, and `Matrix.rand` and `Matrix.randn` raise `RangeError` for a negative size, instead of hanging. `Rng#binomial` and `Rng#binomial_tpe` raise `ArgumentError` for a probability outside [0, 1], including NaN, instead of hanging. `Poly.complex_solve` and `Poly#roots` (`solve`, `complex_solve`) raise `ArgumentError` for an infinite or NaN coefficient instead of hanging, for fewer than two coefficients instead of allocating a huge buffer, and for a size larger than the array or vector instead of reading past it. `Poly::Int.deconv` by a divisor whose leading coefficient is -1 wraps like other `Poly::Int` arithmetic instead of crashing the process with a division trap when a coefficient is -2147483648.
- `GSL::Matrix::Complex.alloc`, `calloc`, `[]`, `eye`, `identity`, and `indgen` check their sizes, so a negative size or a size whose element count overflows raises `RangeError` instead of writing past a too-small buffer. Four calls that used to hang now return: `Matrix#power` (`**`, `^`) raises `ArgumentError` for a negative exponent, `Matrix.circulant` and `Vector#to_m_circulant` return an empty matrix for an empty vector, `Rng#dir_nd` raises `ArgumentError` for a zero dimension, and `Rng#poisson` raises `RangeError` for an infinite or NaN mean or one larger than 1073741823.
- `GSL::Matrix::NMF.nmf` and `Matrix#nmf` start from a fixed-seed random start instead of reseeding the C `rand()` from the clock, so the same matrix and column count always give the same result and the global `rand()` state is left alone. Start values are no longer whole numbers that could leave two columns equal and stuck there. A zero row or column no longer turns the result into NaN, and a matrix with a negative entry or a negative column count raises `ArgumentError`.
- Type names, fit types, file names, and `GSL::Complex#printf` formats are length-checked before they are copied into fixed-size buffers. A string that does not fit raises `ArgumentError`.
- Solver type names shorter than a candidate name no longer read before the start of the string while matching.
- `GSL::Complex#printf` accepts only a format with one floating-point conversion and raises `ArgumentError` for any other format.
- `GSL::Histogram.alloc(filename)` and `GSL::Vector.filescan` count lines in C instead of passing the file name to a shell command. `GSL::Vector.filescan` reads each row in full, no longer loops forever on a comment line after the first data line, and raises `ArgumentError` for a file that contains a NUL byte or a row with fewer values than the first.
- `GSL::MultiFit::Function_fdf` marks its procs and data for the garbage collector, and `GSL::MultiFit::FdfSolver#set` keeps its function, so a fit no longer fails with `ArgumentError` after a GC. `FdfSolver#fdf` returns that same function. While a callback runs, its parameters and the `x`, `f`, and `J` arguments stay reachable. A `set` or `set_data` that is rejected leaves the previous function or data in place. If a callback raises after GSL has installed the new function, that function stays rooted, so a later `iterate` does not call a collected object.
- `GSL_SANITIZE=1` builds turn off `_FORTIFY_SOURCE`, and `GSL_SANITIZE_STACK=1` keeps ASan stack checks on. CI adds a Ruby 3.4 job built with `_setjmp` that runs the suite with stack checks.
- Views keep the object they borrow memory from alive. Subvectors, rows, columns, diagonals, submatrices, `matrix_view`, complex `real`/`imag`, histogram `range`/`bin`, `block`, and solver and workspace accessors (such as `x`, `f`, `dx`, `J`) store a reference to their parent, so the garbage collector no longer frees the parent's data while a view still points at it.
- `GSL::Ntuple` keeps the vector or matrix it reads and writes alive, `GSL::Ntuple#data` returns one entry per value instead of one per byte, and an explicit size larger than the buffer raises `ArgumentError`. `GSL::CQP::Data` keeps the matrices and vectors passed to its setters alive.
- Size and index arguments are checked before use: negative sizes for `Matrix.hilbert`, `invhilbert`, `pascal`, `indgen`, and `Matrix::Complex.eye`/`identity` raise `RangeError`; `Combination#get`/`#set`, `Vector#bsearch`, `Linalg::LU.det` permutations, and `Poly.eval` coefficient counts are bounds-checked.
- `Vector#rotateX`/`rotateY`/`rotateZ`/`rotate` require a 3-element vector and read strided views correctly. FFT `convolve`/`correlate` require equal lengths, handle strided views, and free their work buffer.
- Weighted statistics require weight and data vectors of the same size. `min`/`max`/`minmax` (and the `_index` forms), `median`, `lag1_autocorrelation`, and `quantile_from_sorted_data` raise `ArgumentError` on empty data; `quantile_from_sorted_data` checks that the fraction is in 0..1.
- `Histogram#percentile`, `#median`, and `#percentile_inv` stay inside the bin range. `Vector.ary_to_gv` requires an Array. `Matrix::Complex#LU_lndet` requires a square matrix.
- Subvectors check that every element they reach lies inside the vector, including negative strides (`Vector#[](i, -n)`, three-argument `subvector`, and `subvector_with_stride` for real, integer, and complex vectors). An out-of-range request raises `GSL::ERROR::EINVAL`, as GSL's own checks do.
- `Matrix::Complex#LU_det` and `Linalg::Complex::LU.det` require a non-empty square matrix. `Poly.dd_init` requires `xa` and `ya` of the same size, and divided-difference `eval` and `taylor` check their vector sizes. `Poly.eval_derivs` requires at least one coefficient and a positive result length. `Histogram#rebin` requires a positive factor. `Poly.deconv` raises `ZeroDivisionError` for a zero divisor and `ArgumentError` when the dividend has fewer coefficients than the divisor.
- `GSL::Complex` combined with a `Vector::Complex` or `Matrix::Complex` returns the right size, and division divides instead of adding. `Vector::Int#div!` and `Matrix::Int#/` raise `ZeroDivisionError` on a zero divisor.
- Add GSL 2.8 `GSL::BSpline` methods (`alloc_ncontrol`, knot initializers, basis and derivative evaluation, least squares, Gram matrices, and Hermite interpolation), guarded by `GSL_2_8_LATER`. Existing `alloc`, `knots`, `knots_uniform`, `eval`, and `ncoeffs` behavior is unchanged.
- Add `GSL::Interp2d#eval_extrap` and `#eval_extrap_e` for GSL 2.6, and `GSL::Spline2d#eval_extrap` and `#eval_extrap_e` for GSL 2.7.
- Add `GSL::Integration::Fixed` (GSL 2.4), `GSL::Integration::Romberg` (GSL 2.5), and `GSL::Integration::Lebedev` (GSL 2.8).
- Add GSL 2.9 `GSL::Deriv` adaptive, fixed, directional, gradient, and Jacobian methods. `GSL::Deriv.central`, `forward`, and `backward` are unchanged.
- Add the GSL 2.9 `GSL::Root::FSolver::APS` selector for `gsl_root_fsolver_aps`.
- Add `GSL::SpMatrix` for double-precision sparse matrices. The GSL 2.1 allocation and element API is always present; CCS/CRS conversion, transpose, and file I/O require GSL 2.2; compression, vector scaling, `min_index`, and `add_to_dense` require GSL 2.6; `dense_add`, `dense_sub`, and `norm1` require GSL 2.7. `add` rejects an output matrix that aliases either input. GSL 2.9 reports that alias with `GSL_EINVAL`; earlier releases returned success and a wrong sum.
- The extension builds and loads when GSL is compiled with `-DGSL_DISABLE_DEPRECATED`, including `CPPFLAGS="-DGSL_DISABLE_DEPRECATED"`.
- `GSL.expm1` uses C99 `expm1`. Associated Legendre array methods use the scalar Legendre functions. `GSL::Sf.log_1plusx` uses `gsl_sf_log1p` when that symbol is present.
- Complex Householder `hm` uses `gsl_linalg_complex_householder_left` when present. Complex Householder `mh` applies the transformation on the right.
- Nonlinear least-squares Jacobian copies go through the solver type's `jac` callback, so `gsl_multifit_fdfsolver_jac` is not required.
- `GSL::Diff` keeps the same step-size selection without calling `gsl_diff_*`.
- Add multivariate Gaussian (GSL 2.2), Wishart (GSL 2.5), robust statistics (GSL 2.5), running statistics (`GSL::RStat`, GSL 2.2, with 2.8 and 2.9 methods), weighted running statistics (`GSL::WRStat`, GSL 2.9), and histogram variance (GSL 2.9). Each group is compiled only when that GSL is present.
- `GSL::Matrix::Complex#*` multiplies matrices, including non-square shapes, and reports inner-dimension mismatches. Element-wise `mul_elements` and scalar multiplication are unchanged.
- `GSL::Interp` created with a size is initialized from the arrays passed to `eval` when `init` has not been called yet. Sample vectors stay reachable for the duration of that call.
- `require "gsl"` no longer warns about T_DATA allocators on Ruby 3.2 and later.
- `Vector#stride=` raises `RangeError` unless every element the new stride reaches stays inside the owning block, including a subvector view. `Matrix#submatrix` and `Matrix::Int#submatrix` raise `RangeError` for a window past the matrix, and convert each index and length once.
- Vector, matrix, block, permutation, histogram, and 3D histogram constructors raise `RangeError` for a negative size, as do FFT wavetable and workspace allocators and `GSL::Poly::Complex::Workspace`. Element indexes are bounds-checked and converted once. `Vector#to_m` raises `RangeError` when the shape is smaller than the vector. A column or row `median` reads only that view.
- Add `GSL::MovStat` and `GSL::Filter` for the GSL 2.5 moving-window statistics and digital filters. Builds against older GSL omit both modules.
- `GSL::Blas.zgemm` stores its default alpha (1) and beta (0) on the stack, so a call that omits them no longer writes through null pointers. Callback constructors keep their procs reachable until the wrapper can mark them: `GSL::Function`, `GSL::Function_fdf`, `GSL::Monte::Function`, `GSL::MultiMin::Function` and `Function_fdf`, `GSL::MultiRoot::Function` and `Function_fdf`, `GSL::Odeiv::System` and `Solver`, `GSL::Ntuple::SelectFn` and `ValueFn`, `GSL::MultiFit::Ndlinear::Workspace`, and `OOL::Conmin::Function`.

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
- Vector `join` builds its result in a Ruby string instead of reading an uninitialized buffer. Vector `zip` allocates one entry per argument.

Earlier history is in `ChangeLog`.
