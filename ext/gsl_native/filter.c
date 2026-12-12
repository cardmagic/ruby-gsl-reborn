/*
 * filter.c
 * Ruby bindings for GSL digital filters (gsl_filter), GSL 2.5+.
 */

#include "gsl_config.h"

#ifdef GSL_2_5_LATER

#include "include/rb_gsl.h"
#include "include/rb_gsl_array.h"

#include <stdint.h>
#include <gsl/gsl_filter.h>

/* gsl_filter_gaussian rejects derivative orders above this. The limit lives
 * in the GSL implementation and is not a public macro. */
#define RB_GSL_FILTER_GAUSSIAN_MAX_ORDER 10

static VALUE mFilter;
static VALUE cGaussian;
static VALUE cMedian;
static VALUE cRMedian;
static VALUE cImpulse;

static ID id_lt;

static void rb_gsl_filter_gaussian_free(void *p)
{
  if (p)
    gsl_filter_gaussian_free((gsl_filter_gaussian_workspace *)p);
}

static void rb_gsl_filter_median_free(void *p)
{
  if (p)
    gsl_filter_median_free((gsl_filter_median_workspace *)p);
}

static void rb_gsl_filter_rmedian_free(void *p)
{
  if (p)
    gsl_filter_rmedian_free((gsl_filter_rmedian_workspace *)p);
}

static void rb_gsl_filter_impulse_free(void *p)
{
  if (p)
    gsl_filter_impulse_free((gsl_filter_impulse_workspace *)p);
}

static const rb_data_type_t gsl_filter_gaussian_data_type = {
  .wrap_struct_name = "GSL::Filter::Gaussian",
  .function = {
    .dmark = NULL,
    .dfree = rb_gsl_filter_gaussian_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static const rb_data_type_t gsl_filter_median_data_type = {
  .wrap_struct_name = "GSL::Filter::Median",
  .function = {
    .dmark = NULL,
    .dfree = rb_gsl_filter_median_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static const rb_data_type_t gsl_filter_rmedian_data_type = {
  .wrap_struct_name = "GSL::Filter::RMedian",
  .function = {
    .dmark = NULL,
    .dfree = rb_gsl_filter_rmedian_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static const rb_data_type_t gsl_filter_impulse_data_type = {
  .wrap_struct_name = "GSL::Filter::Impulse",
  .function = {
    .dmark = NULL,
    .dfree = rb_gsl_filter_impulse_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static size_t rb_filter_size_arg(VALUE v, const char *name, int must_be_positive)
{
  size_t n;

  if (NIL_P(v))
    rb_raise(rb_eArgError, "%s is nil", name);
  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "%s must be an Integer", name);
  if (RTEST(rb_funcall(v, id_lt, 1, INT2FIX(0))))
    rb_raise(rb_eArgError, "%s must be non-negative", name);

  n = NUM2SIZET(v);
  if (must_be_positive && n == 0)
    rb_raise(rb_eArgError, "%s must be positive", name);
  return n;
}

static size_t rb_filter_odd_window(VALUE v)
{
  size_t k = rb_filter_size_arg(v, "window size", 1);
  if ((k % 2) == 0)
    rb_raise(rb_eArgError, "window size must be odd (got %zu)", k);
  return k;
}

static gsl_filter_end_t rb_filter_endtype(VALUE v)
{
  int end;

  if (NIL_P(v))
    rb_raise(rb_eArgError, "end type is nil");
  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "end type must be an Integer");

  end = NUM2INT(v);
  switch (end) {
  case GSL_FILTER_END_PADZERO:
  case GSL_FILTER_END_PADVALUE:
  case GSL_FILTER_END_TRUNCATE:
    return (gsl_filter_end_t)end;
  default:
    rb_raise(rb_eArgError, "invalid filter end type %d", end);
  }
}

static gsl_filter_scale_t rb_filter_scale(VALUE v)
{
  int scale;

  if (NIL_P(v))
    rb_raise(rb_eArgError, "scale type is nil");
  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "scale type must be an Integer");

  scale = NUM2INT(v);
  switch (scale) {
  case GSL_FILTER_SCALE_MAD:
  case GSL_FILTER_SCALE_IQR:
  case GSL_FILTER_SCALE_SN:
  case GSL_FILTER_SCALE_QN:
    return (gsl_filter_scale_t)scale;
  default:
    rb_raise(rb_eArgError, "invalid filter scale type %d", scale);
  }
}

static double rb_filter_positive(VALUE v, const char *name)
{
  double x;

  if (NIL_P(v))
    rb_raise(rb_eArgError, "%s is nil", name);
  x = NUM2DBL(v);
  if (!(x > 0.0))
    rb_raise(rb_eArgError, "%s must be positive", name);
  return x;
}

static size_t rb_filter_order(VALUE v)
{
  size_t order = rb_filter_size_arg(v, "order", 0);
  if (order > RB_GSL_FILTER_GAUSSIAN_MAX_ORDER)
    rb_raise(rb_eArgError, "Gaussian derivative order must be between 0 and %d",
             RB_GSL_FILTER_GAUSSIAN_MAX_ORDER);
  return order;
}

static int rb_filter_normalize_flag(VALUE v)
{
  if (v == Qtrue)
    return 1;
  if (v == Qfalse)
    return 0;
  if (NIL_P(v))
    rb_raise(rb_eArgError, "normalize is nil");
  if (RB_INTEGER_TYPE_P(v))
    return NUM2INT(v) != 0;
  rb_raise(rb_eTypeError, "normalize must be true or false");
  return 0;
}

static VALUE rb_filter_bind(VALUE obj, VALUE klass, int *argc, VALUE *argv)
{
  VALUE ws;

  if (rb_obj_is_kind_of(obj, klass))
    return obj;
  if (*argc < 1)
    rb_raise(rb_eArgError, "too few arguments");

  ws = argv[*argc - 1];
  if (!rb_obj_is_kind_of(ws, klass))
    rb_raise(rb_eTypeError, "wrong argument type %s (%s expected)",
             rb_class2name(CLASS_OF(ws)), rb_class2name(klass));
  *argc -= 1;
  return ws;
}

static gsl_vector *rb_filter_vector(VALUE *obj)
{
  gsl_vector *v = NULL;

  if (NIL_P(*obj))
    rb_raise(rb_eArgError, "vector is nil");
  Data_Get_Vector(*obj, v);
  if (v == NULL)
    rb_raise(rb_eArgError, "vector is NULL");
  return v;
}

static gsl_vector_int *rb_filter_vector_int(VALUE *obj)
{
  gsl_vector_int *v = NULL;

  if (NIL_P(*obj))
    rb_raise(rb_eArgError, "integer vector is nil");
  CHECK_VECTOR_INT(*obj);
  if (VECTOR_INT_VIEW_P(*obj))
    v = &((gsl_vector_int_view *)RTYPEDDATA_DATA(*obj))->vector;
  else
    TypedData_Get_Struct(*obj, gsl_vector_int, &gsl_vector_int_data_type, v);
  if (v == NULL)
    rb_raise(rb_eArgError, "integer vector is NULL");
  return v;
}

static VALUE rb_filter_make_vector(size_t n)
{
  gsl_vector *v = gsl_vector_alloc(n);
  if (v == NULL)
    rb_raise(rb_eNoMemError, "gsl_vector_alloc failed");
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
}

static VALUE rb_filter_make_vector_int(size_t n)
{
  gsl_vector_int *v = gsl_vector_int_alloc(n);
  if (v == NULL)
    rb_raise(rb_eNoMemError, "gsl_vector_int_alloc failed");
  return TypedData_Wrap_Struct(cgsl_vector_int, &gsl_vector_int_data_type, v);
}

static void rb_filter_same_length(const gsl_vector *x, const gsl_vector *y, const char *name)
{
  if (x->size != y->size)
    rb_raise(rb_eArgError, "%s length %zu does not match input length %zu",
             name, y->size, x->size);
}

static void rb_filter_check(int status, const char *what)
{
  if (status != GSL_SUCCESS)
    rb_raise(rb_eRuntimeError, "%s failed: %s", what, gsl_strerror(status));
}

static gsl_filter_gaussian_workspace *rb_filter_gaussian_workspace(VALUE obj)
{
  gsl_filter_gaussian_workspace *w = NULL;

  if (NIL_P(obj))
    rb_raise(rb_eArgError, "workspace is nil");
  TypedData_Get_Struct(obj, gsl_filter_gaussian_workspace, &gsl_filter_gaussian_data_type, w);
  if (w == NULL)
    rb_raise(rb_eRuntimeError, "NULL Gaussian filter workspace");
  return w;
}

static gsl_filter_median_workspace *rb_filter_median_workspace(VALUE obj)
{
  gsl_filter_median_workspace *w = NULL;

  if (NIL_P(obj))
    rb_raise(rb_eArgError, "workspace is nil");
  TypedData_Get_Struct(obj, gsl_filter_median_workspace, &gsl_filter_median_data_type, w);
  if (w == NULL || w->movstat_workspace_p == NULL)
    rb_raise(rb_eRuntimeError, "NULL median filter workspace");
  return w;
}

static gsl_filter_rmedian_workspace *rb_filter_rmedian_workspace(VALUE obj)
{
  gsl_filter_rmedian_workspace *w = NULL;

  if (NIL_P(obj))
    rb_raise(rb_eArgError, "workspace is nil");
  TypedData_Get_Struct(obj, gsl_filter_rmedian_workspace, &gsl_filter_rmedian_data_type, w);
  if (w == NULL)
    rb_raise(rb_eRuntimeError, "NULL recursive median filter workspace");
  return w;
}

static gsl_filter_impulse_workspace *rb_filter_impulse_workspace(VALUE obj)
{
  gsl_filter_impulse_workspace *w = NULL;

  if (NIL_P(obj))
    rb_raise(rb_eArgError, "workspace is nil");
  TypedData_Get_Struct(obj, gsl_filter_impulse_workspace, &gsl_filter_impulse_data_type, w);
  if (w == NULL || w->movstat_workspace_p == NULL)
    rb_raise(rb_eRuntimeError, "NULL impulse filter workspace");
  return w;
}

static VALUE rb_filter_gaussian_alloc(VALUE klass, VALUE kk)
{
  size_t k = rb_filter_odd_window(kk);
  gsl_filter_gaussian_workspace *w = gsl_filter_gaussian_alloc(k);

  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_filter_gaussian_alloc failed");
  return TypedData_Wrap_Struct(klass, &gsl_filter_gaussian_data_type, w);
}

static VALUE rb_filter_median_alloc(VALUE klass, VALUE kk)
{
  size_t k = rb_filter_odd_window(kk);
  gsl_filter_median_workspace *w = gsl_filter_median_alloc(k);

  if (w == NULL || w->movstat_workspace_p == NULL)
    rb_raise(rb_eNoMemError, "gsl_filter_median_alloc failed");
  return TypedData_Wrap_Struct(klass, &gsl_filter_median_data_type, w);
}

static VALUE rb_filter_rmedian_alloc(VALUE klass, VALUE kk)
{
  size_t k = rb_filter_odd_window(kk);
  gsl_filter_rmedian_workspace *w = gsl_filter_rmedian_alloc(k);

  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_filter_rmedian_alloc failed");
  return TypedData_Wrap_Struct(klass, &gsl_filter_rmedian_data_type, w);
}

static VALUE rb_filter_impulse_alloc(VALUE klass, VALUE kk)
{
  size_t k = rb_filter_odd_window(kk);
  gsl_filter_impulse_workspace *w = gsl_filter_impulse_alloc(k);

  if (w == NULL || w->movstat_workspace_p == NULL)
    rb_raise(rb_eNoMemError, "gsl_filter_impulse_alloc failed");
  return TypedData_Wrap_Struct(klass, &gsl_filter_impulse_data_type, w);
}

static VALUE rb_filter_gaussian_size(VALUE obj)
{
  return SIZET2NUM(rb_filter_gaussian_workspace(obj)->K);
}

static VALUE rb_filter_median_size(VALUE obj)
{
  return SIZET2NUM(rb_filter_median_workspace(obj)->movstat_workspace_p->K);
}

static VALUE rb_filter_rmedian_size(VALUE obj)
{
  return SIZET2NUM(rb_filter_rmedian_workspace(obj)->K);
}

static VALUE rb_filter_impulse_size(VALUE obj)
{
  return SIZET2NUM(rb_filter_impulse_workspace(obj)->movstat_workspace_p->K);
}

static VALUE rb_filter_output(const gsl_vector *x, VALUE given, gsl_vector **out, const char *name)
{
  if (NIL_P(given)) {
    VALUE yv = rb_filter_make_vector(x->size);
    *out = rb_filter_vector(&yv);
    return yv;
  }
  *out = rb_filter_vector(&given);
  rb_filter_same_length(x, *out, name);
  return given;
}

static VALUE rb_filter_gaussian_apply(int argc, VALUE *argv, VALUE obj)
{
  VALUE self, xv, yv;
  gsl_filter_gaussian_workspace *w;
  gsl_filter_end_t end;
  gsl_vector *x, *y;
  double alpha;
  size_t order;
  int status;

  self = rb_filter_bind(obj, cGaussian, &argc, argv);
  if (argc != 4 && argc != 5)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 4 or 5)", argc);

  w = rb_filter_gaussian_workspace(self);
  end = rb_filter_endtype(argv[0]);
  alpha = rb_filter_positive(argv[1], "alpha");
  order = rb_filter_order(argv[2]);
  xv = argv[3];
  x = rb_filter_vector(&xv);
  yv = (argc == 5) ? argv[4] : Qnil;
  yv = rb_filter_output(x, yv, &y, "output");

  status = gsl_filter_gaussian(end, alpha, order, x, y, w);
  rb_filter_check(status, "gaussian");
  RB_GC_GUARD(xv);
  RB_GC_GUARD(yv);
  return yv;
}

static VALUE rb_filter_gaussian_kernel(int argc, VALUE *argv, VALUE module)
{
  double alpha;
  size_t order;
  int normalize = 1;
  gsl_vector *kernel;
  VALUE kv;
  int status;

  (void)module;
  if (argc < 3 || argc > 4)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 3 or 4)", argc);

  alpha = rb_filter_positive(argv[0], "alpha");
  order = rb_filter_order(argv[1]);
  if (argc == 4)
    normalize = rb_filter_normalize_flag(argv[3]);

  if (RB_INTEGER_TYPE_P(argv[2])) {
    size_t n = rb_filter_size_arg(argv[2], "kernel length", 1);
    kv = rb_filter_make_vector(n);
  } else {
    kv = argv[2];
    kernel = rb_filter_vector(&kv);
    if (kernel->size == 0)
      rb_raise(rb_eArgError, "kernel length must be positive");
  }

  kernel = rb_filter_vector(&kv);
  status = gsl_filter_gaussian_kernel(alpha, order, normalize, kernel);
  rb_filter_check(status, "gaussian_kernel");
  RB_GC_GUARD(kv);
  return kv;
}

static VALUE rb_filter_median_apply(int argc, VALUE *argv, VALUE obj)
{
  VALUE self, xv, yv;
  gsl_filter_median_workspace *w;
  gsl_vector *x, *y;
  int status;

  self = rb_filter_bind(obj, cMedian, &argc, argv);
  if (argc != 2 && argc != 3)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 2 or 3)", argc);

  w = rb_filter_median_workspace(self);
  xv = argv[1];
  x = rb_filter_vector(&xv);
  yv = (argc == 3) ? argv[2] : Qnil;
  yv = rb_filter_output(x, yv, &y, "output");

  status = gsl_filter_median(rb_filter_endtype(argv[0]), x, y, w);
  rb_filter_check(status, "median");
  RB_GC_GUARD(xv);
  RB_GC_GUARD(yv);
  return yv;
}

static VALUE rb_filter_rmedian_apply(int argc, VALUE *argv, VALUE obj)
{
  VALUE self, xv, yv;
  gsl_filter_rmedian_workspace *w;
  gsl_vector *x, *y;
  int status;

  self = rb_filter_bind(obj, cRMedian, &argc, argv);
  if (argc != 2 && argc != 3)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 2 or 3)", argc);

  w = rb_filter_rmedian_workspace(self);
  xv = argv[1];
  x = rb_filter_vector(&xv);
  yv = (argc == 3) ? argv[2] : Qnil;
  yv = rb_filter_output(x, yv, &y, "output");

  status = gsl_filter_rmedian(rb_filter_endtype(argv[0]), x, y, w);
  rb_filter_check(status, "rmedian");
  RB_GC_GUARD(xv);
  RB_GC_GUARD(yv);
  return yv;
}

static VALUE rb_filter_impulse_apply(int argc, VALUE *argv, VALUE obj)
{
  VALUE self, xv, yv, medv, sigv, iv;
  gsl_filter_impulse_workspace *w;
  gsl_filter_end_t end;
  gsl_filter_scale_t scale;
  gsl_vector *x, *y, *xmedian, *xsigma;
  gsl_vector_int *ioutlier;
  double t;
  size_t noutlier = 0;
  int status;

  self = rb_filter_bind(obj, cImpulse, &argc, argv);
  if (argc != 4 && argc != 8)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 4 or 8)", argc);

  w = rb_filter_impulse_workspace(self);
  end = rb_filter_endtype(argv[0]);
  scale = rb_filter_scale(argv[1]);
  if (NIL_P(argv[2]))
    rb_raise(rb_eArgError, "threshold t is nil");
  t = NUM2DBL(argv[2]);
  if (!(t >= 0.0))
    rb_raise(rb_eArgError, "threshold t must be non-negative");

  xv = argv[3];
  x = rb_filter_vector(&xv);

  if (argc == 8) {
    yv = argv[4];
    medv = argv[5];
    sigv = argv[6];
    iv = argv[7];
    y = rb_filter_vector(&yv);
    xmedian = rb_filter_vector(&medv);
    xsigma = rb_filter_vector(&sigv);
    ioutlier = rb_filter_vector_int(&iv);
    rb_filter_same_length(x, y, "output");
    rb_filter_same_length(x, xmedian, "median output");
    rb_filter_same_length(x, xsigma, "scale output");
    if (ioutlier->size != x->size)
      rb_raise(rb_eArgError, "outlier mask length %zu does not match input length %zu",
               ioutlier->size, x->size);
  } else {
    yv = rb_filter_make_vector(x->size);
    medv = rb_filter_make_vector(x->size);
    sigv = rb_filter_make_vector(x->size);
    iv = rb_filter_make_vector_int(x->size);
    y = rb_filter_vector(&yv);
    xmedian = rb_filter_vector(&medv);
    xsigma = rb_filter_vector(&sigv);
    ioutlier = rb_filter_vector_int(&iv);
  }

  status = gsl_filter_impulse(end, scale, t, x, y, xmedian, xsigma, &noutlier, ioutlier, w);
  rb_filter_check(status, "impulse");

  RB_GC_GUARD(xv);
  RB_GC_GUARD(yv);
  RB_GC_GUARD(medv);
  RB_GC_GUARD(sigv);
  RB_GC_GUARD(iv);

  return rb_ary_new_from_args(5, yv, medv, sigv, SIZET2NUM(noutlier), iv);
}

void Init_gsl_filter(VALUE module)
{
  id_lt = rb_intern("<");

  mFilter = rb_define_module_under(module, "Filter");
  cGaussian = rb_define_class_under(mFilter, "Gaussian", cGSL_Object);
  cMedian = rb_define_class_under(mFilter, "Median", cGSL_Object);
  cRMedian = rb_define_class_under(mFilter, "RMedian", cGSL_Object);
  cImpulse = rb_define_class_under(mFilter, "Impulse", cGSL_Object);

  rb_define_const(mFilter, "END_PADZERO", INT2FIX(GSL_FILTER_END_PADZERO));
  rb_define_const(mFilter, "END_PADVALUE", INT2FIX(GSL_FILTER_END_PADVALUE));
  rb_define_const(mFilter, "END_TRUNCATE", INT2FIX(GSL_FILTER_END_TRUNCATE));
  rb_define_const(mFilter, "SCALE_MAD", INT2FIX(GSL_FILTER_SCALE_MAD));
  rb_define_const(mFilter, "SCALE_IQR", INT2FIX(GSL_FILTER_SCALE_IQR));
  rb_define_const(mFilter, "SCALE_SN", INT2FIX(GSL_FILTER_SCALE_SN));
  rb_define_const(mFilter, "SCALE_QN", INT2FIX(GSL_FILTER_SCALE_QN));
  rb_define_const(mFilter, "GAUSSIAN_MAX_ORDER", INT2FIX(RB_GSL_FILTER_GAUSSIAN_MAX_ORDER));

  rb_define_singleton_method(cGaussian, "alloc", rb_filter_gaussian_alloc, 1);
  rb_define_method(cGaussian, "size", rb_filter_gaussian_size, 0);
  rb_define_method(cGaussian, "apply", rb_filter_gaussian_apply, -1);
  rb_define_singleton_method(cGaussian, "apply", rb_filter_gaussian_apply, -1);

  rb_define_module_function(mFilter, "gaussian_kernel", rb_filter_gaussian_kernel, -1);

  rb_define_singleton_method(cMedian, "alloc", rb_filter_median_alloc, 1);
  rb_define_method(cMedian, "size", rb_filter_median_size, 0);
  rb_define_method(cMedian, "apply", rb_filter_median_apply, -1);
  rb_define_singleton_method(cMedian, "apply", rb_filter_median_apply, -1);

  rb_define_singleton_method(cRMedian, "alloc", rb_filter_rmedian_alloc, 1);
  rb_define_method(cRMedian, "size", rb_filter_rmedian_size, 0);
  rb_define_method(cRMedian, "apply", rb_filter_rmedian_apply, -1);
  rb_define_singleton_method(cRMedian, "apply", rb_filter_rmedian_apply, -1);

  rb_define_singleton_method(cImpulse, "alloc", rb_filter_impulse_alloc, 1);
  rb_define_method(cImpulse, "size", rb_filter_impulse_size, 0);
  rb_define_method(cImpulse, "apply", rb_filter_impulse_apply, -1);
  rb_define_singleton_method(cImpulse, "apply", rb_filter_impulse_apply, -1);
}

#endif /* GSL_2_5_LATER */
