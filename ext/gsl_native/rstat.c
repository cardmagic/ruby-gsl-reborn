/*
 * rstat.c
 * Ruby bindings for GSL running statistics (gsl_rstat, gsl_wrstat).
 *
 * GSL::RStat and GSL::RStat::Quantile require GSL 2.2.
 * GSL::RStat#norm requires GSL 2.8.
 * gsl_rstat_alloc2, quantile, mad, mad0, cdf, merge, and GSL::WRStat
 * require GSL 2.9.
 */

#include "gsl_config.h"

#ifdef GSL_2_2_LATER

#include "include/rb_gsl.h"
#include "include/rb_gsl_array.h"

#include <gsl/gsl_rstat.h>

#ifdef GSL_2_9_LATER
#include <gsl/gsl_wrstat.h>
#endif

/* GSL rejects a KLL accuracy parameter below this. */
#define RB_GSL_RSTAT_MIN_K 8

static VALUE cRStat;
static VALUE cRQuantile;

#ifdef GSL_2_9_LATER
static VALUE cWRStat;
#endif

static void rb_rstat_free(void *p)
{
  if (p)
    gsl_rstat_free((gsl_rstat_workspace *)p);
}

static const rb_data_type_t gsl_rstat_workspace_data_type = {
  .wrap_struct_name = "GSL::RStat",
  .function = {
    .dmark = NULL,
    .dfree = rb_rstat_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static void rb_rquantile_free(void *p)
{
  if (p)
    gsl_rstat_quantile_free((gsl_rstat_quantile_workspace *)p);
}

static const rb_data_type_t gsl_rstat_quantile_workspace_data_type = {
  .wrap_struct_name = "GSL::RStat::Quantile",
  .function = {
    .dmark = NULL,
    .dfree = rb_rquantile_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static gsl_rstat_workspace *rb_rstat_workspace(VALUE obj)
{
  gsl_rstat_workspace *w = NULL;

  if (!rb_obj_is_kind_of(obj, cRStat))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::RStat expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, gsl_rstat_workspace, &gsl_rstat_workspace_data_type, w);
  if (w == NULL)
    rb_raise(rb_eRuntimeError, "NULL running-statistics workspace");
  return w;
}

static gsl_rstat_quantile_workspace *rb_rquantile_workspace(VALUE obj)
{
  gsl_rstat_quantile_workspace *w = NULL;

  if (!rb_obj_is_kind_of(obj, cRQuantile))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::RStat::Quantile expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, gsl_rstat_quantile_workspace,
                       &gsl_rstat_quantile_workspace_data_type, w);
  if (w == NULL)
    rb_raise(rb_eRuntimeError, "NULL quantile workspace");
  return w;
}

static void rb_rstat_check(int status, const char *what)
{
  if (status != GSL_SUCCESS)
    rb_raise(rb_eRuntimeError, "%s failed: %s", what, gsl_strerror(status));
}

static double rb_rstat_finite(VALUE v, const char *name)
{
  double x;

  if (!rb_obj_is_kind_of(v, rb_cNumeric))
    rb_raise(rb_eTypeError, "%s must be a number", name);
  Need_Float(v);
  x = NUM2DBL(v);
  if (!gsl_finite(x))
    rb_raise(rb_eArgError, "%s must be finite", name);
  return x;
}

static void rb_rstat_require_samples(const gsl_rstat_workspace *w, const char *what)
{
  if (gsl_rstat_n(w) == 0)
    rb_raise(rb_eArgError, "%s needs at least one sample", what);
}

static VALUE rb_rstat_alloc(VALUE klass)
{
  gsl_rstat_workspace *w = gsl_rstat_alloc();

  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_rstat_alloc failed");
  return TypedData_Wrap_Struct(klass, &gsl_rstat_workspace_data_type, w);
}

static void rb_rstat_add_one(gsl_rstat_workspace *w, double x)
{
  rb_rstat_check(gsl_rstat_add(x, w), "gsl_rstat_add");
}

static VALUE rb_rstat_add(VALUE obj, VALUE x)
{
  gsl_rstat_workspace *w = rb_rstat_workspace(obj);

  if (VECTOR_P(x)) {
    gsl_vector *v = NULL;
    size_t i;

    Data_Get_Vector(x, v);
    if (v == NULL)
      rb_raise(rb_eArgError, "vector is NULL");
    for (i = 0; i < v->size; i++) {
      if (!gsl_finite(gsl_vector_get(v, i)))
        rb_raise(rb_eArgError, "sample must be finite");
    }
    for (i = 0; i < v->size; i++) {
      rb_rstat_add_one(w, gsl_vector_get(v, i));
      RB_GSL_CHECK_INTS(i);
    }
  } else {
    rb_rstat_add_one(w, rb_rstat_finite(x, "sample"));
  }
  return obj;
}

static VALUE rb_rstat_n(VALUE obj)
{
  return SIZET2NUM(gsl_rstat_n(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_min(VALUE obj)
{
  return rb_float_new(gsl_rstat_min(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_max(VALUE obj)
{
  return rb_float_new(gsl_rstat_max(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_mean(VALUE obj)
{
  return rb_float_new(gsl_rstat_mean(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_variance(VALUE obj)
{
  return rb_float_new(gsl_rstat_variance(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_sd(VALUE obj)
{
  return rb_float_new(gsl_rstat_sd(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_sd_mean(VALUE obj)
{
  return rb_float_new(gsl_rstat_sd_mean(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_rms(VALUE obj)
{
  return rb_float_new(gsl_rstat_rms(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_skew(VALUE obj)
{
  return rb_float_new(gsl_rstat_skew(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_kurtosis(VALUE obj)
{
  return rb_float_new(gsl_rstat_kurtosis(rb_rstat_workspace(obj)));
}

static VALUE rb_rstat_median(VALUE obj)
{
  gsl_rstat_workspace *w = rb_rstat_workspace(obj);

  rb_rstat_require_samples(w, "median");
  return rb_float_new(gsl_rstat_median(w));
}

static VALUE rb_rstat_reset(VALUE obj)
{
  rb_rstat_check(gsl_rstat_reset(rb_rstat_workspace(obj)), "gsl_rstat_reset");
  return obj;
}

#ifdef GSL_2_8_LATER
static VALUE rb_rstat_norm(VALUE obj)
{
  return rb_float_new(gsl_rstat_norm(rb_rstat_workspace(obj)));
}
#endif

#ifdef GSL_2_9_LATER
static size_t rb_rstat_accuracy(VALUE v)
{
  size_t k;

  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "accuracy parameter must be an Integer");
  if (RTEST(rb_funcall(v, rb_intern("<"), 1, INT2FIX(0))))
    rb_raise(rb_eArgError, "accuracy parameter must be non-negative");
  k = NUM2SIZET(v);
  if (k < RB_GSL_RSTAT_MIN_K)
    rb_raise(rb_eArgError, "accuracy parameter must be at least %d (got %zu)",
             RB_GSL_RSTAT_MIN_K, k);
  return k;
}

static VALUE rb_rstat_alloc2(VALUE klass, VALUE k)
{
  gsl_rstat_workspace *w = gsl_rstat_alloc2(rb_rstat_accuracy(k));

  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_rstat_alloc2 failed");
  return TypedData_Wrap_Struct(klass, &gsl_rstat_workspace_data_type, w);
}

static VALUE rb_rstat_quantile(VALUE obj, VALUE p)
{
  gsl_rstat_workspace *w = rb_rstat_workspace(obj);
  double prob = rb_rstat_finite(p, "probability");

  rb_rstat_require_samples(w, "quantile");
  if (prob < 0.0 || prob > 1.0)
    rb_raise(rb_eArgError, "probability must be in [0, 1]");
  return rb_float_new(gsl_rstat_quantile(prob, w));
}

static VALUE rb_rstat_mad0(VALUE obj)
{
  gsl_rstat_workspace *w = rb_rstat_workspace(obj);

  rb_rstat_require_samples(w, "mad0");
  return rb_float_new(gsl_rstat_mad0(w));
}

static VALUE rb_rstat_mad(VALUE obj)
{
  gsl_rstat_workspace *w = rb_rstat_workspace(obj);

  rb_rstat_require_samples(w, "mad");
  return rb_float_new(gsl_rstat_mad(w));
}

static VALUE rb_rstat_cdf(VALUE obj, VALUE x)
{
  gsl_rstat_workspace *w = rb_rstat_workspace(obj);

  rb_rstat_require_samples(w, "cdf");
  return rb_float_new(gsl_rstat_cdf(rb_rstat_finite(x, "sample"), w));
}

static VALUE rb_rstat_merge(VALUE obj, VALUE other)
{
  gsl_rstat_workspace *dest = rb_rstat_workspace(obj);
  gsl_rstat_workspace *src = rb_rstat_workspace(other);

  if (src == dest)
    rb_raise(rb_eArgError, "cannot merge a workspace into itself");
  if (src->k != dest->k)
    rb_raise(rb_eArgError, "workspaces must use the same accuracy parameter");
  rb_rstat_check(gsl_rstat_merge(src, dest), "gsl_rstat_merge");
  return obj;
}
#endif

static VALUE rb_rquantile_alloc(VALUE klass, VALUE p)
{
  double prob = rb_rstat_finite(p, "probability");
  gsl_rstat_quantile_workspace *w;

  /* The P^2 markers are undefined at the endpoints. */
  if (!(prob > 0.0 && prob < 1.0))
    rb_raise(rb_eArgError, "probability must be in (0, 1)");
  w = gsl_rstat_quantile_alloc(prob);
  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_rstat_quantile_alloc failed");
  return TypedData_Wrap_Struct(klass, &gsl_rstat_quantile_workspace_data_type, w);
}

static void rb_rquantile_add_one(gsl_rstat_quantile_workspace *w, double x)
{
  rb_rstat_check(gsl_rstat_quantile_add(x, w), "gsl_rstat_quantile_add");
}

static VALUE rb_rquantile_add(VALUE obj, VALUE x)
{
  gsl_rstat_quantile_workspace *w = rb_rquantile_workspace(obj);

  if (VECTOR_P(x)) {
    gsl_vector *v = NULL;
    size_t i;

    Data_Get_Vector(x, v);
    if (v == NULL)
      rb_raise(rb_eArgError, "vector is NULL");
    for (i = 0; i < v->size; i++) {
      if (!gsl_finite(gsl_vector_get(v, i)))
        rb_raise(rb_eArgError, "sample must be finite");
    }
    for (i = 0; i < v->size; i++) {
      rb_rquantile_add_one(w, gsl_vector_get(v, i));
      RB_GSL_CHECK_INTS(i);
    }
  } else {
    rb_rquantile_add_one(w, rb_rstat_finite(x, "sample"));
  }
  return obj;
}

static VALUE rb_rquantile_get(VALUE obj)
{
  gsl_rstat_quantile_workspace *w = rb_rquantile_workspace(obj);

  if (w->n == 0)
    rb_raise(rb_eArgError, "quantile needs at least one sample");
  return rb_float_new(gsl_rstat_quantile_get(w));
}

static VALUE rb_rquantile_reset(VALUE obj)
{
  rb_rstat_check(gsl_rstat_quantile_reset(rb_rquantile_workspace(obj)),
                 "gsl_rstat_quantile_reset");
  return obj;
}

static VALUE rb_rquantile_n(VALUE obj)
{
  return SIZET2NUM(rb_rquantile_workspace(obj)->n);
}

#ifdef GSL_2_9_LATER

static void rb_wrstat_free(void *p)
{
  if (p)
    gsl_wrstat_free((gsl_wrstat_workspace *)p);
}

static const rb_data_type_t gsl_wrstat_workspace_data_type = {
  .wrap_struct_name = "GSL::WRStat",
  .function = {
    .dmark = NULL,
    .dfree = rb_wrstat_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static gsl_wrstat_workspace *rb_wrstat_workspace(VALUE obj)
{
  gsl_wrstat_workspace *w = NULL;

  if (!rb_obj_is_kind_of(obj, cWRStat))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::WRStat expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, gsl_wrstat_workspace, &gsl_wrstat_workspace_data_type, w);
  if (w == NULL)
    rb_raise(rb_eRuntimeError, "NULL weighted running-statistics workspace");
  return w;
}

static void rb_wrstat_require_samples(const gsl_wrstat_workspace *w, const char *what)
{
  if (gsl_wrstat_n(w) == 0)
    rb_raise(rb_eArgError, "%s needs at least one sample", what);
}

static VALUE rb_wrstat_alloc(VALUE klass)
{
  gsl_wrstat_workspace *w = gsl_wrstat_alloc();

  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_wrstat_alloc failed");
  return TypedData_Wrap_Struct(klass, &gsl_wrstat_workspace_data_type, w);
}

static VALUE rb_wrstat_alloc2(VALUE klass, VALUE k)
{
  gsl_wrstat_workspace *w = gsl_wrstat_alloc2(rb_rstat_accuracy(k));

  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_wrstat_alloc2 failed");
  return TypedData_Wrap_Struct(klass, &gsl_wrstat_workspace_data_type, w);
}

static VALUE rb_wrstat_add(VALUE obj, VALUE weight, VALUE x)
{
  gsl_wrstat_workspace *w = rb_wrstat_workspace(obj);
  double wt = rb_rstat_finite(weight, "weight");

  if (!(wt >= 0.0))
    rb_raise(rb_eArgError, "weight must be non-negative");
  rb_rstat_check(gsl_wrstat_add(wt, rb_rstat_finite(x, "sample"), w), "gsl_wrstat_add");
  return obj;
}

static VALUE rb_wrstat_n(VALUE obj)
{
  return SIZET2NUM(gsl_wrstat_n(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_min(VALUE obj)
{
  return rb_float_new(gsl_wrstat_min(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_max(VALUE obj)
{
  return rb_float_new(gsl_wrstat_max(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_mean(VALUE obj)
{
  return rb_float_new(gsl_wrstat_mean(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_variance(VALUE obj)
{
  return rb_float_new(gsl_wrstat_variance(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_sd(VALUE obj)
{
  return rb_float_new(gsl_wrstat_sd(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_rms(VALUE obj)
{
  return rb_float_new(gsl_wrstat_rms(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_norm(VALUE obj)
{
  return rb_float_new(gsl_wrstat_norm(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_sd_mean(VALUE obj)
{
  return rb_float_new(gsl_wrstat_sd_mean(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_skew(VALUE obj)
{
  return rb_float_new(gsl_wrstat_skew(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_kurtosis(VALUE obj)
{
  return rb_float_new(gsl_wrstat_kurtosis(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_neff(VALUE obj)
{
  return rb_float_new(gsl_wrstat_neff(rb_wrstat_workspace(obj)));
}

static VALUE rb_wrstat_median(VALUE obj)
{
  gsl_wrstat_workspace *w = rb_wrstat_workspace(obj);

  rb_wrstat_require_samples(w, "median");
  return rb_float_new(gsl_wrstat_median(w));
}

static VALUE rb_wrstat_quantile(VALUE obj, VALUE p)
{
  gsl_wrstat_workspace *w = rb_wrstat_workspace(obj);
  double prob = rb_rstat_finite(p, "probability");

  rb_wrstat_require_samples(w, "quantile");
  if (prob < 0.0 || prob > 1.0)
    rb_raise(rb_eArgError, "probability must be in [0, 1]");
  return rb_float_new(gsl_wrstat_quantile(prob, w));
}

static VALUE rb_wrstat_mad0(VALUE obj)
{
  gsl_wrstat_workspace *w = rb_wrstat_workspace(obj);

  rb_wrstat_require_samples(w, "mad0");
  return rb_float_new(gsl_wrstat_mad0(w));
}

static VALUE rb_wrstat_mad(VALUE obj)
{
  gsl_wrstat_workspace *w = rb_wrstat_workspace(obj);

  rb_wrstat_require_samples(w, "mad");
  return rb_float_new(gsl_wrstat_mad(w));
}

static VALUE rb_wrstat_cdf(VALUE obj, VALUE x)
{
  gsl_wrstat_workspace *w = rb_wrstat_workspace(obj);

  rb_wrstat_require_samples(w, "cdf");
  return rb_float_new(gsl_wrstat_cdf(rb_rstat_finite(x, "sample"), w));
}

static VALUE rb_wrstat_merge(VALUE obj, VALUE other)
{
  gsl_wrstat_workspace *dest = rb_wrstat_workspace(obj);
  gsl_wrstat_workspace *src = rb_wrstat_workspace(other);

  if (src == dest)
    rb_raise(rb_eArgError, "cannot merge a workspace into itself");
  if (src->k != dest->k)
    rb_raise(rb_eArgError, "workspaces must use the same accuracy parameter");
  rb_rstat_check(gsl_wrstat_merge(src, dest), "gsl_wrstat_merge");
  return obj;
}

static VALUE rb_wrstat_reset(VALUE obj)
{
  rb_rstat_check(gsl_wrstat_reset(rb_wrstat_workspace(obj)), "gsl_wrstat_reset");
  return obj;
}

static void Init_gsl_wrstat(VALUE module)
{
  cWRStat = rb_define_class_under(module, "WRStat", cGSL_Object);
  rb_define_singleton_method(cWRStat, "alloc", rb_wrstat_alloc, 0);
  rb_define_singleton_method(cWRStat, "alloc2", rb_wrstat_alloc2, 1);
  rb_define_method(cWRStat, "add", rb_wrstat_add, 2);
  rb_define_method(cWRStat, "n", rb_wrstat_n, 0);
  rb_define_method(cWRStat, "min", rb_wrstat_min, 0);
  rb_define_method(cWRStat, "max", rb_wrstat_max, 0);
  rb_define_method(cWRStat, "mean", rb_wrstat_mean, 0);
  rb_define_method(cWRStat, "variance", rb_wrstat_variance, 0);
  rb_define_method(cWRStat, "sd", rb_wrstat_sd, 0);
  rb_define_method(cWRStat, "rms", rb_wrstat_rms, 0);
  rb_define_method(cWRStat, "norm", rb_wrstat_norm, 0);
  rb_define_method(cWRStat, "sd_mean", rb_wrstat_sd_mean, 0);
  rb_define_method(cWRStat, "skew", rb_wrstat_skew, 0);
  rb_define_method(cWRStat, "kurtosis", rb_wrstat_kurtosis, 0);
  rb_define_method(cWRStat, "neff", rb_wrstat_neff, 0);
  rb_define_method(cWRStat, "median", rb_wrstat_median, 0);
  rb_define_method(cWRStat, "quantile", rb_wrstat_quantile, 1);
  rb_define_method(cWRStat, "mad0", rb_wrstat_mad0, 0);
  rb_define_method(cWRStat, "mad", rb_wrstat_mad, 0);
  rb_define_method(cWRStat, "cdf", rb_wrstat_cdf, 1);
  rb_define_method(cWRStat, "merge", rb_wrstat_merge, 1);
  rb_define_method(cWRStat, "reset", rb_wrstat_reset, 0);
}

#endif /* GSL_2_9_LATER */

void Init_gsl_rstat(VALUE module)
{
  cRStat = rb_define_class_under(module, "RStat", cGSL_Object);
  rb_define_singleton_method(cRStat, "alloc", rb_rstat_alloc, 0);
  rb_define_method(cRStat, "add", rb_rstat_add, 1);
  rb_define_method(cRStat, "n", rb_rstat_n, 0);
  rb_define_method(cRStat, "min", rb_rstat_min, 0);
  rb_define_method(cRStat, "max", rb_rstat_max, 0);
  rb_define_method(cRStat, "mean", rb_rstat_mean, 0);
  rb_define_method(cRStat, "variance", rb_rstat_variance, 0);
  rb_define_method(cRStat, "sd", rb_rstat_sd, 0);
  rb_define_method(cRStat, "sd_mean", rb_rstat_sd_mean, 0);
  rb_define_method(cRStat, "rms", rb_rstat_rms, 0);
  rb_define_method(cRStat, "skew", rb_rstat_skew, 0);
  rb_define_method(cRStat, "kurtosis", rb_rstat_kurtosis, 0);
  rb_define_method(cRStat, "median", rb_rstat_median, 0);
  rb_define_method(cRStat, "reset", rb_rstat_reset, 0);

#ifdef GSL_2_8_LATER
  rb_define_method(cRStat, "norm", rb_rstat_norm, 0);
#endif

#ifdef GSL_2_9_LATER
  rb_define_singleton_method(cRStat, "alloc2", rb_rstat_alloc2, 1);
  rb_define_method(cRStat, "quantile", rb_rstat_quantile, 1);
  rb_define_method(cRStat, "mad0", rb_rstat_mad0, 0);
  rb_define_method(cRStat, "mad", rb_rstat_mad, 0);
  rb_define_method(cRStat, "cdf", rb_rstat_cdf, 1);
  rb_define_method(cRStat, "merge", rb_rstat_merge, 1);
#endif

  cRQuantile = rb_define_class_under(cRStat, "Quantile", cGSL_Object);
  rb_define_singleton_method(cRQuantile, "alloc", rb_rquantile_alloc, 1);
  rb_define_method(cRQuantile, "add", rb_rquantile_add, 1);
  rb_define_method(cRQuantile, "get", rb_rquantile_get, 0);
  rb_define_method(cRQuantile, "n", rb_rquantile_n, 0);
  rb_define_method(cRQuantile, "reset", rb_rquantile_reset, 0);

#ifdef GSL_2_9_LATER
  Init_gsl_wrstat(module);
#endif
}

#endif /* GSL_2_2_LATER */
