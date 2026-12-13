/*
  rb_gsl_blas.h
  Ruby/GSL: Ruby extension library for GSL (GNU Scientific Library)

  Ruby/GSL is free software: you can redistribute it and/or modify it
  under the terms of the GNU General Public License.
  This library is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY.
*/

#ifndef ___RB_GSL_BLAS_H___
#define ___RB_GSL_BLAS_H___

#include <ruby.h>
#include <gsl/gsl_blas_types.h>

/* Convert a Ruby flag to a CBLAS enum. CBLAS aborts the whole process on
   a value outside the enum, so these raise ArgumentError instead. */
CBLAS_TRANSPOSE_t rb_gsl_blas_trans(VALUE v);
CBLAS_UPLO_t rb_gsl_blas_uplo(VALUE v);
CBLAS_DIAG_t rb_gsl_blas_diag(VALUE v);
CBLAS_SIDE_t rb_gsl_blas_side(VALUE v);

#endif
