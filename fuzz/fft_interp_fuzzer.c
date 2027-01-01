/*
 * Fuzz the Fourier-transform and interpolation entry points that take
 * caller-provided lengths, strides, array sizes, and query points:
 *
 * - complex radix-2 and mixed-radix FFTs, real and half-complex FFTs,
 *   unpack helpers, and the FFT wavetable/workspace allocators (fft.c)
 * - one-dimensional interpolation and splines (interp.c, spline.c)
 * - two-dimensional interpolation and splines (interp2d.c, spline2d.c)
 *
 * Inputs are built from monotonic grids so the happy paths run, while
 * deliberately mismatched array lengths exercise the validation paths.
 */

#include "gsl_embed.h"

#include <math.h>
#include <stdint.h>

enum {
  MAX_FFT_N = 16,
  MAX_INTERP_N = 16,
  MAX_GRID = 5,
  MAX_MONO = MAX_INTERP_N + 2
};

static VALUE cVector;
static VALUE cVectorComplex;
static VALUE cComplex;
static VALUE cInterp;
static VALUE cSpline;
static VALUE cInterp2d;
static VALUE cSpline2d;
static VALUE cFFTComplexWavetable;
static VALUE cFFTComplexWorkspace;
static VALUE cFFTRealWavetable;
static VALUE cFFTHalfComplexWavetable;
static VALUE cFFTRealWorkspace;

static const char *const interp_type_names[] = {
  "linear", "polynomial", "cspline", "cspline_periodic",
  "akima", "akima_periodic"
};

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  gsl_fuzz_ruby_init(argc, argv);
  cVector = gsl_fuzz_class("GSL::Vector");
  cVectorComplex = gsl_fuzz_class("GSL::Vector::Complex");
  cComplex = gsl_fuzz_class("GSL::Complex");
  cInterp = gsl_fuzz_class("GSL::Interp");
  cSpline = gsl_fuzz_class("GSL::Spline");
  cInterp2d = gsl_fuzz_class("GSL::Interp2d");
  cSpline2d = gsl_fuzz_class("GSL::Spline2d");
  cFFTComplexWavetable = gsl_fuzz_class("GSL::FFT::ComplexWavetable");
  cFFTComplexWorkspace = gsl_fuzz_class("GSL::FFT::ComplexWorkspace");
  cFFTRealWavetable = gsl_fuzz_class("GSL::FFT::RealWavetable");
  cFFTHalfComplexWavetable = gsl_fuzz_class("GSL::FFT::HalfComplexWavetable");
  cFFTRealWorkspace = gsl_fuzz_class("GSL::FFT::RealWorkspace");

  /*
   * The embedded extension does not load lib/gsl/interp2d_fix.rb, so the
   * class variables its evaluators read are unset until we define them.
   * Older GSL builds lack these classes; gsl_fuzz_class returns nil then.
   */
  if (!NIL_P(cInterp2d)) {
    rb_funcall(cInterp2d, rb_intern("class_variable_set"), 2,
      ID2SYM(rb_intern("@@swapped")), Qtrue);
  }
  if (!NIL_P(cSpline2d)) {
    rb_funcall(cSpline2d, rb_intern("class_variable_set"), 2,
      ID2SYM(rb_intern("@@swapped")), Qtrue);
  }
  return 0;
}

static VALUE call_method(VALUE recv, const char *name, int argc, VALUE *argv)
{
  return gsl_fuzz_call(recv, rb_intern(name), argc, argv);
}

static void call0(VALUE recv, const char *name)
{
  (void)call_method(recv, name, 0, NULL);
}

static void call1(VALUE recv, const char *name, VALUE arg)
{
  (void)call_method(recv, name, 1, &arg);
}

static void call2(VALUE recv, const char *name, VALUE arg1, VALUE arg2)
{
  VALUE argv[2];

  argv[0] = arg1;
  argv[1] = arg2;
  (void)call_method(recv, name, 2, argv);
}

static VALUE build_vector(size_t n, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE vec;
  VALUE argv[1];
  size_t i;

  argv[0] = SIZET2NUM(n);
  vec = call_method(cVector, "alloc", 1, argv);
  if (NIL_P(vec)) {
    return Qnil;
  }
  for (i = 0; i < n; i++) {
    VALUE set_argv[2];
    set_argv[0] = SIZET2NUM(i);
    set_argv[1] = rb_float_new(gsl_fuzz_double(data, size, offset));
    (void)call_method(vec, "[]=", 2, set_argv);
  }
  return vec;
}

static VALUE make_complex(const uint8_t *data, size_t size, size_t *offset)
{
  VALUE argv[2];

  argv[0] = rb_float_new(gsl_fuzz_double(data, size, offset));
  argv[1] = rb_float_new(gsl_fuzz_double(data, size, offset));
  return call_method(cComplex, "alloc", 2, argv);
}

static VALUE build_complex_vector(size_t n, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE vec;
  VALUE argv[1];
  size_t i;

  argv[0] = SIZET2NUM(n);
  vec = call_method(cVectorComplex, "alloc", 1, argv);
  if (NIL_P(vec)) {
    return Qnil;
  }
  for (i = 0; i < n; i++) {
    VALUE z = make_complex(data, size, offset);
    VALUE set_argv[2];
    if (NIL_P(z)) {
      continue;
    }
    set_argv[0] = SIZET2NUM(i);
    set_argv[1] = z;
    (void)call_method(vec, "[]=", 2, set_argv);
  }
  return vec;
}

/*
 * Build a strictly increasing vector when reverse == 0, or the same values in
 * decreasing order when reverse == 1. The steps are bounded so the query
 * points, which are drawn between first and last, stay in range.
 */
static VALUE build_monotonic_vector(size_t n, int reverse,
                                    const uint8_t *data, size_t size, size_t *offset,
                                    double *first, double *last)
{
  double values[MAX_MONO];
  double acc = 0.0;
  VALUE vec;
  VALUE argv[1];
  size_t i;

  if (n > MAX_MONO) {
    return Qnil;
  }

  for (i = 0; i < n; i++) {
    double step = 0.25 + fmod(fabs(gsl_fuzz_double(data, size, offset)), 1.5);
    acc += step;
    values[i] = acc;
  }
  if (first != NULL) {
    *first = (n == 0) ? 0.0 : (reverse ? values[n - 1] : values[0]);
  }
  if (last != NULL) {
    *last = (n == 0) ? 0.0 : (reverse ? values[0] : values[n - 1]);
  }
  argv[0] = SIZET2NUM(n);
  vec = call_method(cVector, "alloc", 1, argv);
  if (NIL_P(vec)) {
    return Qnil;
  }
  for (i = 0; i < n; i++) {
    size_t index = reverse ? (n - 1 - i) : i;
    VALUE set_argv[2];
    set_argv[0] = SIZET2NUM(i);
    set_argv[1] = rb_float_new(values[index]);
    (void)call_method(vec, "[]=", 2, set_argv);
  }
  return vec;
}

static double pick_between(double lo, double hi,
                           const uint8_t *data, size_t size, size_t *offset)
{
  double fraction = (double)gsl_fuzz_u8(data, size, offset) / 255.0;
  return lo + fraction * (hi - lo);
}

static VALUE build_query_vector(size_t n, double lo, double hi,
                                const uint8_t *data, size_t size, size_t *offset)
{
  VALUE vec;
  VALUE argv[1];
  size_t i;

  argv[0] = SIZET2NUM(n);
  vec = call_method(cVector, "alloc", 1, argv);
  if (NIL_P(vec)) {
    return Qnil;
  }
  for (i = 0; i < n; i++) {
    VALUE set_argv[2];
    set_argv[0] = SIZET2NUM(i);
    set_argv[1] = rb_float_new(pick_between(lo, hi, data, size, offset));
    (void)call_method(vec, "[]=", 2, set_argv);
  }
  return vec;
}

static VALUE build_query_array(double lo, double hi,
                               const uint8_t *data, size_t size, size_t *offset)
{
  double q0 = pick_between(lo, hi, data, size, offset);
  double q1 = pick_between(lo, hi, data, size, offset);
  return rb_ary_new_from_args(2, rb_float_new(q0), rb_float_new(q1));
}

/*
 * Take a strided subvector view of a vector of length n. The view has a
 * fuzz-chosen positive length, stride 1..3, and sign; its offset is chosen so
 * that every element stays inside the parent.
 */
static VALUE make_strided_view(VALUE vec, size_t n,
                               const uint8_t *data, size_t size, size_t *offset)
{
  size_t stride = 1 + (gsl_fuzz_u8(data, size, offset) % 3);
  size_t max_len = (n - 1) / stride + 1;
  size_t len = 1 + gsl_fuzz_dim(data, size, offset, max_len - 1);
  size_t slack = n - (len - 1) * stride;
  size_t start = gsl_fuzz_dim(data, size, offset, slack - 1);
  int negative = (gsl_fuzz_u8(data, size, offset) & 1) != 0;
  long stride_arg = negative ? -(long)stride : (long)stride;
  long offset_arg = negative
    ? (long)(start + (len - 1) * stride)
    : (long)start;
  VALUE argv[3];

  argv[0] = LONG2NUM(offset_arg);
  argv[1] = LONG2NUM(stride_arg);
  argv[2] = SIZET2NUM(len);
  return call_method(vec, "subvector_with_stride", 3, argv);
}

static void fuzz_complex_fft(size_t n, size_t m, int sign,
                             const uint8_t *data, size_t size, size_t *offset)
{
  static const char *const copy_noarg[] = {
    "radix2_forward", "radix2_backward", "radix2_inverse",
    "radix2_dif_forward", "radix2_dif_backward", "radix2_dif_inverse",
    "forward", "backward", "inverse"
  };
  static const char *const copy_sign_arg[] = {
    "radix2_transform", "radix2_dif_transform"
  };
  static const char *const inplace_noarg[] = {
    "radix2_forward!", "radix2_backward!", "radix2_inverse!",
    "radix2_dif_forward!", "radix2_dif_backward!", "radix2_dif_inverse!",
    "forward!", "backward!", "inverse!"
  };
  static const char *const view_inplace[] = {
    "radix2_forward!", "radix2_backward!", "radix2_inverse!",
    "radix2_dif_forward!", "radix2_dif_backward!", "radix2_dif_inverse!"
  };
  VALUE v = build_complex_vector(n, data, size, offset);
  VALUE sign_arg = INT2FIX(sign);
  VALUE other_sign_arg = INT2FIX(-sign);
  VALUE m_arg = SIZET2NUM(m);
  VALUE wavetable;
  VALUE workspace;
  size_t i;

  if (NIL_P(v)) {
    return;
  }
  for (i = 0; i < sizeof(copy_noarg) / sizeof(copy_noarg[0]); i++) {
    call0(v, copy_noarg[i]);
  }
  for (i = 0; i < sizeof(copy_sign_arg) / sizeof(copy_sign_arg[0]); i++) {
    call1(v, copy_sign_arg[i], sign_arg);
  }
  call1(v, "transform", sign_arg);
  call1(v, "transform", other_sign_arg);

  wavetable = call_method(cFFTComplexWavetable, "alloc", 1, &m_arg);
  workspace = call_method(cFFTComplexWorkspace, "alloc", 1, &m_arg);
  if (!NIL_P(wavetable) && !NIL_P(workspace)) {
    call2(v, "forward", wavetable, workspace);
  }

  for (i = 0; i < sizeof(inplace_noarg) / sizeof(inplace_noarg[0]); i++) {
    call0(v, inplace_noarg[i]);
  }
  call1(v, "radix2_transform!", sign_arg);
  call1(v, "radix2_dif_transform!", other_sign_arg);
  call1(v, "transform!", sign_arg);
  call1(v, "transform!", other_sign_arg);

  if (n > 0) {
    VALUE view = make_strided_view(v, n, data, size, offset);
    if (!NIL_P(view)) {
      for (i = 0; i < sizeof(view_inplace) / sizeof(view_inplace[0]); i++) {
        call0(view, view_inplace[i]);
      }
      call1(view, "radix2_transform!", sign_arg);
      call1(view, "radix2_dif_transform!", other_sign_arg);
    }
  }
}

static void fuzz_real_fft(size_t n, size_t m,
                          const uint8_t *data, size_t size, size_t *offset)
{
  static const char *const copy_noarg[] = {
    "real_radix2_transform", "real_radix2_inverse", "real_radix2_backward",
    "real_transform", "halfcomplex_transform", "halfcomplex_backward",
    "halfcomplex_inverse",
    "fft_real_unpack", "fft_halfcomplex_unpack",
    "to_nrc_order", "halfcomplex_amp_phase"
  };
  static const char *const inplace_noarg[] = {
    "real_radix2_transform!", "real_radix2_inverse!", "real_radix2_backward!",
    "real_transform!", "halfcomplex_transform!", "halfcomplex_backward!",
    "halfcomplex_inverse!"
  };
  static const char *const view_inplace[] = {
    "real_radix2_transform!", "real_radix2_inverse!", "real_radix2_backward!",
    "real_transform!", "halfcomplex_transform!", "halfcomplex_backward!",
    "halfcomplex_inverse!"
  };
  VALUE v = build_vector(n, data, size, offset);
  VALUE m_arg = SIZET2NUM(m);
  VALUE real_wavetable;
  VALUE halfcomplex_wavetable;
  VALUE workspace;
  size_t i;

  if (NIL_P(v)) {
    return;
  }
  for (i = 0; i < sizeof(copy_noarg) / sizeof(copy_noarg[0]); i++) {
    call0(v, copy_noarg[i]);
  }

  real_wavetable = call_method(cFFTRealWavetable, "alloc", 1, &m_arg);
  halfcomplex_wavetable = call_method(cFFTHalfComplexWavetable, "alloc", 1, &m_arg);
  workspace = call_method(cFFTRealWorkspace, "alloc", 1, &m_arg);
  if (!NIL_P(real_wavetable) && !NIL_P(workspace)) {
    call2(v, "real_transform", real_wavetable, workspace);
  }
  if (!NIL_P(halfcomplex_wavetable) && !NIL_P(workspace)) {
    call2(v, "halfcomplex_transform", halfcomplex_wavetable, workspace);
  }

  for (i = 0; i < sizeof(inplace_noarg) / sizeof(inplace_noarg[0]); i++) {
    call0(v, inplace_noarg[i]);
  }

  if (n > 0) {
    VALUE view = make_strided_view(v, n, data, size, offset);
    if (!NIL_P(view)) {
      for (i = 0; i < sizeof(view_inplace) / sizeof(view_inplace[0]); i++) {
        call0(view, view_inplace[i]);
      }
    }
  }
}

static VALUE interp_type_arg(unsigned selection)
{
  unsigned kind = selection % 7;

  if (kind < sizeof(interp_type_names) / sizeof(interp_type_names[0])) {
    return rb_str_new_cstr(interp_type_names[kind]);
  }
  return rb_str_new_cstr("unknown");
}

static void fuzz_interp(size_t n, unsigned type_selection,
                        const uint8_t *data, size_t size, size_t *offset)
{
  double lo = 0.0;
  double hi = 0.0;
  double q;
  double a;
  double b;
  VALUE type_arg = interp_type_arg(type_selection);
  VALUE n_arg = SIZET2NUM(n);
  VALUE x = build_monotonic_vector(n, 0, data, size, offset, &lo, &hi);
  VALUE y = build_vector(n, data, size, offset);
  VALUE y_long = build_vector(n + 1, data, size, offset);
  VALUE x_long = build_monotonic_vector(n + 1, 0, data, size, offset, NULL, NULL);
  VALUE x_reversed = build_monotonic_vector(n, 1, data, size, offset, NULL, NULL);
  VALUE empty_x;
  VALUE one_x;
  VALUE strided_x;
  VALUE q_arg;
  VALUE q_array;
  VALUE q_vector;
  VALUE a_arg;
  VALUE b_arg;
  VALUE sized;
  VALUE sized_init_argv[2];
  VALUE data_init_argv[2];
  VALUE alloc_args[3];
  VALUE eval_args[3];
  VALUE integ_args[4];
  VALUE active;
  int sized_ready = 0;
  int have_data = (!NIL_P(x) && !NIL_P(y));

  q = pick_between(lo, hi, data, size, offset);
  q_arg = rb_float_new(q);
  q_array = build_query_array(lo, hi, data, size, offset);
  q_vector = build_query_vector(2, lo, hi, data, size, offset);
  a = pick_between(lo, hi, data, size, offset);
  b = pick_between(lo, hi, data, size, offset);
  a_arg = rb_float_new(a);
  b_arg = rb_float_new(b);

  alloc_args[0] = type_arg;
  alloc_args[1] = n_arg;
  sized = call_method(cInterp, "alloc", 2, alloc_args);
  if (!NIL_P(sized) && have_data) {
    sized_init_argv[0] = x;
    sized_init_argv[1] = y;
    call_method(sized, "init", 2, sized_init_argv);
    sized_ready = 1;
  }

  alloc_args[0] = type_arg;
  alloc_args[1] = x;
  alloc_args[2] = y;
  active = call_method(cInterp, "alloc", 3, alloc_args);
  if (NIL_P(active) && sized_ready) {
    active = sized;
  }
  if (NIL_P(active)) {
    return;
  }

  empty_x = build_vector(0, data, size, offset);
  one_x = build_monotonic_vector(1, 0, data, size, offset, NULL, NULL);
  strided_x = (n >= 2) ? make_strided_view(x, n, data, size, offset) : Qnil;

  eval_args[0] = x;
  eval_args[1] = y;
  eval_args[2] = q_arg;
  (void)call_method(active, "eval", 3, eval_args);
  (void)call_method(active, "eval_e", 3, eval_args);
  (void)call_method(active, "eval_deriv", 3, eval_args);
  (void)call_method(active, "eval_deriv_e", 3, eval_args);
  (void)call_method(active, "eval_deriv2", 3, eval_args);
  (void)call_method(active, "eval_deriv2_e", 3, eval_args);

  eval_args[2] = q_array;
  (void)call_method(active, "eval", 3, eval_args);
  eval_args[2] = q_vector;
  (void)call_method(active, "eval", 3, eval_args);

  integ_args[0] = x;
  integ_args[1] = y;
  integ_args[2] = a_arg;
  integ_args[3] = b_arg;
  (void)call_method(active, "eval_integ", 4, integ_args);
  (void)call_method(active, "eval_integ_e", 4, integ_args);

  call2(active, "find", x, q_arg);
  call2(active, "accel_find", x, q_arg);
  call2(active, "find", x_long, rb_float_new(hi + 1.0));
  call2(active, "accel_find", x_long, rb_float_new(hi + 1.0));
  call2(active, "find", empty_x, q_arg);
  call2(active, "accel_find", empty_x, q_arg);
  call2(active, "find", one_x, q_arg);
  call2(active, "accel_find", one_x, q_arg);
  if (!NIL_P(strided_x)) {
    call2(active, "find", strided_x, q_arg);
    call2(active, "accel_find", strided_x, q_arg);
  }
  eval_args[0] = x;
  eval_args[1] = y;
  eval_args[2] = q_arg;
  (void)call_method(active, "eval", 3, eval_args);
  call0(active, "name");
  call0(active, "min_size");
  call0(active, "info");

  /* Size-mismatch paths: the vector lengths differ from the interp size. */
  data_init_argv[0] = x;
  data_init_argv[1] = y_long;
  (void)call_method(active, "init", 2, data_init_argv);
  data_init_argv[0] = x_long;
  data_init_argv[1] = y;
  (void)call_method(active, "init", 2, data_init_argv);
  eval_args[0] = x;
  eval_args[1] = y_long;
  eval_args[2] = q_arg;
  (void)call_method(active, "eval", 3, eval_args);
  eval_args[0] = x_long;
  eval_args[1] = y;
  (void)call_method(active, "eval", 3, eval_args);
  alloc_args[0] = type_arg;
  alloc_args[1] = x;
  alloc_args[2] = y_long;
  (void)call_method(cInterp, "alloc", 3, alloc_args);

  if (!NIL_P(x_reversed)) {
    data_init_argv[0] = x_reversed;
    data_init_argv[1] = y;
    (void)call_method(active, "init", 2, data_init_argv);
  }
}

static void fuzz_spline(size_t n, unsigned type_selection,
                        const uint8_t *data, size_t size, size_t *offset)
{
  double lo = 0.0;
  double hi = 0.0;
  double q;
  double a;
  double b;
  VALUE type_arg = interp_type_arg(type_selection);
  VALUE n_arg = SIZET2NUM(n);
  VALUE x = build_monotonic_vector(n, 0, data, size, offset, &lo, &hi);
  VALUE y = build_vector(n, data, size, offset);
  VALUE x_long = build_monotonic_vector(n + 1, 0, data, size, offset, NULL, NULL);
  VALUE empty_x;
  VALUE one_x;
  VALUE strided_x;
  VALUE q_arg;
  VALUE q_array;
  VALUE q_vector;
  VALUE a_arg;
  VALUE b_arg;
  VALUE sized;
  VALUE sized_init_argv[2];
  VALUE alloc_args[3];
  VALUE active;
  int sized_ready = 0;
  int have_data = (!NIL_P(x) && !NIL_P(y));

  q = pick_between(lo, hi, data, size, offset);
  q_arg = rb_float_new(q);
  q_array = build_query_array(lo, hi, data, size, offset);
  q_vector = build_query_vector(2, lo, hi, data, size, offset);
  a = pick_between(lo, hi, data, size, offset);
  b = pick_between(lo, hi, data, size, offset);
  a_arg = rb_float_new(a);
  b_arg = rb_float_new(b);

  alloc_args[0] = type_arg;
  alloc_args[1] = n_arg;
  sized = call_method(cSpline, "alloc", 2, alloc_args);
  if (!NIL_P(sized) && have_data) {
    sized_init_argv[0] = x;
    sized_init_argv[1] = y;
    call_method(sized, "init", 2, sized_init_argv);
    sized_ready = 1;
  }

  alloc_args[0] = type_arg;
  alloc_args[1] = x;
  alloc_args[2] = y;
  active = call_method(cSpline, "alloc", 3, alloc_args);
  if (NIL_P(active) && sized_ready) {
    active = sized;
  }
  if (NIL_P(active)) {
    return;
  }

  empty_x = build_vector(0, data, size, offset);
  one_x = build_monotonic_vector(1, 0, data, size, offset, NULL, NULL);
  strided_x = (n >= 2) ? make_strided_view(x, n, data, size, offset) : Qnil;

  call1(active, "eval", q_arg);
  call1(active, "eval_e", q_arg);
  call1(active, "eval_deriv", q_arg);
  call1(active, "eval_deriv_e", q_arg);
  call1(active, "eval_deriv2", q_arg);
  call1(active, "eval_deriv2_e", q_arg);
  call1(active, "eval", q_array);
  call1(active, "eval", q_vector);
  call2(active, "eval_integ", a_arg, b_arg);
  call2(active, "eval_integ_e", a_arg, b_arg);
  call2(active, "find", x, q_arg);
  call2(active, "accel_find", x, q_arg);
  call2(active, "find", x_long, rb_float_new(hi + 1.0));
  call2(active, "accel_find", x_long, rb_float_new(hi + 1.0));
  call2(active, "find", empty_x, q_arg);
  call2(active, "accel_find", empty_x, q_arg);
  call2(active, "find", one_x, q_arg);
  call2(active, "accel_find", one_x, q_arg);
  if (!NIL_P(strided_x)) {
    call2(active, "find", strided_x, q_arg);
    call2(active, "accel_find", strided_x, q_arg);
  }
  call1(active, "eval", q_arg);
  call0(active, "name");
  call0(active, "min_size");
  call0(active, "info");

  /*
   * An x array whose length differs from the spline size fails the GSL size
   * check before either array is copied. Never pass a y array shorter than
   * the spline size with a matching x: the wrapper takes the length from x
   * and gsl_spline_init copies that many doubles from y.
   */
  if (!NIL_P(x_long)) {
    sized_init_argv[0] = x_long;
    sized_init_argv[1] = y;
    (void)call_method(active, "init", 2, sized_init_argv);
  }
}

static VALUE interp2d_type_arg(unsigned selection)
{
  switch (selection % 5) {
  case 0:
    return INT2FIX(0); /* GSL_INTERP2D_BICUBIC */
  case 1:
    return INT2FIX(1); /* GSL_INTERP2D_BILINEAR */
  case 2:
    return rb_str_new_cstr("bicubic");
  case 3:
    return INT2FIX(7);
  default:
    return rb_str_new_cstr("unknown");
  }
}

static void fuzz_interp2d(size_t xsize, size_t ysize, unsigned type_selection,
                          const uint8_t *data, size_t size, size_t *offset)
{
  double xlo = 0.0;
  double xhi = 0.0;
  double ylo = 0.0;
  double yhi = 0.0;
  size_t zsize = xsize * ysize;
  VALUE type_arg = interp2d_type_arg(type_selection);
  VALUE x = build_monotonic_vector(xsize, 0, data, size, offset, &xlo, &xhi);
  VALUE y = build_monotonic_vector(ysize, 0, data, size, offset, &ylo, &yhi);
  VALUE z = build_vector(zsize, data, size, offset);
  VALUE z_long = build_vector(zsize + 1, data, size, offset);
  VALUE x_long = build_monotonic_vector(xsize + 1, 0, data, size, offset, NULL, NULL);
  VALUE y_long = build_monotonic_vector(ysize + 1, 0, data, size, offset, NULL, NULL);
  VALUE qx_arg;
  VALUE qy_arg;
  VALUE qx_array;
  VALUE qy_array;
  VALUE qx_vector;
  VALUE qy_vector;
  VALUE sized;
  VALUE active;
  VALUE init_args[3];
  VALUE eval_args[5];
  VALUE spline_sized;
  int have_grid = (!NIL_P(x) && !NIL_P(y) && !NIL_P(z));
  int sized_ready = 0;
  int spline_sized_ready = 0;

  qx_arg = rb_float_new(pick_between(xlo, xhi, data, size, offset));
  qy_arg = rb_float_new(pick_between(ylo, yhi, data, size, offset));
  qx_array = build_query_array(xlo, xhi, data, size, offset);
  qy_array = build_query_array(ylo, yhi, data, size, offset);
  qx_vector = build_query_vector(2, xlo, xhi, data, size, offset);
  qy_vector = build_query_vector(2, ylo, yhi, data, size, offset);

  /*
   * Only eval receives mismatched lengths. The init wrappers pass the array
   * lengths to GSL without checking them against the grid, so a mismatch
   * would read past the shorter array instead of raising.
   */
  /* Interp2d: allocate by size, then initialize with full-length arrays. */
  init_args[0] = type_arg;
  init_args[1] = SIZET2NUM(xsize);
  init_args[2] = SIZET2NUM(ysize);
  sized = call_method(cInterp2d, "alloc", 3, init_args);
  if (!NIL_P(sized) && have_grid) {
    init_args[0] = x;
    init_args[1] = y;
    init_args[2] = z;
    call_method(sized, "init", 3, init_args);
    sized_ready = 1;
  }

  /* Interp2d: allocate with arrays directly. */
  active = Qnil;
  if (have_grid) {
    VALUE alloc_args[4];
    alloc_args[0] = type_arg;
    alloc_args[1] = x;
    alloc_args[2] = y;
    alloc_args[3] = z;
    active = call_method(cInterp2d, "alloc", 4, alloc_args);
  }
  if (NIL_P(active) && sized_ready) {
    active = sized;
  }
  if (!NIL_P(active)) {
    eval_args[0] = x;
    eval_args[1] = y;
    eval_args[2] = z;
    eval_args[3] = qx_arg;
    eval_args[4] = qy_arg;
    (void)call_method(active, "eval", 5, eval_args);
    (void)call_method(active, "eval_extrap", 5, eval_args);
    (void)call_method(active, "eval_extrap_e", 5, eval_args);

    eval_args[3] = qx_array;
    eval_args[4] = qy_array;
    (void)call_method(active, "eval", 5, eval_args);
    (void)call_method(active, "eval_extrap", 5, eval_args);
    eval_args[3] = qx_vector;
    eval_args[4] = qy_vector;
    (void)call_method(active, "eval", 5, eval_args);
    call0(active, "info");

    /* Size-mismatch paths: xa, ya, and za lengths differ from the grid. */
    if (!NIL_P(x_long) && !NIL_P(y_long) && !NIL_P(z_long)) {
      eval_args[0] = x;
      eval_args[1] = y;
      eval_args[2] = z_long;
      eval_args[3] = qx_arg;
      eval_args[4] = qy_arg;
      (void)call_method(active, "eval", 5, eval_args);
      eval_args[0] = x_long;
      eval_args[1] = y;
      eval_args[2] = z;
      (void)call_method(active, "eval", 5, eval_args);
      eval_args[0] = x;
      eval_args[1] = y_long;
      eval_args[2] = z;
      (void)call_method(active, "eval", 5, eval_args);
    }
  }

  /* Spline2d: allocate by size, then initialize with full-length arrays. */
  init_args[0] = type_arg;
  init_args[1] = SIZET2NUM(xsize);
  init_args[2] = SIZET2NUM(ysize);
  spline_sized = call_method(cSpline2d, "alloc", 3, init_args);
  if (!NIL_P(spline_sized) && have_grid) {
    init_args[0] = x;
    init_args[1] = y;
    init_args[2] = z;
    call_method(spline_sized, "init", 3, init_args);
    spline_sized_ready = 1;
  }

  /* Spline2d: allocate with arrays directly. */
  active = Qnil;
  if (have_grid) {
    VALUE alloc_args[4];
    alloc_args[0] = type_arg;
    alloc_args[1] = x;
    alloc_args[2] = y;
    alloc_args[3] = z;
    active = call_method(cSpline2d, "alloc", 4, alloc_args);
  }
  if (NIL_P(active) && spline_sized_ready) {
    active = spline_sized;
  }
  if (!NIL_P(active)) {
    eval_args[0] = qx_arg;
    eval_args[1] = qy_arg;
    (void)call_method(active, "eval", 2, eval_args);
    (void)call_method(active, "eval_extrap", 2, eval_args);
    (void)call_method(active, "eval_extrap_e", 2, eval_args);
    eval_args[0] = qx_array;
    eval_args[1] = qy_array;
    (void)call_method(active, "eval", 2, eval_args);
    (void)call_method(active, "eval_extrap", 2, eval_args);
    eval_args[0] = qx_vector;
    eval_args[1] = qy_vector;
    (void)call_method(active, "eval", 2, eval_args);
    call0(active, "info");
  }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  size_t offset = 0;
  size_t n_fft;
  size_t m_fft;
  size_t n_real;
  size_t m_real;
  size_t n_interp;
  size_t xsize;
  size_t ysize;
  int sign;
  unsigned interp_selection;
  unsigned interp2d_selection;

  if (!gsl_fuzz_ruby_ready() || size < 1) {
    return 0;
  }

  n_fft = gsl_fuzz_dim(data, size, &offset, MAX_FFT_N);
  m_fft = gsl_fuzz_dim(data, size, &offset, MAX_FFT_N);
  sign = (gsl_fuzz_u8(data, size, &offset) & 1) != 0 ? 1 : -1;
  n_real = gsl_fuzz_dim(data, size, &offset, MAX_FFT_N);
  m_real = gsl_fuzz_dim(data, size, &offset, MAX_FFT_N);
  n_interp = gsl_fuzz_dim(data, size, &offset, MAX_INTERP_N);
  interp_selection = gsl_fuzz_u8(data, size, &offset);
  xsize = gsl_fuzz_dim(data, size, &offset, MAX_GRID);
  ysize = gsl_fuzz_dim(data, size, &offset, MAX_GRID);
  interp2d_selection = gsl_fuzz_u8(data, size, &offset);

  fuzz_complex_fft(n_fft, m_fft, sign, data, size, &offset);
  fuzz_real_fft(n_real, m_real, data, size, &offset);
  fuzz_interp(n_interp, interp_selection, data, size, &offset);
  fuzz_spline(n_interp, interp_selection, data, size, &offset);
  fuzz_interp2d(xsize, ysize, interp2d_selection, data, size, &offset);
  gsl_fuzz_reset();
  return 0;
}