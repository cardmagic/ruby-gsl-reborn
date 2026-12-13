/*
  randist.c
  Ruby/GSL: Ruby extension library for GSL (GNU Scientific Library)
    (C) Copyright 2001-2006 by Yoshiki Tsunesada

  Ruby/GSL is free software: you can redistribute it and/or modify it
  under the terms of the GNU General Public License.
  This library is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY.
*/

#include "include/rb_gsl_array.h"
#include "include/rb_gsl_common.h"
#include "include/rb_gsl_rng.h"
#include <gsl/gsl_randist.h>

VALUE rb_gsl_eval_pdf_cdf(VALUE xx, double (*f)(double));
VALUE rb_gsl_eval_pdf_cdf2(VALUE xx, VALUE aa, double (*f)(double, double));
VALUE rb_gsl_eval_pdf_cdf3(VALUE xx, VALUE aa, VALUE bb,
                           double (*f)(double, double, double));
VALUE rb_gsl_eval_pdf_cdf2_uint(VALUE xx, VALUE aa,
                                double (*f)(unsigned int, double));

static VALUE rb_gsl_ran_eval0(int argc, VALUE *argv, VALUE obj,
                              double (*f)(const gsl_rng*))
{
  gsl_rng *r;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 1:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 0:
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 0)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  return rb_float_new((*f)(r));
}

static VALUE rb_gsl_ran_eval1(int argc, VALUE *argv, VALUE obj,
                              double (*f)(const gsl_rng*, double))
{
  gsl_rng *r;
  gsl_vector *v;
  size_t n, i;
  double a;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 3:
      n = NUM2INT(argv[2]);
      a = NUM2DBL(argv[1]);
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_set(v, i, (*f)(r, a));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 2:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[1]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 2:
      n = NUM2INT(argv[1]);
      a = NUM2DBL(argv[0]);
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_set(v, i, (*f)(r, a));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 1:
      a = NUM2DBL(argv[0]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  return rb_float_new((*f)(r, a));
}

static VALUE rb_gsl_ran_eval1_uint(int argc, VALUE *argv, VALUE obj,
                                   unsigned int (*f)(const gsl_rng*, double))
{
  gsl_rng *r;
  gsl_vector_int *v;
  size_t n, i;
  double a;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 3:
      n = NUM2INT(argv[2]);
      a = NUM2DBL(argv[1]);
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      v = gsl_vector_int_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_int_set(v, i, (int) (*f)(r, a));
      return TypedData_Wrap_Struct(cgsl_vector_int, &gsl_vector_int_data_type, v);
      break;
    case 2:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[1]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 2:
      n = NUM2INT(argv[1]);
      a = NUM2DBL(argv[0]);
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      v = gsl_vector_int_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_int_set(v, i, (*f)(r, a));
      return TypedData_Wrap_Struct(cgsl_vector_int, &gsl_vector_int_data_type, v);
      break;
    case 1:
      a = NUM2DBL(argv[0]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  return INT2FIX((*f)(r, a));
}

static VALUE rb_gsl_ran_eval2(int argc, VALUE *argv, VALUE obj,
                              double (*f)(const gsl_rng*, double, double))
{
  gsl_rng *r;
  gsl_vector *v;
  size_t n, i;
  double a, b;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 4:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[1]); b = NUM2DBL(argv[2]);
      n = NUM2INT(argv[3]);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++) gsl_vector_set(v, i, (*f)(r, a, b));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 3:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[1]); b = NUM2DBL(argv[2]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 3:
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[0]); b = NUM2DBL(argv[1]);
      n = NUM2INT(argv[2]);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++) gsl_vector_set(v, i, (*f)(r, a, b));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 2:
      a = NUM2DBL(argv[0]); b = NUM2DBL(argv[1]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  return rb_float_new((*f)(r, a, b));
}

static VALUE rb_gsl_ran_eval3(int argc, VALUE *argv, VALUE obj,
                              double (*f)(const gsl_rng*, double, double, double))
{
  gsl_rng *r;
  gsl_vector *v;
  size_t n, i;
  double a, b, c;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 5:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[1]); b = NUM2DBL(argv[2]); c = NUM2DBL(argv[3]);
      n = NUM2INT(argv[4]);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++) gsl_vector_set(v, i, (*f)(r, a, b, c));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 4:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[1]); b = NUM2DBL(argv[2]); c = NUM2DBL(argv[3]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 4)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 4:
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[0]); b = NUM2DBL(argv[1]); c = NUM2DBL(argv[2]);
      n = NUM2INT(argv[3]);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++) gsl_vector_set(v, i, (*f)(r, a, b, c));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 3:
      a = NUM2DBL(argv[0]); b = NUM2DBL(argv[1]); c = NUM2DBL(argv[2]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  return rb_float_new((*f)(r, a, b, c));
}

static VALUE rb_gsl_ran_gaussian(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  gsl_vector *v;
  size_t n, i;
  double sigma = 1.0;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 3:
      n = NUM2INT(argv[2]);
      sigma = NUM2DBL(argv[1]);
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_set(v, i, gsl_ran_gaussian(r, sigma));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 2:
      sigma = NUM2DBL(argv[1]);
    /* no break */
    case 1:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      return rb_float_new(gsl_ran_gaussian(r, sigma));
      break;
    default:
      rb_raise(rb_eArgError, "too many arguments (%d for 1 or 2)", argc);
      return Qnil;
      break;
    }
    break;
  default:
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    switch (argc) {
    case 2:
      n = NUM2INT(argv[1]);
      sigma = NUM2DBL(argv[0]);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_set(v, i, gsl_ran_gaussian(r, sigma));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 1:
      sigma = NUM2DBL(argv[0]);
    /* no break */
    case 0:
      return rb_float_new(gsl_ran_gaussian(r, sigma));
      break;
    default:
      rb_raise(rb_eArgError, "too many arguments (%d for 0 or 1)", argc);
      return Qnil;
      break;
    }
    break;
  }
  return Qnil;
}

static VALUE rb_gsl_ran_gaussian_ratio_method(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  double sigma = 1.0;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 2:
      sigma = NUM2DBL(argv[1]);
    /* no break */
    case 1:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      return rb_float_new(gsl_ran_gaussian_ratio_method(r, sigma));
      break;
    default:
      rb_raise(rb_eArgError, "too many arguments (%d for 1 or 2)", argc);
      break;
    }
    break;
  default:
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    switch (argc) {
    case 1:
      sigma = NUM2DBL(argv[0]);
    /* no break */
    case 0:
      return rb_float_new(gsl_ran_gaussian_ratio_method(r, sigma));
      break;
    default:
      rb_raise(rb_eArgError, "too many arguments (%d for 0 or 1)", argc);
      break;
    }
    break;
  }
  return Qnil;
}

static VALUE rb_gsl_ran_gaussian_pdf(int argc, VALUE *argv, VALUE obj)
{
  if (argc == 1) {
    return rb_gsl_eval_pdf_cdf(argv[0], gsl_ran_ugaussian_pdf);
  } else if (argc == 2) {
    return rb_gsl_eval_pdf_cdf2(argv[0], argv[1], gsl_ran_gaussian_pdf);
  } else {
    rb_raise(rb_eArgError, "wrong number of arguments (1 or 2)");
  }
}

/* For a/sigma >= 1, gsl_ran_gaussian_tail loops until
   sqrt(s*s - 2 log v) * u <= s, which never happens once s*s overflows. */
static void check_gaussian_tail_args(double a, double sigma)
{
  double s = a / sigma;
  if (s >= 1.0 && !isfinite(s * s))
    rb_raise(rb_eRangeError, "a/sigma is too large");
}

static VALUE rb_gsl_ran_gaussian_tail(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  gsl_vector *v;
  size_t n, i;
  double a, sigma = 1.0;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 4:
      n = NUM2INT(argv[3]);
      sigma = NUM2DBL(argv[2]);
      a = NUM2DBL(argv[1]);
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      check_gaussian_tail_args(a, sigma);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_set(v, i, gsl_ran_gaussian_tail(r, a, sigma));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 3:
      sigma = NUM2DBL(argv[2]);
    /* no break */
    case 2:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      a = NUM2DBL(argv[1]);
      check_gaussian_tail_args(a, sigma);
      return rb_float_new(gsl_ran_gaussian_tail(r, a, sigma));
      break;
    default:
      rb_raise(rb_eArgError, "too many arguments (%d for 2 or 3)", argc);
      break;
    }
    break;
  default:
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    switch (argc) {
    case 3:
      n = NUM2INT(argv[2]);
      sigma = NUM2DBL(argv[1]);
      a = NUM2DBL(argv[0]);
      check_gaussian_tail_args(a, sigma);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_set(v, i, gsl_ran_gaussian_tail(r, a, sigma));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 2:
      sigma = NUM2DBL(argv[1]);
    /* no break */
    case 1:
      a = NUM2DBL(argv[0]);
      check_gaussian_tail_args(a, sigma);
      return rb_float_new(gsl_ran_gaussian_tail(r, a, sigma));
      break;
    default:
      rb_raise(rb_eArgError, "too many arguments (%d for 1 or 2)", argc);
      break;
    }
    break;
  }
}

static VALUE rb_gsl_ran_gaussian_tail_pdf(int argc, VALUE *argv, VALUE obj)
{
  switch (argc) {
  case 2:
    return rb_gsl_eval_pdf_cdf2(argv[0], argv[1], gsl_ran_ugaussian_tail_pdf);
    break;
  case 3:
    return rb_gsl_eval_pdf_cdf3(argv[0], argv[1], argv[2], gsl_ran_gaussian_tail_pdf);
    break;
  default:
    rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or 3)", argc);
    break;
  }
}

static VALUE rb_gsl_ran_bivariate_gaussian(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  double sigmax, sigmay, x, y, rho;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 4:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      sigmax = NUM2DBL(argv[1]); sigmay = NUM2DBL(argv[2]);
      rho = NUM2DBL(argv[3]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 4)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 3:
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      sigmax = NUM2DBL(argv[0]); sigmay = NUM2DBL(argv[1]);
      rho = NUM2DBL(argv[2]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
      break;
    }
    break;
  }
  gsl_ran_bivariate_gaussian(r, sigmax, sigmay, rho, &x, &y);
  return rb_ary_new3(2, rb_float_new(x), rb_float_new(y));
}

static VALUE rb_gsl_ran_bivariate_gaussian_pdf(VALUE obj, VALUE x, VALUE y, VALUE sx, VALUE sy, VALUE rr)
{
  Need_Float(x); Need_Float(y);
  Need_Float(sx); Need_Float(sy); Need_Float(rr);
  return rb_float_new(gsl_ran_bivariate_gaussian_pdf(NUM2DBL(x), NUM2DBL(y), NUM2DBL(sx), NUM2DBL(sy), NUM2DBL(rr)));
}

static VALUE rb_gsl_ran_exponential(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1(argc, argv, obj, gsl_ran_exponential);
}

static VALUE rb_gsl_ran_exponential_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2(x, mu, gsl_ran_exponential_pdf);
}

static VALUE rb_gsl_ran_laplace(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1(argc, argv, obj, gsl_ran_laplace);
}

static VALUE rb_gsl_ran_laplace_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2(x, mu, gsl_ran_laplace_pdf);
}

static VALUE rb_gsl_ran_exppow(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_exppow);
}

static VALUE rb_gsl_ran_exppow_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_exppow_pdf);
}

static VALUE rb_gsl_ran_cauchy(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1(argc, argv, obj, gsl_ran_cauchy);
}

static VALUE rb_gsl_ran_cauchy_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2(x, mu, gsl_ran_cauchy_pdf);
}

static VALUE rb_gsl_ran_rayleigh(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1(argc, argv, obj, gsl_ran_rayleigh);
}

static VALUE rb_gsl_ran_rayleigh_pdf(VALUE obj, VALUE x, VALUE a)
{
  return rb_gsl_eval_pdf_cdf2(x, a, gsl_ran_rayleigh_pdf);
}

static VALUE rb_gsl_ran_rayleigh_tail(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_rayleigh_tail);
}

static VALUE rb_gsl_ran_rayleigh_tail_pdf(VALUE obj, VALUE x, VALUE a, VALUE s)
{
  return rb_gsl_eval_pdf_cdf3(x, a, s, gsl_ran_rayleigh_tail_pdf);
}

static VALUE rb_gsl_ran_landau(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval0(argc, argv, obj, gsl_ran_landau);
}

static VALUE rb_gsl_ran_landau_pdf(VALUE obj, VALUE x)
{
  return rb_gsl_eval_pdf_cdf(x, gsl_ran_landau_pdf);
}

static VALUE rb_gsl_ran_levy(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_levy);
}

static VALUE rb_gsl_ran_levy_skew(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval3(argc, argv, obj, gsl_ran_levy_skew);
}

static VALUE rb_gsl_ran_gamma(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_gamma);
}

static VALUE rb_gsl_ran_gamma_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_gamma_pdf);
}

static VALUE rb_gsl_ran_flat(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_flat);
}

static VALUE rb_gsl_ran_flat_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_flat_pdf);
}

static VALUE rb_gsl_ran_lognormal(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_lognormal);
}

static VALUE rb_gsl_ran_lognormal_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_lognormal_pdf);
}

static VALUE rb_gsl_ran_chisq(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1(argc, argv, obj, gsl_ran_chisq);
}

static VALUE rb_gsl_ran_chisq_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2(x, mu, gsl_ran_chisq_pdf);
}

static VALUE rb_gsl_ran_fdist(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_fdist);
}

static VALUE rb_gsl_ran_fdist_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_fdist_pdf);
}

static VALUE rb_gsl_ran_tdist(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1(argc, argv, obj, gsl_ran_tdist);
}

static VALUE rb_gsl_ran_tdist_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2(x, mu, gsl_ran_tdist_pdf);
}

static VALUE rb_gsl_ran_beta(int argc, VALUE *argv, VALUE obj)
{
  int first;
  double a, b;
  VALUE args[4];
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    first = 1;
    break;
  default:
    first = 0;
    break;
  }
  /* gsl_ran_beta's rejection loop never ends when both shapes are at most
     1 and one is not positive. Like poisson, the shapes are converted once
     and passed on as Floats. */
  if (argc < first + 2 || argc > first + 3)
    return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_beta);

  a = NUM2DBL(argv[first]);
  b = NUM2DBL(argv[first + 1]);
  if (!(a > 0.0 && b > 0.0))
    rb_raise(rb_eArgError, "beta parameters must be positive");
  MEMCPY(args, argv, VALUE, argc);
  args[first] = rb_float_new(a);
  args[first + 1] = rb_float_new(b);
  return rb_gsl_ran_eval2(argc, args, obj, gsl_ran_beta);
}

static VALUE rb_gsl_ran_beta_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_beta_pdf);
}

static VALUE rb_gsl_ran_logistic(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1(argc, argv, obj, gsl_ran_logistic);
}

static VALUE rb_gsl_ran_logistic_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2(x, mu, gsl_ran_logistic_pdf);
}

static VALUE rb_gsl_ran_pareto(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_pareto);
}

static VALUE rb_gsl_ran_pareto_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_pareto_pdf);
}

static VALUE rb_gsl_ran_weibull(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_weibull);
}

static VALUE rb_gsl_ran_weibull_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_weibull_pdf);
}

static VALUE rb_gsl_ran_gumbel1(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_gumbel1);
}

static VALUE rb_gsl_ran_gumbel1_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_gumbel1_pdf);
}

static VALUE rb_gsl_ran_gumbel2(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_gumbel2);
}

static VALUE rb_gsl_ran_gumbel2_pdf(VALUE obj, VALUE x, VALUE a, VALUE b)
{
  return rb_gsl_eval_pdf_cdf3(x, a, b, gsl_ran_gumbel2_pdf);
}

static VALUE rb_gsl_ran_poisson(int argc, VALUE *argv, VALUE obj)
{
  int mu_index;
  double mu;
  VALUE args[3];
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    mu_index = 1;
    break;
  default:
    mu_index = 0;
    break;
  }
  /* gsl_ran_poisson does not return for an infinite mean, and a draw near
     a huge mean overflows its unsigned int sum and the int it is stored as.
     Half of INT_MAX leaves tens of thousands of standard deviations.
     The mean is converted once and passed on as a Float, so a to_f that
     answers differently on a second call cannot get past the check. */
  if (argc <= mu_index || argc > 3)
    return rb_gsl_ran_eval1_uint(argc, argv, obj, gsl_ran_poisson);

  mu = NUM2DBL(argv[mu_index]);
  if (!(mu <= INT_MAX / 2))
    rb_raise(rb_eRangeError, "mean must be a number no larger than %d", INT_MAX / 2);
  MEMCPY(args, argv, VALUE, argc);
  args[mu_index] = rb_float_new(mu);
  return rb_gsl_ran_eval1_uint(argc, args, obj, gsl_ran_poisson);
}

static VALUE rb_gsl_ran_poisson_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2_uint(x, mu, gsl_ran_poisson_pdf);
}

static VALUE rb_gsl_ran_bernoulli(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1_uint(argc, argv, obj, gsl_ran_bernoulli);
}

static VALUE rb_gsl_ran_bernoulli_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2_uint(x, mu, gsl_ran_bernoulli_pdf);
}

static void check_binomial_probability(double p)
{
  if (p >= 0.0 && p <= 1.0) return;
  rb_raise(rb_eArgError, "binomial probability must be between 0 and 1");
}

static VALUE rb_gsl_ran_binomial(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r;
  double p;
  unsigned int n;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 3:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      p = NUM2DBL(argv[1]);
      n = FIX2UINT(argv[2]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 2:
      p = NUM2DBL(argv[0]);
      n = FIX2UINT(argv[1]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  check_binomial_probability(p);
  return UINT2NUM(gsl_ran_binomial(r, p, n));
}

static VALUE rb_gsl_ran_binomial_tpe(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  double p;
  unsigned int n;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 3:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      p = NUM2DBL(argv[1]);
      n = FIX2UINT(argv[2]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 2:
      p = NUM2DBL(argv[0]);
      n = FIX2UINT(argv[1]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  check_binomial_probability(p);
  return UINT2NUM(gsl_ran_binomial_tpe(r, p, n));
}

static VALUE rb_gsl_ran_binomial_pdf(VALUE obj, VALUE x, VALUE p, VALUE n)
{
  return rb_float_new(gsl_ran_binomial_pdf(NUM2UINT(x), NUM2DBL(p), NUM2UINT(n)));
}

/* p == 0 makes the mean n(1-p)/p infinite and gsl_ran_poisson never
   returns; cap the mean like Rng#poisson does. */
static void check_negative_binomial_args(double p, double n)
{
  if (!(p > 0.0 && p <= 1.0))
    rb_raise(rb_eArgError, "probability must be in (0, 1]");
  if (!(n * ((1.0 - p) / p) <= INT_MAX / 2))
    rb_raise(rb_eRangeError, "mean n*(1-p)/p must be no larger than %d", INT_MAX / 2);
}

static VALUE rb_gsl_ran_negative_binomial(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r;
  double p;
  unsigned int n;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 3:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      p = NUM2DBL(argv[1]);
      n = FIX2UINT(argv[2]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 2:
      p = NUM2DBL(argv[0]);
      n = FIX2UINT(argv[1]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  check_negative_binomial_args(p, n);
  return UINT2NUM(gsl_ran_negative_binomial(r, p, n));
}

static VALUE rb_gsl_ran_negative_binomial_pdf(VALUE obj, VALUE x, VALUE p, VALUE n)
{
  return rb_float_new(gsl_ran_negative_binomial_pdf(NUM2UINT(x), NUM2DBL(p), NUM2DBL(n)));
}

static VALUE rb_gsl_ran_pascal(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  double p;
  unsigned int n;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 3:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      p = NUM2DBL(argv[1]);
      n = FIX2UINT(argv[2]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 2:
      p = NUM2DBL(argv[0]);
      n = FIX2UINT(argv[1]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  check_negative_binomial_args(p, n);
  return UINT2NUM(gsl_ran_pascal(r, p, n));
}

static VALUE rb_gsl_ran_pascal_pdf(VALUE obj, VALUE x, VALUE p, VALUE n)
{
  return rb_float_new(gsl_ran_pascal_pdf(NUM2UINT(x), NUM2DBL(p), NUM2UINT(n)));
}

static VALUE rb_gsl_ran_geometric(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1_uint(argc, argv, obj, gsl_ran_geometric);
}

static VALUE rb_gsl_ran_geometric_pdf(VALUE obj, VALUE x, VALUE p)
{
  return rb_gsl_eval_pdf_cdf2_uint(x, p, gsl_ran_geometric_pdf);
}

static VALUE rb_gsl_ran_hypergeometric(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r;
  unsigned int n1, n2, t;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 4:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      n1 = FIX2UINT(argv[1]);
      n2 = FIX2UINT(argv[2]);
      t = FIX2UINT(argv[3]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 4)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 3:
      n1 = FIX2UINT(argv[0]);
      n2 = FIX2UINT(argv[1]);
      t = FIX2UINT(argv[2]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
      break;
    }
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    break;
  }
  return UINT2NUM(gsl_ran_hypergeometric(r, n1, n2, t));
}

static VALUE rb_gsl_ran_hypergeometric_pdf(VALUE obj, VALUE k, VALUE n1, VALUE n2, VALUE t)
{
  return rb_float_new(gsl_ran_hypergeometric_pdf(NUM2UINT(k), NUM2UINT(n1),  NUM2UINT(n2),  NUM2UINT(t)));
}

static VALUE rb_gsl_ran_logarithmic(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval1_uint(argc, argv, obj, gsl_ran_logarithmic);
}

static VALUE rb_gsl_ran_logarithmic_pdf(VALUE obj, VALUE x, VALUE mu)
{
  return rb_gsl_eval_pdf_cdf2_uint(x, mu, gsl_ran_logarithmic_pdf);
}

static VALUE rb_gsl_ran_dir_2d(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  double x, y;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 1:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 0:
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 0)", argc);
      break;
    }
  }
  gsl_ran_dir_2d(r, &x, &y);
  return rb_ary_new3(2, rb_float_new(x), rb_float_new(y));
}

static VALUE rb_gsl_ran_dir_2d_trig_method(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  double x, y;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 1:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 0:
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 0)", argc);
      break;
    }
  }
  gsl_ran_dir_2d_trig_method(r, &x, &y);
  return rb_ary_new3(2, rb_float_new(x), rb_float_new(y));
}

static VALUE rb_gsl_ran_dir_3d(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  double x, y, z;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 1:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 0:
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 0)", argc);
      break;
    }
  }
  gsl_ran_dir_3d(r, &x, &y, &z);
  return rb_ary_new3(3, rb_float_new(x), rb_float_new(y), rb_float_new(z));
}

static VALUE rb_gsl_ran_dir_nd(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  size_t n;
  gsl_vector *v;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 2:
      CHECK_RNG(argv[0]); CHECK_FIXNUM(argv[1]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      n = rb_gsl_size_from_value(argv[1]);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1)", argc);
      break;
    }
    break;
  default:
    switch (argc) {
    case 1:
      CHECK_FIXNUM(argv[0]);
      n = rb_gsl_size_from_value(argv[0]);
      TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 0)", argc);
      break;
    }
  }
  /* gsl_ran_dir_nd never returns for a zero dimension. */
  if (n == 0) rb_raise(rb_eArgError, "dimension must be at least 1");
  v = gsl_vector_alloc(n);
  gsl_ran_dir_nd(r, n, v->data);
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
}

/* Shuffle the first count elements of a Vector or Permutation in place.
   count is Qnil for the whole object. */
static void shuffle_object(gsl_rng *r, VALUE target, VALUE count)
{
  gsl_vector *v = NULL;
  gsl_permutation *p = NULL;
  void *base;
  size_t size, elem, n;
  if (VECTOR_P(target)) {
    TypedData_Get_Struct(target, gsl_vector, &gsl_vector_data_type, v);
    base = v->data; size = v->size; elem = sizeof(double);
  } else if (PERMUTATION_P(target)) {
    TypedData_Get_Struct(target, gsl_permutation, &gsl_permutation_data_type, p);
    base = p->data; size = p->size; elem = sizeof(size_t);
  } else {
    rb_raise(rb_eTypeError,
             "wrong argument type %s (Vector or Permutation expected)",
             rb_class2name(CLASS_OF(target)));
  }
  n = size;
  if (!NIL_P(count)) {
    CHECK_FIXNUM(count);
    n = rb_gsl_size_from_value(count);
  }
  if (n > size)
    rb_raise(rb_eArgError, "count %d is larger than size %d", (int) n, (int) size);
  /* gsl_ran_shuffle starts its loop at n - 1, which wraps for n == 0. */
  if (n == 0) return;
  gsl_ran_shuffle(r, base, n, elem);
}

static VALUE rb_gsl_ran_shuffle(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  switch (TYPE(obj)) {
  case T_MODULE:
  case T_CLASS:
  case T_OBJECT:
    if (argc != 2 && argc != 3)
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or 3)", argc);
    CHECK_RNG(argv[0]);
    TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
    shuffle_object(r, argv[1], argc == 3 ? argv[2] : Qnil);
    break;
  default:
    if (argc != 1 && argc != 2)
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    shuffle_object(r, argv[0], argc == 2 ? argv[1] : Qnil);
    break;
  }
  return Qnil;
}

static VALUE rb_gsl_ran_choose(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  gsl_vector *v = NULL, *v2 = NULL;
  size_t k, n;
  TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
  switch (argc) {
  case 2:
    CHECK_VECTOR(argv[0]);
    CHECK_FIXNUM(argv[1]);
    TypedData_Get_Struct(argv[0], gsl_vector, &gsl_vector_data_type, v);
    n = v->size;
    k = FIX2INT(argv[1]);
    if (k > n) rb_raise(rb_eArgError, "the argument 1 must be less than or equal to the size of the vector.");
    v2 = gsl_vector_alloc(k);
    gsl_ran_choose(r, v2->data, k, v->data, n, sizeof(double));
    return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v2);
    break;
  case 1:
    CHECK_VECTOR(argv[0]);
    TypedData_Get_Struct(argv[0], gsl_vector, &gsl_vector_data_type, v);
    n = v->size;
    k = v->size;
    if (k > n) rb_raise(rb_eArgError, "the argument 1 must be less than or equal to the size of the vector.");
    v2 = gsl_vector_alloc(k);
    gsl_ran_choose(r, v2->data, k, v->data, n, sizeof(double));
    return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v2);
    break;
  default:
    rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
    break;
  }
}

static VALUE rb_gsl_ran_choose_singleton(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  gsl_vector *v = NULL, *v2 = NULL;
  size_t k, n;
  switch (argc) {
  case 3:
    CHECK_RNG(argv[0]);
    CHECK_VECTOR(argv[1]);
    CHECK_FIXNUM(argv[2]);
    TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
    TypedData_Get_Struct(argv[1], gsl_vector, &gsl_vector_data_type, v);
    n = v->size;
    k = FIX2INT(argv[2]);
    if (k > n) rb_raise(rb_eArgError, "the argument 1 must be less than or equal to the size of the vector.");
    v2 = gsl_vector_alloc(k);
    gsl_ran_choose(r, v2->data, k, v->data, n, sizeof(double));
    return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v2);
    break;
  case 2:
    CHECK_RNG(argv[0]);
    CHECK_VECTOR(argv[1]);
    TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
    TypedData_Get_Struct(argv[1], gsl_vector, &gsl_vector_data_type, v);
    n = v->size;
    k = v->size;
    if (k > n) rb_raise(rb_eArgError, "the argument 1 must be less than or equal to the size of the vector.");
    v2 = gsl_vector_alloc(k);
    gsl_ran_choose(r, v2->data, k, v->data, n, sizeof(double));
    return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v2);
    break;
  default:
    rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or 3)", argc);
    break;
  }
}

static VALUE rb_gsl_ran_sample(VALUE obj, VALUE vv, VALUE kk)
{
  gsl_rng *r = NULL;
  gsl_vector *v = NULL, *v2 = NULL;
  size_t k, n;
  TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
  TypedData_Get_Struct(vv, gsl_vector, &gsl_vector_data_type, v);
  n = v->size;
  k = FIX2INT(kk);
  v2 = gsl_vector_alloc(k);
  gsl_ran_sample(r, v2->data, k, v->data, n, sizeof(double));
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v2);
}

/* gsl_ran_dirichlet and its pdf walk alpha->size elements of the second
   vector, so it must be exactly as long as alpha. */
static void check_dirichlet_sizes(const gsl_vector *alpha, const gsl_vector *other)
{
  if (other->size != alpha->size)
    rb_raise(rb_eArgError, "vector sizes are different (%d != %d)",
             (int) other->size, (int) alpha->size);
}

static VALUE rb_gsl_ran_dirichlet(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  gsl_vector *v = NULL, *v2 = NULL;
  TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
  if (argc == 1) {
    TypedData_Get_Struct(argv[0], gsl_vector, &gsl_vector_data_type, v);
    v2 = gsl_vector_alloc(v->size);
    gsl_ran_dirichlet(r, v->size, v->data, v2->data);
    return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v2);
  } else if (argc == 2) {
    TypedData_Get_Struct(argv[0], gsl_vector, &gsl_vector_data_type, v);
    TypedData_Get_Struct(argv[1], gsl_vector, &gsl_vector_data_type, v2);
    check_dirichlet_sizes(v, v2);
    gsl_ran_dirichlet(r, v->size, v->data, v2->data);
    return obj;
  } else {
    rb_raise(rb_eArgError, "wrong number of arguments (1 or 2 GSL_Vectors)");
  }
}

static VALUE rb_gsl_ran_dirichlet_pdf(VALUE obj, VALUE a, VALUE t)
{
  gsl_vector *alpha = NULL, *theta = NULL;
  TypedData_Get_Struct(a, gsl_vector, &gsl_vector_data_type, alpha);
  TypedData_Get_Struct(t, gsl_vector, &gsl_vector_data_type, theta);
  check_dirichlet_sizes(alpha, theta);
  return rb_float_new(gsl_ran_dirichlet_pdf(alpha->size, alpha->data, theta->data));
}
static VALUE rb_gsl_ran_dirichlet_lnpdf(VALUE obj, VALUE a, VALUE t)
{
  gsl_vector *alpha = NULL, *theta = NULL;
  TypedData_Get_Struct(a, gsl_vector, &gsl_vector_data_type, alpha);
  TypedData_Get_Struct(t, gsl_vector, &gsl_vector_data_type, theta);
  check_dirichlet_sizes(alpha, theta);
  return rb_float_new(gsl_ran_dirichlet_lnpdf(alpha->size, alpha->data, theta->data));
}

static VALUE rb_gsl_ran_discrete_new(VALUE klass, VALUE vv)
{
  gsl_vector *v = NULL;
  gsl_ran_discrete_t *g = NULL;
  TypedData_Get_Struct(vv, gsl_vector, &gsl_vector_data_type, v);
  g = gsl_ran_discrete_preproc(v->size, v->data);
  return TypedData_Wrap_Struct(klass, &gsl_ran_discrete_data_type, g);
}

static VALUE rb_gsl_ran_discrete(VALUE obj, VALUE gg)
{
  gsl_rng *r = NULL;
  gsl_ran_discrete_t *g = NULL;
  TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
  TypedData_Get_Struct(gg, gsl_ran_discrete_t, &gsl_ran_discrete_data_type, g);
  return INT2FIX(gsl_ran_discrete(r, g));
}

static VALUE rb_gsl_ran_discrete_pdf(VALUE obj, VALUE k, VALUE gg)
{
  gsl_ran_discrete_t *g = NULL;
  TypedData_Get_Struct(gg, gsl_ran_discrete_t, &gsl_ran_discrete_data_type, g);
  return rb_float_new(gsl_ran_discrete_pdf(FIX2INT(k), g));
}

/*****/
VALUE rb_gsl_eval_pdf_cdf(VALUE xx, double (*f)(double))
{
  VALUE x, ary;
  gsl_vector *v = NULL, *vnew = NULL;
  gsl_matrix *m = NULL, *mnew = NULL;
  size_t i, j, n;
  if (CLASS_OF(xx) == rb_cRange) xx = rb_gsl_range2ary(xx);
  switch(TYPE(xx)) {
  case T_FIXNUM:
  case T_BIGNUM:
  case T_FLOAT:
    return rb_float_new((*f)(NUM2DBL(xx)));
    break;
  case T_ARRAY:
    //    n = RARRAY(xx)->len;
    n = RARRAY_LEN(xx);
    ary = rb_ary_new2(n);
    for (i = 0; i < n; i++) {
      x = rb_ary_entry(xx, i);
      Need_Float(x);
      rb_ary_store(ary, i, rb_float_new((*f)(NUM2DBL(x))));
    }
    return ary;
    break;
  default:
#ifdef HAVE_NARRAY_H
    if (NA_IsNArray(xx)) {
      struct NARRAY *na;
      double *ptr1, *ptr2;
      xx = na_change_type(xx, NA_DFLOAT);
      GetNArray(xx, na);
      ptr1 = (double *) na->ptr;
      n = na->total;
      ary = na_make_object(NA_DFLOAT, na->rank, na->shape, CLASS_OF(xx));
      ptr2 = NA_PTR_TYPE(ary, double*);
      for (i = 0; i < n; i++) ptr2[i] = (*f)(ptr1[i]);
      return ary;
    }
#endif

#ifdef HAVE_NMATRIX_H
    if (NM_IsNMatrix(xx)) {
      NM_DENSE_STORAGE *nm;
      double *ptr1, *ptr2;
      nm = NM_STORAGE_DENSE(xx);
      n = NM_DENSE_COUNT(xx);
      ptr1 = (double *) nm->elements;
      ary = rb_nmatrix_dense_create(FLOAT64, nm->shape, nm->dim, nm->elements, n);
      ptr2 = (double*)NM_DENSE_ELEMENTS(ary);
      for (i = 0; i < n; i++) ptr2[i] = (*f)(ptr1[i]);
      return ary;
    }
#endif
    if (VECTOR_P(xx)) {
      TypedData_Get_Struct(xx, gsl_vector, &gsl_vector_data_type, v);
      vnew = gsl_vector_alloc(v->size);
      for (i = 0; i < v->size; i++) {
        gsl_vector_set(vnew, i, (*f)(gsl_vector_get(v, i)));
      }
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
    } else if (MATRIX_P(xx)) {
      TypedData_Get_Struct(xx, gsl_matrix, &gsl_matrix_data_type, m);
      mnew = gsl_matrix_alloc(m->size1, m->size2);
      for (i = 0; i < m->size1; i++) {
        for (j = 0; j < m->size2; j++) {
          gsl_matrix_set(mnew, i, j, (*f)(gsl_matrix_get(m, i, j)));
        }
      }
      return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
    } else {
      rb_raise(rb_eTypeError, "wrong argument type");
    }
    break;
  }
  /* never reach here */
  return Qnil;
}

VALUE rb_gsl_eval_pdf_cdf2(VALUE xx, VALUE aa,
                           double (*f)(double, double))
{
  VALUE x, ary;
  double a;
  gsl_vector *v = NULL, *vnew = NULL;
  gsl_matrix *m = NULL, *mnew = NULL;
  size_t i, j, n;
  Need_Float(aa);
  a = NUM2DBL(aa);
  if (CLASS_OF(xx) == rb_cRange) xx = rb_gsl_range2ary(xx);
  switch(TYPE(xx)) {
  case T_FIXNUM:
  case T_BIGNUM:
  case T_FLOAT:
    return rb_float_new((*f)(NUM2DBL(xx), a));
    break;
  case T_ARRAY:
    //    n = RARRAY(xx)->len;
    n = RARRAY_LEN(xx);
    ary = rb_ary_new2(n);
    for (i = 0; i < n; i++) {
      x = rb_ary_entry(xx, i);
      Need_Float(x);
      rb_ary_store(ary, i, rb_float_new((*f)(NUM2DBL(x), a)));
    }
    return ary;
    break;
  default:
#ifdef HAVE_NARRAY_H
    if (NA_IsNArray(xx)) {
      struct NARRAY *na;
      double *ptr1, *ptr2;
      xx = na_change_type(xx, NA_DFLOAT);
      GetNArray(xx, na);
      ptr1 = (double *) na->ptr;
      n = na->total;
      ary = na_make_object(NA_DFLOAT, na->rank, na->shape, CLASS_OF(xx));
      ptr2 = NA_PTR_TYPE(ary, double*);
      for (i = 0; i < n; i++) ptr2[i] = (*f)(ptr1[i], a);
      return ary;
    }
#endif

#ifdef HAVE_NMATRIX_H
    if (NM_IsNMatrix(xx)) {
      NM_DENSE_STORAGE *nm;
      double *ptr1, *ptr2;
      nm = NM_STORAGE_DENSE(xx);
      n = NM_DENSE_COUNT(xx);
      ptr1 = (double*) nm->elements;
      ary = rb_nmatrix_dense_create(FLOAT64, nm->shape, nm->dim, nm->elements, n);
      ptr2 = (double*)NM_DENSE_ELEMENTS(ary);
      for (i = 0; i < n; i++) ptr2[i] = (*f)(ptr1[i], a);
      return ary;
    }
#endif
    if (VECTOR_P(xx)) {
      TypedData_Get_Struct(xx, gsl_vector, &gsl_vector_data_type, v);
      vnew = gsl_vector_alloc(v->size);
      for (i = 0; i < v->size; i++) {
        gsl_vector_set(vnew, i, (*f)(gsl_vector_get(v, i), a));
      }
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
    } else if (MATRIX_P(xx)) {
      TypedData_Get_Struct(xx, gsl_matrix, &gsl_matrix_data_type, m);
      mnew = gsl_matrix_alloc(m->size1, m->size2);
      for (i = 0; i < m->size1; i++) {
        for (j = 0; j < m->size2; j++) {
          gsl_matrix_set(mnew, i, j, (*f)(gsl_matrix_get(m, i, j), a));
        }
      }
      return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
    } else {
      rb_raise(rb_eTypeError, "wrong argument type");
    }
    break;
  }
  /* never reach here */
  return Qnil;
}

VALUE rb_gsl_eval_pdf_cdf3(VALUE xx, VALUE aa, VALUE bb,
                           double (*f)(double, double, double))
{
  VALUE x, ary;
  double a, b;
  gsl_vector *v = NULL, *vnew = NULL;
  gsl_matrix *m = NULL, *mnew = NULL;
  size_t i, j, n;
  Need_Float(aa);  Need_Float(bb);
  a = NUM2DBL(aa); b = NUM2DBL(bb);
  if (CLASS_OF(xx) == rb_cRange) xx = rb_gsl_range2ary(xx);
  switch(TYPE(xx)) {
  case T_FIXNUM:
  case T_BIGNUM:
  case T_FLOAT:
    return rb_float_new((*f)(NUM2DBL(xx), a, b));
    break;
  case T_ARRAY:
    //    n = RARRAY(xx)->len;
    n = RARRAY_LEN(xx);
    ary = rb_ary_new2(n);
    for (i = 0; i < n; i++) {
      x = rb_ary_entry(xx, i);
      Need_Float(x);
      rb_ary_store(ary, i, rb_float_new((*f)(NUM2DBL(x), a, b)));
    }
    return ary;
    break;
  default:
#ifdef HAVE_NARRAY_H
    if (NA_IsNArray(xx)) {
      struct NARRAY *na;
      double *ptr1, *ptr2;
      xx = na_change_type(xx, NA_DFLOAT);
      GetNArray(xx, na);
      ptr1 = (double *) na->ptr;
      n = na->total;
      ary = na_make_object(NA_DFLOAT, na->rank, na->shape, CLASS_OF(xx));
      ptr2 = NA_PTR_TYPE(ary, double*);
      for (i = 0; i < n; i++) ptr2[i] = (*f)(ptr1[i], a, b);
      return ary;
    }
#endif

#ifdef HAVE_NMATRIX_H
    if (NM_IsNMatrix(xx)) {
      NM_DENSE_STORAGE *nm;
      double *ptr1, *ptr2;
      nm = NM_STORAGE_DENSE(xx);
      n = NM_DENSE_COUNT(xx);
      ptr1 = (double *) nm->elements;
      ary = rb_nmatrix_dense_create(FLOAT64, nm->shape, nm->dim, nm->elements, n);
      ptr2 = (double*) NM_DENSE_ELEMENTS(ary);
      for (i = 0; i < n; i++) ptr2[i] = (*f)(ptr1[i], a, b);
      return ary;
    }
#endif
    if (VECTOR_P(xx)) {
      TypedData_Get_Struct(xx, gsl_vector, &gsl_vector_data_type, v);
      vnew = gsl_vector_alloc(v->size);
      for (i = 0; i < v->size; i++) {
        gsl_vector_set(vnew, i, (*f)(gsl_vector_get(v, i), a, b));
      }
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
    } else if (MATRIX_P(xx)) {
      TypedData_Get_Struct(xx, gsl_matrix, &gsl_matrix_data_type, m);
      mnew = gsl_matrix_alloc(m->size1, m->size2);
      for (i = 0; i < m->size1; i++) {
        for (j = 0; j < m->size2; j++) {
          gsl_matrix_set(mnew, i, j, (*f)(gsl_matrix_get(m, i, j), a, b));
        }
      }
      return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
    } else {
      rb_raise(rb_eTypeError, "wrong argument type");
    }
    break;
  }
  /* never reach here */
  return Qnil;
}

VALUE rb_gsl_eval_pdf_cdf2_uint(VALUE xx, VALUE aa,
                                double (*f)(unsigned int, double))
{
  VALUE x, ary;
  double a;
  gsl_vector *v = NULL, *vnew = NULL;
  gsl_vector_int *vi = NULL;
  gsl_matrix *m = NULL, *mnew = NULL;
  gsl_matrix_int *mi = NULL;
  size_t i, j, n;
  Need_Float(aa);
  a = NUM2DBL(aa);
  if (CLASS_OF(xx) == rb_cRange) xx = rb_gsl_range2ary(xx);
  switch(TYPE(xx)) {
  case T_FIXNUM:
  case T_BIGNUM:
  case T_FLOAT:
    return rb_float_new((*f)(NUM2UINT(xx), a));
    break;
  case T_ARRAY:
    //    n = RARRAY(xx)->len;
    n = RARRAY_LEN(xx);
    ary = rb_ary_new2(n);
    for (i = 0; i < n; i++) {
      x = rb_ary_entry(xx, i);
      rb_ary_store(ary, i, rb_float_new((*f)(NUM2UINT(x), a)));
    }
    return ary;
    break;
  default:
#ifdef HAVE_NARRAY_H
    if (NA_IsNArray(xx)) {
      struct NARRAY *na;
      char *ptr1, *ptr2;
      GetNArray(xx, na);
      n = na->total;
      ary = na_make_object(na->type, na->rank, na->shape, CLASS_OF(xx));
      ptr1 = (char *)na->ptr;
      ptr2 = (char *)NA_STRUCT(ary)->ptr;
      switch (na->type) {
      case NA_LINT:
        for (i = 0; i < n; i++)
          ((int*)ptr2)[i] = (*f)((unsigned int) ((int*)ptr1)[i], a);
        break;
      default:
        for (i = 0; i < n; i++)
          ((double*)ptr2)[i] = (*f)((unsigned int) ((double*)ptr1)[i], a);
        break;
      }
      return ary;
    }
#endif
    if (VECTOR_P(xx)) {
      TypedData_Get_Struct(xx, gsl_vector, &gsl_vector_data_type, v);
      vnew = gsl_vector_alloc(v->size);
      for (i = 0; i < v->size; i++) {
        gsl_vector_set(vnew, i, (*f)((unsigned int) gsl_vector_get(v, i), a));
      }
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
    } else if (VECTOR_INT_P(xx)) {
      TypedData_Get_Struct(xx, gsl_vector_int, &gsl_vector_int_data_type, vi);
      vnew = gsl_vector_alloc(vi->size);
      for (i = 0; i < vi->size; i++) {
        gsl_vector_set(vnew, i, (*f)((unsigned int) gsl_vector_int_get(vi, i), a));
      }
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
    } else if (MATRIX_P(xx)) {
      TypedData_Get_Struct(xx, gsl_matrix, &gsl_matrix_data_type, m);
      mnew = gsl_matrix_alloc(m->size1, m->size2);
      for (i = 0; i < m->size1; i++) {
        for (j = 0; j < m->size2; j++) {
          gsl_matrix_set(mnew, i, j, (*f)((unsigned int) gsl_matrix_get(m, i, j), a));
        }
      }
      return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
    } else if (MATRIX_INT_P(xx)) {
      TypedData_Get_Struct(xx, gsl_matrix_int, &gsl_matrix_int_data_type, mi);
      mnew = gsl_matrix_alloc(mi->size1, mi->size2);
      for (i = 0; i < mi->size1; i++) {
        for (j = 0; j < mi->size2; j++) {
          gsl_matrix_set(mnew, i, j, (*f)((unsigned int) gsl_matrix_int_get(mi, i, j), a));
        }
      }
      return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
    } else {
      rb_raise(rb_eTypeError, "wrong argument type");
    }
    break;
  }
  /* never reach here */
  return Qnil;
}

/*
static VALUE rb_gsl_ran_erlang(VALUE obj, VALUE a, VALUE n)
{
  gsl_rng *r = NULL;
  TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
  return rb_float_new(gsl_ran_erlang(r, NUM2DBL(a), NUM2DBL(n)));
}

static VALUE rb_gsl_ran_erlang_pdf(VALUE obj, VALUE x, VALUE a, VALUE n)
{
  return rb_float_new(gsl_ran_erlang_pdf(NUM2DBL(x), NUM2DBL(a), NUM2DBL(n)));
}
*/


static VALUE rb_gsl_ran_gaussian_ziggurat(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r = NULL;
  gsl_vector *v;
  size_t n, i;
  double sigma = 1.0;
  switch (TYPE(obj)) {
  case T_MODULE: case T_CLASS: case T_OBJECT:
    switch (argc) {
    case 3:
      n = NUM2INT(argv[2]);
      sigma = NUM2DBL(argv[1]);
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_set(v, i, gsl_ran_gaussian_ziggurat(r, sigma));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 2:
      sigma = NUM2DBL(argv[1]);
    /* no break */
    case 1:
      CHECK_RNG(argv[0]);
      TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
      return rb_float_new(gsl_ran_gaussian_ziggurat(r, sigma));
      break;
    default:
      rb_raise(rb_eArgError, "too many arguments (%d for 1 or 2)", argc);
      return Qnil;
      break;
    }
    break;
  default:
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
    switch (argc) {
    case 2:
      n = NUM2INT(argv[1]);
      sigma = NUM2DBL(argv[0]);
      v = gsl_vector_alloc(n);
      for (i = 0; i < n; i++)
        gsl_vector_set(v, i, gsl_ran_gaussian_ziggurat(r, sigma));
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
      break;
    case 1:
      sigma = NUM2DBL(argv[0]);
    /* no break */
    case 0:
      return rb_float_new(gsl_ran_gaussian_ziggurat(r, sigma));
      break;
    default:
      rb_raise(rb_eArgError, "too many arguments (%d for 0 or 1)", argc);
      return Qnil;
      break;
    }
    break;
  }
  return Qnil;
}

static VALUE rb_gsl_ran_gamma_mt(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_eval2(argc, argv, obj, gsl_ran_gamma_mt);
}

#ifdef GSL_2_2_LATER

static gsl_vector *rb_gsl_ran_vector(VALUE obj, const char *name)
{
  gsl_vector *v = NULL;

  if (NIL_P(obj))
    rb_raise(rb_eArgError, "%s is nil", name);
  Data_Get_Vector(obj, v);
  if (v == NULL)
    rb_raise(rb_eArgError, "%s is NULL", name);
  return v;
}

static gsl_matrix *rb_gsl_ran_matrix(VALUE obj, const char *name)
{
  gsl_matrix *m = NULL;

  if (NIL_P(obj))
    rb_raise(rb_eArgError, "%s is nil", name);
  Data_Get_Matrix(obj, m);
  if (m == NULL)
    rb_raise(rb_eArgError, "%s is NULL", name);
  return m;
}

static void rb_gsl_ran_require_square(const gsl_matrix *m, const char *name)
{
  if (m->size1 != m->size2)
    rb_raise(rb_eArgError, "%s must be square", name);
  if (m->size1 == 0)
    rb_raise(rb_eArgError, "%s must not be empty", name);
}

/* L is the lower-triangular Cholesky factor, Sigma = L L^T. */
static void rb_gsl_ran_require_cholesky(const gsl_matrix *L, const char *name)
{
  size_t i;

  rb_gsl_ran_require_square(L, name);
  for (i = 0; i < L->size1; i++) {
    if (!(gsl_matrix_get(L, i, i) > 0.0))
      rb_raise(rb_eArgError, "%s diagonal must be positive", name);
  }
}

static void rb_gsl_ran_same_length(size_t got, size_t expect, const char *name)
{
  if (got != expect)
    rb_raise(rb_eArgError, "%s length %zu does not match dimension %zu",
             name, got, expect);
}

static gsl_rng *rb_gsl_ran_rng_arg(int argc, VALUE *argv, VALUE obj, int nrest)
{
  gsl_rng *r = NULL;

  if (rb_obj_is_kind_of(obj, cgsl_rng)) {
    if (argc != nrest)
      rb_raise(rb_eArgError, "wrong number of arguments (%d for %d)", argc, nrest);
    TypedData_Get_Struct(obj, gsl_rng, &gsl_rng_data_type, r);
  } else {
    if (argc != nrest + 1)
      rb_raise(rb_eArgError, "wrong number of arguments (%d for %d)", argc, nrest + 1);
    CHECK_RNG(argv[0]);
    TypedData_Get_Struct(argv[0], gsl_rng, &gsl_rng_data_type, r);
  }
  if (r == NULL)
    rb_raise(rb_eArgError, "rng is NULL");
  return r;
}

static VALUE rb_gsl_ran_multivariate_gaussian(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r;
  gsl_vector *mu, *result;
  gsl_matrix *L;
  VALUE mu_v, l_v;
  int status;
  size_t n;

  r = rb_gsl_ran_rng_arg(argc, argv, obj, 2);
  if (rb_obj_is_kind_of(obj, cgsl_rng)) {
    mu_v = argv[0];
    l_v = argv[1];
  } else {
    mu_v = argv[1];
    l_v = argv[2];
  }
  mu = rb_gsl_ran_vector(mu_v, "mean");
  L = rb_gsl_ran_matrix(l_v, "Cholesky factor");
  rb_gsl_ran_require_cholesky(L, "Cholesky factor");
  n = L->size1;
  rb_gsl_ran_same_length(mu->size, n, "mean");

  result = gsl_vector_alloc(n);
  if (result == NULL)
    rb_raise(rb_eNoMemError, "gsl_vector_alloc failed");
  status = gsl_ran_multivariate_gaussian(r, mu, L, result);
  if (status != GSL_SUCCESS) {
    gsl_vector_free(result);
    rb_raise(rb_eRuntimeError, "gsl_ran_multivariate_gaussian failed: %s",
             gsl_strerror(status));
  }
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, result);
}

struct rb_gsl_ran_mv_pdf {
  const gsl_vector *x;
  const gsl_vector *mu;
  const gsl_matrix *L;
  gsl_vector *work;
  int log_pdf;
};

static VALUE rb_gsl_ran_mv_pdf_body(VALUE arg)
{
  struct rb_gsl_ran_mv_pdf *c = (struct rb_gsl_ran_mv_pdf *)arg;
  double result = 0.0;
  int status;

  if (c->log_pdf)
    status = gsl_ran_multivariate_gaussian_log_pdf(c->x, c->mu, c->L, &result, c->work);
  else
    status = gsl_ran_multivariate_gaussian_pdf(c->x, c->mu, c->L, &result, c->work);
  if (status != GSL_SUCCESS)
    rb_raise(rb_eRuntimeError, "multivariate Gaussian pdf failed: %s",
             gsl_strerror(status));
  return rb_float_new(result);
}

static VALUE rb_gsl_ran_mv_pdf_ensure(VALUE arg)
{
  struct rb_gsl_ran_mv_pdf *c = (struct rb_gsl_ran_mv_pdf *)arg;

  if (c->work) {
    gsl_vector_free(c->work);
    c->work = NULL;
  }
  return Qnil;
}

static VALUE rb_gsl_ran_mv_pdf(int argc, VALUE *argv, VALUE obj, int log_pdf)
{
  struct rb_gsl_ran_mv_pdf ctx;
  gsl_vector *x, *mu;
  gsl_matrix *L;
  size_t n;

  if (argc != 3)
    rb_raise(rb_eArgError, "wrong number of arguments (%d for 3)", argc);
  x = rb_gsl_ran_vector(argv[0], "x");
  mu = rb_gsl_ran_vector(argv[1], "mean");
  L = rb_gsl_ran_matrix(argv[2], "Cholesky factor");
  rb_gsl_ran_require_cholesky(L, "Cholesky factor");
  n = L->size1;
  rb_gsl_ran_same_length(x->size, n, "x");
  rb_gsl_ran_same_length(mu->size, n, "mean");

  ctx.x = x;
  ctx.mu = mu;
  ctx.L = L;
  ctx.log_pdf = log_pdf;
  ctx.work = gsl_vector_alloc(n);
  if (ctx.work == NULL)
    rb_raise(rb_eNoMemError, "gsl_vector_alloc failed");
  return rb_ensure(rb_gsl_ran_mv_pdf_body, (VALUE)&ctx,
                   rb_gsl_ran_mv_pdf_ensure, (VALUE)&ctx);
}

static VALUE rb_gsl_ran_multivariate_gaussian_pdf(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_mv_pdf(argc, argv, obj, 0);
}

static VALUE rb_gsl_ran_multivariate_gaussian_log_pdf(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_mv_pdf(argc, argv, obj, 1);
}

static VALUE rb_gsl_ran_multivariate_gaussian_mean(VALUE obj, VALUE xx)
{
  gsl_matrix *X;
  gsl_vector *mu;
  int status;
  size_t n;

  (void)obj;
  X = rb_gsl_ran_matrix(xx, "samples");
  if (X->size1 == 0 || X->size2 == 0)
    rb_raise(rb_eArgError, "samples must not be empty");
  n = X->size2;
  mu = gsl_vector_alloc(n);
  if (mu == NULL)
    rb_raise(rb_eNoMemError, "gsl_vector_alloc failed");
  status = gsl_ran_multivariate_gaussian_mean(X, mu);
  if (status != GSL_SUCCESS) {
    gsl_vector_free(mu);
    rb_raise(rb_eRuntimeError, "gsl_ran_multivariate_gaussian_mean failed: %s",
             gsl_strerror(status));
  }
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, mu);
}

static VALUE rb_gsl_ran_multivariate_gaussian_vcov(VALUE obj, VALUE xx)
{
  gsl_matrix *X, *sigma;
  int status;
  size_t n;

  (void)obj;
  X = rb_gsl_ran_matrix(xx, "samples");
  if (X->size1 < 2 || X->size2 == 0)
    rb_raise(rb_eArgError, "covariance needs at least two rows and one column");
  n = X->size2;
  sigma = gsl_matrix_alloc(n, n);
  if (sigma == NULL)
    rb_raise(rb_eNoMemError, "gsl_matrix_alloc failed");
  status = gsl_ran_multivariate_gaussian_vcov(X, sigma);
  if (status != GSL_SUCCESS) {
    gsl_matrix_free(sigma);
    rb_raise(rb_eRuntimeError, "gsl_ran_multivariate_gaussian_vcov failed: %s",
             gsl_strerror(status));
  }
  return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, sigma);
}

#endif /* GSL_2_2_LATER */

#ifdef GSL_2_5_LATER

static double rb_gsl_ran_df(VALUE v, size_t n)
{
  double df;

  Need_Float(v);
  df = NUM2DBL(v);
  if (!gsl_finite(df) || !(df > (double)n - 1.0))
    rb_raise(rb_eArgError, "degrees of freedom must be finite and greater than %zu",
             n - 1);
  return df;
}

static VALUE rb_gsl_ran_wishart(int argc, VALUE *argv, VALUE obj)
{
  gsl_rng *r;
  gsl_matrix *L, *result, *work;
  VALUE df_v, l_v;
  double df;
  int status;
  size_t n;

  r = rb_gsl_ran_rng_arg(argc, argv, obj, 2);
  if (rb_obj_is_kind_of(obj, cgsl_rng)) {
    df_v = argv[0];
    l_v = argv[1];
  } else {
    df_v = argv[1];
    l_v = argv[2];
  }
  L = rb_gsl_ran_matrix(l_v, "Cholesky factor");
  rb_gsl_ran_require_cholesky(L, "Cholesky factor");
  n = L->size1;
  df = rb_gsl_ran_df(df_v, n);

  result = gsl_matrix_alloc(n, n);
  work = result ? gsl_matrix_alloc(n, n) : NULL;
  if (result == NULL || work == NULL) {
    if (result)
      gsl_matrix_free(result);
    if (work)
      gsl_matrix_free(work);
    rb_raise(rb_eNoMemError, "gsl_matrix_alloc failed");
  }
  status = gsl_ran_wishart(r, df, L, result, work);
  gsl_matrix_free(work);
  if (status != GSL_SUCCESS) {
    gsl_matrix_free(result);
    rb_raise(rb_eRuntimeError, "gsl_ran_wishart failed: %s", gsl_strerror(status));
  }
  return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, result);
}

struct rb_gsl_ran_wishart_pdf {
  const gsl_matrix *X;
  const gsl_matrix *LX;
  const gsl_matrix *L;
  gsl_matrix *work;
  double df;
  int log_pdf;
};

static VALUE rb_gsl_ran_wishart_pdf_body(VALUE arg)
{
  struct rb_gsl_ran_wishart_pdf *c = (struct rb_gsl_ran_wishart_pdf *)arg;
  double result = 0.0;
  int status;

  if (c->log_pdf)
    status = gsl_ran_wishart_log_pdf(c->X, c->LX, c->df, c->L, &result, c->work);
  else
    status = gsl_ran_wishart_pdf(c->X, c->LX, c->df, c->L, &result, c->work);
  if (status != GSL_SUCCESS)
    rb_raise(rb_eRuntimeError, "Wishart pdf failed: %s", gsl_strerror(status));
  return rb_float_new(result);
}

static VALUE rb_gsl_ran_wishart_pdf_ensure(VALUE arg)
{
  struct rb_gsl_ran_wishart_pdf *c = (struct rb_gsl_ran_wishart_pdf *)arg;

  if (c->work) {
    gsl_matrix_free(c->work);
    c->work = NULL;
  }
  return Qnil;
}

static VALUE rb_gsl_ran_wishart_pdf_call(int argc, VALUE *argv, VALUE obj, int log_pdf)
{
  struct rb_gsl_ran_wishart_pdf ctx;
  size_t n;

  (void)obj;
  if (argc != 4)
    rb_raise(rb_eArgError, "wrong number of arguments (%d for 4)", argc);
  ctx.X = rb_gsl_ran_matrix(argv[0], "X");
  ctx.LX = rb_gsl_ran_matrix(argv[1], "L_X");
  ctx.L = rb_gsl_ran_matrix(argv[3], "Cholesky factor");
  rb_gsl_ran_require_square(ctx.X, "X");
  rb_gsl_ran_require_cholesky(ctx.LX, "L_X");
  rb_gsl_ran_require_cholesky(ctx.L, "Cholesky factor");
  n = ctx.L->size1;
  if (ctx.X->size1 != n || ctx.LX->size1 != n)
    rb_raise(rb_eArgError, "X, L_X, and the Cholesky factor must have the same dimension");
  ctx.df = rb_gsl_ran_df(argv[2], n);
  ctx.log_pdf = log_pdf;
  ctx.work = gsl_matrix_alloc(n, n);
  if (ctx.work == NULL)
    rb_raise(rb_eNoMemError, "gsl_matrix_alloc failed");
  return rb_ensure(rb_gsl_ran_wishart_pdf_body, (VALUE)&ctx,
                   rb_gsl_ran_wishart_pdf_ensure, (VALUE)&ctx);
}

static VALUE rb_gsl_ran_wishart_pdf(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_wishart_pdf_call(argc, argv, obj, 0);
}

static VALUE rb_gsl_ran_wishart_log_pdf(int argc, VALUE *argv, VALUE obj)
{
  return rb_gsl_ran_wishart_pdf_call(argc, argv, obj, 1);
}

#endif /* GSL_2_5_LATER */

void Init_gsl_ran(VALUE module)
{
  VALUE mgsl_ran;
  VALUE cgsl_ran_discrete;

  mgsl_ran = rb_define_module_under(module, "Ran");

  rb_define_module_function(mgsl_ran, "gaussian", rb_gsl_ran_gaussian, -1);
  rb_define_module_function(mgsl_ran, "ugaussian", rb_gsl_ran_gaussian, -1);
  rb_define_method(cgsl_rng, "gaussian", rb_gsl_ran_gaussian, -1);
  rb_define_alias(cgsl_rng, "ugaussian", "gaussian");

  rb_define_module_function(mgsl_ran, "gaussian_ratio_method",
                            rb_gsl_ran_gaussian_ratio_method, -1);
  rb_define_module_function(mgsl_ran, "ugaussian_ratio_method",
                            rb_gsl_ran_gaussian_ratio_method, -1);
  rb_define_method(cgsl_rng, "gaussian_ratio_method",
                   rb_gsl_ran_gaussian_ratio_method, -1);
  rb_define_alias(cgsl_rng, "ugaussian_ratio_method", "gaussian_ratio_method");
  rb_define_module_function(mgsl_ran,  "gaussian_pdf", rb_gsl_ran_gaussian_pdf, -1);
  rb_define_module_function(mgsl_ran,  "ugaussian_pdf", rb_gsl_ran_gaussian_pdf, -1);

  rb_define_module_function(mgsl_ran, "gaussian_tail", rb_gsl_ran_gaussian_tail, -1);
  rb_define_module_function(mgsl_ran, "ugaussian_tail", rb_gsl_ran_gaussian_tail, -1);
  rb_define_method(cgsl_rng, "gaussian_tail", rb_gsl_ran_gaussian_tail, -1);
  rb_define_alias(cgsl_rng, "ugaussian_tail", "gaussian_tail");
  rb_define_module_function(mgsl_ran,  "gaussian_tail_pdf",
                            rb_gsl_ran_gaussian_tail_pdf, -1);
  rb_define_module_function(mgsl_ran,  "ugaussian_tail_pdf",
                            rb_gsl_ran_gaussian_tail_pdf, -1);

  rb_define_module_function(mgsl_ran, "bivariate_gaussian",
                            rb_gsl_ran_bivariate_gaussian, -1);
  rb_define_method(cgsl_rng, "bivariate_gaussian",
                   rb_gsl_ran_bivariate_gaussian, -1);
  rb_define_module_function(mgsl_ran,  "bivariate_gaussian_pdf",
                            rb_gsl_ran_bivariate_gaussian_pdf, 5);

  rb_define_module_function(mgsl_ran, "exponential", rb_gsl_ran_exponential, -1);
  rb_define_method(cgsl_rng, "exponential", rb_gsl_ran_exponential, -1);
  rb_define_module_function(mgsl_ran,  "exponential_pdf",
                            rb_gsl_ran_exponential_pdf, 2);

  rb_define_module_function(mgsl_ran, "laplace", rb_gsl_ran_laplace, -1);
  rb_define_method(cgsl_rng, "laplace", rb_gsl_ran_laplace, -1);
  rb_define_module_function(mgsl_ran,  "laplace_pdf", rb_gsl_ran_laplace_pdf, 2);

  rb_define_module_function(mgsl_ran, "exppow", rb_gsl_ran_exppow, -1);
  rb_define_method(cgsl_rng, "exppow", rb_gsl_ran_exppow, -1);
  rb_define_module_function(mgsl_ran,  "exppow_pdf", rb_gsl_ran_exppow_pdf, 3);

  rb_define_module_function(mgsl_ran, "cauchy", rb_gsl_ran_cauchy, -1);
  rb_define_method(cgsl_rng, "cauchy", rb_gsl_ran_cauchy, -1);
  rb_define_module_function(mgsl_ran,  "cauchy_pdf", rb_gsl_ran_cauchy_pdf, 2);

  rb_define_module_function(mgsl_ran, "rayleigh", rb_gsl_ran_rayleigh, -1);
  rb_define_method(cgsl_rng, "rayleigh", rb_gsl_ran_rayleigh, -1);
  rb_define_module_function(mgsl_ran,  "rayleigh_pdf", rb_gsl_ran_rayleigh_pdf, 2);

  rb_define_module_function(mgsl_ran, "rayleigh_tail", rb_gsl_ran_rayleigh_tail, -1);
  rb_define_method(cgsl_rng, "rayleigh_tail", rb_gsl_ran_rayleigh_tail, -1);
  rb_define_module_function(mgsl_ran,  "rayleigh_tail_pdf",
                            rb_gsl_ran_rayleigh_tail_pdf, 3);

  rb_define_module_function(mgsl_ran, "landau", rb_gsl_ran_landau, -1);
  rb_define_method(cgsl_rng, "landau", rb_gsl_ran_landau, -1);
  rb_define_module_function(mgsl_ran,  "landau_pdf", rb_gsl_ran_landau_pdf, 1);

  rb_define_method(cgsl_rng, "levy", rb_gsl_ran_levy, -1);
  rb_define_method(cgsl_rng, "levy_skew", rb_gsl_ran_levy_skew, -1);
  rb_define_module_function(mgsl_ran, "levy", rb_gsl_ran_levy, -1);
  rb_define_module_function(mgsl_ran, "levy_skew", rb_gsl_ran_levy_skew, -1);

  rb_define_module_function(mgsl_ran, "gamma", rb_gsl_ran_gamma, -1);
  rb_define_method(cgsl_rng, "gamma", rb_gsl_ran_gamma, -1);
  rb_define_module_function(mgsl_ran,  "gamma_pdf", rb_gsl_ran_gamma_pdf, 3);

  rb_define_module_function(mgsl_ran, "flat", rb_gsl_ran_flat, -1);
  rb_define_method(cgsl_rng, "flat", rb_gsl_ran_flat, -1);
  rb_define_module_function(mgsl_ran,  "flat_pdf", rb_gsl_ran_flat_pdf, 3);

  rb_define_module_function(mgsl_ran, "lognormal", rb_gsl_ran_lognormal, -1);
  rb_define_method(cgsl_rng, "lognormal", rb_gsl_ran_lognormal, -1);
  rb_define_module_function(mgsl_ran,  "lognormal_pdf", rb_gsl_ran_lognormal_pdf, 3);

  rb_define_module_function(mgsl_ran, "chisq", rb_gsl_ran_chisq, -1);
  rb_define_method(cgsl_rng, "chisq", rb_gsl_ran_chisq, -1);
  rb_define_module_function(mgsl_ran,  "chisq_pdf", rb_gsl_ran_chisq_pdf, 2);

  rb_define_module_function(mgsl_ran, "fdist", rb_gsl_ran_fdist, -1);
  rb_define_method(cgsl_rng, "fdist", rb_gsl_ran_fdist, -1);
  rb_define_module_function(mgsl_ran,  "fdist_pdf", rb_gsl_ran_fdist_pdf, 3);

  rb_define_module_function(mgsl_ran, "tdist", rb_gsl_ran_tdist, -1);
  rb_define_method(cgsl_rng, "tdist", rb_gsl_ran_tdist, -1);
  rb_define_module_function(mgsl_ran,  "tdist_pdf", rb_gsl_ran_tdist_pdf, 2);

  rb_define_module_function(mgsl_ran, "beta", rb_gsl_ran_beta, -1);
  rb_define_method(cgsl_rng, "beta", rb_gsl_ran_beta, -1);
  rb_define_module_function(mgsl_ran,  "beta_pdf", rb_gsl_ran_beta_pdf, 3);

  rb_define_module_function(mgsl_ran, "logistic", rb_gsl_ran_logistic, -1);
  rb_define_method(cgsl_rng, "logistic", rb_gsl_ran_logistic, -1);
  rb_define_module_function(mgsl_ran,  "logistic_pdf", rb_gsl_ran_logistic_pdf, 2);

  rb_define_module_function(mgsl_ran, "pareto", rb_gsl_ran_pareto, -1);
  rb_define_method(cgsl_rng, "pareto", rb_gsl_ran_pareto, -1);
  rb_define_module_function(mgsl_ran,  "pareto_pdf", rb_gsl_ran_pareto_pdf, 3);

  rb_define_module_function(mgsl_ran, "weibull", rb_gsl_ran_weibull, -1);
  rb_define_method(cgsl_rng, "weibull", rb_gsl_ran_weibull, -1);
  rb_define_module_function(mgsl_ran,  "weibull_pdf", rb_gsl_ran_weibull_pdf, 3);

  rb_define_module_function(mgsl_ran, "gumbel1", rb_gsl_ran_gumbel1, -1);
  rb_define_method(cgsl_rng, "gumbel1", rb_gsl_ran_gumbel1, -1);
  rb_define_module_function(mgsl_ran,  "gumbel1_pdf", rb_gsl_ran_gumbel1_pdf, 3);

  rb_define_module_function(mgsl_ran, "gumbel2", rb_gsl_ran_gumbel2, -1);
  rb_define_method(cgsl_rng, "gumbel2", rb_gsl_ran_gumbel2, -1);
  rb_define_module_function(mgsl_ran,  "gumbel2_pdf", rb_gsl_ran_gumbel2_pdf, 3);

  rb_define_module_function(mgsl_ran, "poisson", rb_gsl_ran_poisson, -1);
  rb_define_method(cgsl_rng, "poisson", rb_gsl_ran_poisson, -1);
  rb_define_module_function(mgsl_ran,  "poisson_pdf", rb_gsl_ran_poisson_pdf, 2);

  rb_define_module_function(mgsl_ran, "bernoulli", rb_gsl_ran_bernoulli, -1);
  rb_define_method(cgsl_rng, "bernoulli", rb_gsl_ran_bernoulli, -1);
  rb_define_module_function(mgsl_ran,  "bernoulli_pdf", rb_gsl_ran_bernoulli_pdf, 2);

  rb_define_module_function(mgsl_ran, "binomial", rb_gsl_ran_binomial, -1);
  rb_define_method(cgsl_rng, "binomial", rb_gsl_ran_binomial, -1);
  rb_define_module_function(mgsl_ran, "binomial_tpe", rb_gsl_ran_binomial_tpe, -1);
  rb_define_method(cgsl_rng, "binomial_tpe", rb_gsl_ran_binomial_tpe, -1);
  rb_define_module_function(mgsl_ran,  "binomial_pdf", rb_gsl_ran_binomial_pdf, 3);

  rb_define_module_function(mgsl_ran, "negative_binomial",
                            rb_gsl_ran_negative_binomial, -1);
  rb_define_method(cgsl_rng, "negative_binomial", rb_gsl_ran_negative_binomial, -1);
  rb_define_module_function(mgsl_ran,  "negative_binomial_pdf", rb_gsl_ran_negative_binomial_pdf, 3);

  rb_define_module_function(mgsl_ran, "pascal", rb_gsl_ran_pascal, -1);
  rb_define_method(cgsl_rng, "pascal", rb_gsl_ran_pascal, -1);
  rb_define_module_function(mgsl_ran,  "pascal_pdf", rb_gsl_ran_pascal_pdf, 3);

  rb_define_module_function(mgsl_ran, "geometric", rb_gsl_ran_geometric, -1);
  rb_define_method(cgsl_rng, "geometric", rb_gsl_ran_geometric, -1);
  rb_define_module_function(mgsl_ran,  "geometric_pdf", rb_gsl_ran_geometric_pdf, 2);

  rb_define_module_function(mgsl_ran, "hypergeometric", rb_gsl_ran_hypergeometric, -1);
  rb_define_method(cgsl_rng, "hypergeometric", rb_gsl_ran_hypergeometric, -1);
  rb_define_module_function(mgsl_ran,  "hypergeometric_pdf",
                            rb_gsl_ran_hypergeometric_pdf, 4);

  rb_define_module_function(mgsl_ran, "logarithmic", rb_gsl_ran_logarithmic, -1);
  rb_define_method(cgsl_rng, "logarithmic", rb_gsl_ran_logarithmic, -1);
  rb_define_module_function(mgsl_ran,  "logarithmic_pdf",
                            rb_gsl_ran_logarithmic_pdf, 2);

  rb_define_module_function(mgsl_ran, "dir_2d", rb_gsl_ran_dir_2d, -1);
  rb_define_module_function(mgsl_ran, "dir_2d_trig_method",
                            rb_gsl_ran_dir_2d_trig_method, -1);
  rb_define_module_function(mgsl_ran, "dir_3d", rb_gsl_ran_dir_3d, -1);
  rb_define_module_function(mgsl_ran, "dir_nd", rb_gsl_ran_dir_nd, -1);

  rb_define_method(cgsl_rng, "dir_2d", rb_gsl_ran_dir_2d, -1);
  rb_define_method(cgsl_rng, "dir_2d_trig_method", rb_gsl_ran_dir_2d_trig_method, -1);
  rb_define_method(cgsl_rng, "dir_3d", rb_gsl_ran_dir_3d, -1);
  rb_define_method(cgsl_rng, "dir_nd", rb_gsl_ran_dir_nd, -1);

  rb_define_method(cgsl_rng, "shuffle", rb_gsl_ran_shuffle, -1);
  rb_define_module_function(mgsl_ran, "shuffle", rb_gsl_ran_shuffle, -1);
  rb_define_method(cgsl_rng, "choose", rb_gsl_ran_choose, -1);
  rb_define_singleton_method(mgsl_ran, "choose", rb_gsl_ran_choose_singleton, -1);
  rb_define_method(cgsl_rng, "sample", rb_gsl_ran_sample, 2);

  /*****/

  cgsl_ran_discrete = rb_define_class_under(mgsl_ran, "Discrete", cGSL_Object);
  rb_define_singleton_method(cgsl_ran_discrete, "alloc", rb_gsl_ran_discrete_new, 1);
  rb_define_singleton_method(cgsl_ran_discrete, "preproc", rb_gsl_ran_discrete_new, 1);
  rb_define_method(cgsl_rng, "discrete", rb_gsl_ran_discrete, 1);
  rb_define_module_function(mgsl_ran,  "discrete_pdf", rb_gsl_ran_discrete_pdf, 2);

  rb_define_method(cgsl_rng, "dirichlet", rb_gsl_ran_dirichlet, -1);
  rb_define_module_function(mgsl_ran,  "dirichlet_pdf", rb_gsl_ran_dirichlet_pdf, 2);
  rb_define_module_function(mgsl_ran,  "dirichlet_lnpdf", rb_gsl_ran_dirichlet_lnpdf, 2);

  /*  rb_define_method(cgsl_rng, "erlang", rb_gsl_ran_erlang, 2);
  rb_define_method(module, "ran_erlang_pdf", rb_gsl_ran_erlang_pdf, 3);
  rb_define_method(mgsl_ran, "erlang_pdf", rb_gsl_ran_erlang_pdf, 3);*/

  rb_define_module_function(mgsl_ran, "gaussian_ziggurat", rb_gsl_ran_gaussian_ziggurat, -1);
  rb_define_method(cgsl_rng, "gaussian_ziggurat", rb_gsl_ran_gaussian_ziggurat, -1);
  rb_define_module_function(mgsl_ran, "gamma_mt", rb_gsl_ran_gamma_mt, -1);
  rb_define_method(cgsl_rng, "gamma_mt", rb_gsl_ran_gamma_mt, -1);

#ifdef GSL_2_2_LATER
  rb_define_module_function(mgsl_ran, "multivariate_gaussian",
                            rb_gsl_ran_multivariate_gaussian, -1);
  rb_define_method(cgsl_rng, "multivariate_gaussian",
                   rb_gsl_ran_multivariate_gaussian, -1);
  rb_define_module_function(mgsl_ran, "multivariate_gaussian_pdf",
                            rb_gsl_ran_multivariate_gaussian_pdf, -1);
  rb_define_module_function(mgsl_ran, "multivariate_gaussian_log_pdf",
                            rb_gsl_ran_multivariate_gaussian_log_pdf, -1);
  rb_define_module_function(mgsl_ran, "multivariate_gaussian_mean",
                            rb_gsl_ran_multivariate_gaussian_mean, 1);
  rb_define_module_function(mgsl_ran, "multivariate_gaussian_vcov",
                            rb_gsl_ran_multivariate_gaussian_vcov, 1);
#endif

#ifdef GSL_2_5_LATER
  rb_define_module_function(mgsl_ran, "wishart", rb_gsl_ran_wishart, -1);
  rb_define_method(cgsl_rng, "wishart", rb_gsl_ran_wishart, -1);
  rb_define_module_function(mgsl_ran, "wishart_pdf", rb_gsl_ran_wishart_pdf, -1);
  rb_define_module_function(mgsl_ran, "wishart_log_pdf",
                            rb_gsl_ran_wishart_log_pdf, -1);
#endif
}
