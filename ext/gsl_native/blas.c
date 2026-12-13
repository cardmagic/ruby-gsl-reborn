/*
  blas.c
  Ruby/GSL: Ruby extension library for GSL (GNU Scientific Library)
    (C) Copyright 2001-2006 by Yoshiki Tsunesada

  Ruby/GSL is free software: you can redistribute it and/or modify it
  under the terms of the GNU General Public License.
  This library is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY.
*/

#include <gsl/gsl_blas.h>
#include "include/rb_gsl_common.h"
#include "include/rb_gsl_array.h"
#include "include/rb_gsl_blas.h"

static int blas_flag(VALUE v, const char *name, int first, int last)
{
  int x;
  CHECK_FIXNUM(v);
  x = FIX2INT(v);
  if (x < first || x > last)
    rb_raise(rb_eArgError, "invalid %s flag %d", name, x);
  return x;
}

CBLAS_TRANSPOSE_t rb_gsl_blas_trans(VALUE v)
{
  return (CBLAS_TRANSPOSE_t) blas_flag(v, "transpose", CblasNoTrans, CblasConjTrans);
}

CBLAS_UPLO_t rb_gsl_blas_uplo(VALUE v)
{
  return (CBLAS_UPLO_t) blas_flag(v, "uplo", CblasUpper, CblasLower);
}

CBLAS_DIAG_t rb_gsl_blas_diag(VALUE v)
{
  return (CBLAS_DIAG_t) blas_flag(v, "diag", CblasNonUnit, CblasUnit);
}

CBLAS_SIDE_t rb_gsl_blas_side(VALUE v)
{
  return (CBLAS_SIDE_t) blas_flag(v, "side", CblasLeft, CblasRight);
}

void Init_gsl_blas1(VALUE module);
void Init_gsl_blas2(VALUE module);
void Init_gsl_blas3(VALUE module);

void Init_gsl_blas(VALUE module)
{
  VALUE mgsl_blas;
  mgsl_blas = rb_define_module_under(module, "Blas");

  Init_gsl_blas1(mgsl_blas);
  Init_gsl_blas2(mgsl_blas);
  Init_gsl_blas3(mgsl_blas);
}
