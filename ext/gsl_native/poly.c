/*
  poly.c
  Ruby/GSL: Ruby extension library for GSL (GNU Scientific Library)
    (C) Copyright 2001-2006 by Yoshiki Tsunesada

  Ruby/GSL is free software: you can redistribute it and/or modify it
  under the terms of the GNU General Public License.
  This library is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY.
*/

#include "include/rb_gsl_poly.h"
#include "include/rb_gsl_array.h"
#include "include/rb_gsl_common.h"

void Init_gsl_poly_init(VALUE module);
void Init_gsl_poly_int_init(VALUE module);
void Init_gsl_poly2(VALUE module);

/* Shared by the double and int templates: gsl_poly_complex_solve needs at
 * least two coefficients, and its balancing loop never ends on an infinite
 * one. Frees a before raising. */
static void poly_check_coefficients(gsl_vector *a, size_t size)
{
  size_t i;
  if (size < 2) {
    gsl_vector_free(a);
    rb_raise(rb_eArgError, "a polynomial needs at least two coefficients");
  }
  for (i = 0; i < size; i++) {
    if (gsl_finite(gsl_vector_get(a, i))) continue;
    gsl_vector_free(a);
    rb_raise(rb_eArgError, "polynomial coefficients must be finite");
  }
}

/* Poly::Int deconv divides by the divisor's leading coefficient. INT_MIN / -1
 * traps (SIGFPE), so negate in unsigned arithmetic and wrap like the other
 * integer arithmetic does. */
static int poly_int_div(int x, int a)
{
  if (a == -1) return (int) (0u - (unsigned int) x);
  return x / a;
}

#define BASE_DOUBLE
#include "include/templates_on.h"
#include "poly_source.h"
#include "include/templates_off.h"
void Init_gsl_poly(VALUE module)
{
  Init_gsl_poly_init(module);
}

#undef  BASE_DOUBLE

#define BASE_INT
#include "include/templates_on.h"
#include "poly_source.h"
#include "include/templates_off.h"
void Init_gsl_poly_int(VALUE module)
{
  Init_gsl_poly_int_init(module);
}
#undef  BASE_INT
