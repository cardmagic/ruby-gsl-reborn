/*
  spline2d.c
  Ruby/GSL: Ruby extension library for GSL (GNU Scientific Library)
    (C) Copyright 2001-2006 by Yoshiki Tsunesada

  Ruby/GSL is free software: you can redistribute it and/or modify it
  under the terms of the GNU General Public License.
  This library is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY.
*/
#ifdef GSL_2_0_LATER
#include "include/rb_gsl_interp2d.h"
#include "include/rb_gsl_common.h"

extern VALUE cgsl_interp2d_accel;  /* defined in interp2d.c */
static void rb_gsl_spline2d_free(rb_gsl_spline2d *fr);

static const rb_data_type_t rb_gsl_spline2d_data_type = {
    .wrap_struct_name = "GSL::Spline2d",
    .function = {
        .dmark = NULL,
        .dfree = (void (*)(void *))rb_gsl_spline2d_free,
        .dsize = NULL,
    },
    .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static VALUE rb_gsl_spline2d_alloc(int argc, VALUE *argv, VALUE self)
{
  rb_gsl_spline2d *sp = NULL;
  const gsl_interp2d_type *T = NULL;
  double *xptr = NULL, *yptr = NULL, *zptr = NULL;
  size_t sizex = 0, sizey = 0, sizez = 0, expected_size = 0;
  size_t stridex = 1, stridey = 1, stridez = 1;

  T = get_interp2d_type(argv[0]);
  if (argc == 3) { // type, sizex, sizey
    sizex = FIX2INT(argv[1]);
    sizey = FIX2INT(argv[2]);
  }
  else if (argc == 4) { // type, xarr, yarr, zarr
    xptr = get_vector_ptr(argv[1], &stridex, &sizex);
    yptr = get_vector_ptr(argv[2], &stridey, &sizey);
    zptr = get_vector_ptr(argv[3], &stridez, &sizez);
    if (stridex != 1 || stridey != 1 || stridez != 1)
      rb_raise(rb_eArgError, "vector must be contiguous");
  }
  else {
    rb_raise(rb_eRuntimeError, "Expected args: (interp2d type, xn, yn) \
      or (interp2d type, xarr, yarr, zarr");
  }

  if (sizex == 0 || sizey == 0) rb_raise(rb_eRuntimeError, "Spline2d size not given.");
  expected_size = rb_gsl_mul_size(sizex, sizey);
  if (argc == 4 && sizez != expected_size)
    rb_raise(rb_eArgError, "z length %zu does not match %zu x %zu = %zu",
             sizez, sizex, sizey, expected_size);
  sp = ALLOC(rb_gsl_spline2d);
  sp->s = gsl_spline2d_alloc(T, sizex, sizey);
  sp->xacc = gsl_interp_accel_alloc();
  sp->yacc = gsl_interp_accel_alloc();

  if (xptr && yptr && zptr) gsl_spline2d_init(sp->s, xptr, yptr, zptr, sizex, sizey);

  return TypedData_Wrap_Struct(self, &rb_gsl_spline2d_data_type, sp);
}

static void rb_gsl_spline2d_free(rb_gsl_spline2d *fr)
{
  gsl_spline2d_free(fr->s);
  gsl_interp_accel_free(fr->xacc);
  gsl_interp_accel_free(fr->yacc);
  free((rb_gsl_interp2d*) fr);
}

static VALUE rb_gsl_spline2d_init(VALUE self, VALUE xarr, VALUE yarr, VALUE zarr)
{
  rb_gsl_spline2d *rgs = NULL;
  double *xptr = NULL, *yptr = NULL, *zptr = NULL;
  size_t xsize, ysize, zsize, expected_size;
  size_t stridex, stridey, stridez;
  xptr = get_vector_ptr(xarr, &stridex, &xsize);
  yptr = get_vector_ptr(yarr, &stridey, &ysize);
  zptr = get_vector_ptr(zarr, &stridez, &zsize);
  if (stridex != 1 || stridey != 1 || stridez != 1)
    rb_raise(rb_eArgError, "vector must be contiguous");

  TypedData_Get_Struct(self, rb_gsl_spline2d, &rb_gsl_spline2d_data_type, rgs);
  if (xsize != rgs->s->interp_object.xsize || ysize != rgs->s->interp_object.ysize) {
    rb_raise(rb_eArgError, "input size %zu x %zu does not match Spline2d size %zu x %zu",
             xsize, ysize, rgs->s->interp_object.xsize,
             rgs->s->interp_object.ysize);
  }
  expected_size = rb_gsl_mul_size(xsize, ysize);
  if (zsize != expected_size) {
    rb_raise(rb_eArgError, "z length %zu does not match %zu x %zu = %zu",
             zsize, xsize, ysize, expected_size);
  }
  gsl_spline2d_init(rgs->s, xptr, yptr, zptr, xsize, ysize);

  return self;
}

static VALUE rb_gsl_spline2d_accel(VALUE self)
{
  rb_gsl_spline2d *rgs = NULL;
  VALUE ary, xacc, yacc;
  TypedData_Get_Struct(self, rb_gsl_spline2d, &rb_gsl_spline2d_data_type, rgs);

  /* The spline owns both accelerators and frees them in rb_gsl_spline2d_free;
     each wrapper is a view that keeps the spline alive instead of freeing it. */
  ary = rb_ary_new();
  xacc = rb_gsl_keep_parent(
      TypedData_Wrap_Struct(cgsl_interp2d_accel, &gsl_interp_accel_borrowed_data_type, rgs->xacc),
      self);
  rb_ary_push(ary, xacc);
  yacc = rb_gsl_keep_parent(
      TypedData_Wrap_Struct(cgsl_interp2d_accel, &gsl_interp_accel_borrowed_data_type, rgs->yacc),
      self);
  rb_ary_push(ary, yacc);
  RB_GC_GUARD(ary);

  return ary;
}

static VALUE rb_gsl_spline2d_evaluate(VALUE self, VALUE xx, VALUE yy,
  double (*eval)(const gsl_spline2d *, double, double, gsl_interp_accel *, 
    gsl_interp_accel *))
{ 
  VALUE is_swapped = rb_cvar_get(CLASS_OF(self), rb_intern("@@swapped"));
  VALUE temp;

  if (is_swapped != Qnil && is_swapped == Qtrue) {
    temp = xx;
    xx = yy;
    yy = temp;
  }
  
  rb_gsl_spline2d *rgs = NULL;
  gsl_vector *vx = NULL, *vy = NULL, *vnew = NULL;
  gsl_matrix *mx = NULL, *my = NULL, *mnew = NULL;
  VALUE ary, x, y;
  double val;
  size_t i, j;

  TypedData_Get_Struct(self, rb_gsl_spline2d, &rb_gsl_spline2d_data_type, rgs);

  if (CLASS_OF(xx) == rb_cRange) xx = rb_gsl_range2ary(xx);
  if (CLASS_OF(yy) == rb_cRange) yy = rb_gsl_range2ary(yy);

  if (TYPE(xx) != TYPE(yy)) {
    rb_raise(rb_eTypeError,"xx and yy must be same type. xx = %d yy = %d.",
      TYPE(xx), TYPE(yy));
  }

  switch (TYPE(xx)) {
  case T_FIXNUM:  case T_BIGNUM:  case T_FLOAT:
    Need_Float(xx);
    return rb_float_new((*eval)(rgs->s, NUM2DBL(xx), NUM2DBL(yy),
      rgs->xacc, rgs->yacc));
  case T_ARRAY:
    if (RARRAY_LEN(xx) != RARRAY_LEN(yy)) {
      rb_raise(rb_eRuntimeError, "xx and yy must be same sized Array.");
    }
    ary = rb_ary_new2(RARRAY_LEN(xx));

    for (i = 0; i < (unsigned)RARRAY_LEN(xx); i++) {
      x = rb_ary_entry(xx, i);
      y = rb_ary_entry(yy, i);
      Need_Float(x);
      Need_Float(y);

      val = (*eval)(rgs->s, NUM2DBL(x), NUM2DBL(y), rgs->xacc, rgs->yacc);
      rb_ary_store(ary, i, rb_float_new(val));
    }
    return ary;
  default:
    if (VECTOR_P(xx)) {
      TypedData_Get_Struct(xx, gsl_vector, &gsl_vector_data_type, vx);
      TypedData_Get_Struct(yy, gsl_vector, &gsl_vector_data_type, vy);
      if (vx->size != vy->size) {
        rb_raise(rb_eRuntimeError, "xx and yy must be same size Vectors.");
      }
      vnew = gsl_vector_alloc(vx->size);

      for (i = 0; i < vx->size; i++) {
        val = (*eval)(rgs->s, gsl_vector_get(vx, i), gsl_vector_get(vy, i), 
          rgs->xacc, rgs->yacc);
        gsl_vector_set(vnew, i, val);
      }
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
    } else if (MATRIX_P(xx)) {
      TypedData_Get_Struct(xx, gsl_matrix, &gsl_matrix_data_type, mx);
      TypedData_Get_Struct(xx, gsl_matrix, &gsl_matrix_data_type, my);

      if ((mx->size1 != my->size1) || (mx->size2 != my->size2)) {
        rb_raise(rb_eRuntimeError, "xx and yy must be same sized Matrices.");
      }
      mnew = gsl_matrix_alloc(mx->size1, mx->size2);
      for (i = 0; i < mx->size1; i++) {
        for (j = 0; j < mx->size2; j++) {
          val = (*eval)(rgs->s, gsl_matrix_get(mx, i, j),
            gsl_matrix_get(my, i, j), rgs->xacc, rgs->yacc);
          gsl_matrix_set(mnew, i, j, val);
        }
      }
      return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
    } else {
      rb_raise(rb_eTypeError, "wrong argument type %s", rb_class2name(CLASS_OF(xx)));
    }
  }
}

static VALUE rb_gsl_spline2d_eval(VALUE self, VALUE xx, VALUE yy)
{ 
  return rb_gsl_spline2d_evaluate(self, xx, yy, gsl_spline2d_eval);
}

#ifdef GSL_2_7_LATER
static double rb_spline2d_eval_extrap_e(const gsl_spline2d *interp, double x, double y,
  gsl_interp_accel *xacc, gsl_interp_accel *yacc)
{
  double z = 0.0;
  int status = gsl_spline2d_eval_extrap_e(interp, x, y, xacc, yacc, &z);

  if (status != GSL_SUCCESS)
    rb_gsl_error_handler("gsl_spline2d_eval_extrap_e", __FILE__, __LINE__, status);
  return z;
}

static VALUE rb_gsl_spline2d_eval_extrap(VALUE self, VALUE xx, VALUE yy)
{
  return rb_gsl_spline2d_evaluate(self, xx, yy, gsl_spline2d_eval_extrap);
}

static VALUE rb_gsl_spline2d_eval_extrap_e(VALUE self, VALUE xx, VALUE yy)
{
  return rb_gsl_spline2d_evaluate(self, xx, yy, rb_spline2d_eval_extrap_e);
}
#endif

static VALUE rb_gsl_spline2d_info(VALUE self)
{
  rb_gsl_spline2d *p = NULL;
  VALUE str;
  TypedData_Get_Struct(self, rb_gsl_spline2d, &rb_gsl_spline2d_data_type, p);
  str = rb_sprintf("Class:      %s\n", rb_class2name(CLASS_OF(self)));
  rb_str_catf(str, "SuperClass: %s\n", rb_class2name(RCLASS_SUPER(CLASS_OF(self))));
  rb_str_catf(str, "Type:       %s\n", gsl_interp2d_name(&p->s->interp_object));
  rb_str_catf(str, "xmin:       %f\n", p->s->interp_object.xmin);
  rb_str_catf(str, "xmax:       %f\n", p->s->interp_object.xmax);
  rb_str_catf(str, "ymin:       %f\n", p->s->interp_object.ymin);
  rb_str_catf(str, "ymax:       %f\n", p->s->interp_object.ymax);
  rb_str_catf(str, "xSize:       %d\n", (int) p->s->interp_object.xsize);
  rb_str_catf(str, "ySize:       %d\n", (int) p->s->interp_object.ysize);
  return str;
}

void Init_gsl_spline2d(VALUE module)
{
  VALUE cgsl_spline2d;

  cgsl_spline2d = rb_define_class_under(module, "Spline2d", cGSL_Object);

  rb_define_singleton_method(cgsl_spline2d, "alloc", rb_gsl_spline2d_alloc, -1);

  /*****/

  rb_define_method(cgsl_spline2d, "init", rb_gsl_spline2d_init, 3);
  rb_define_method(cgsl_spline2d, "accel", rb_gsl_spline2d_accel, 0);
  rb_define_method(cgsl_spline2d, "eval", rb_gsl_spline2d_eval, 2);
#ifdef GSL_2_7_LATER
  rb_define_method(cgsl_spline2d, "eval_extrap", rb_gsl_spline2d_eval_extrap, 2);
  rb_define_method(cgsl_spline2d, "eval_extrap_e", rb_gsl_spline2d_eval_extrap_e, 2);
#endif
  rb_define_alias(cgsl_spline2d, "[]", "eval");
  rb_define_method(cgsl_spline2d, "info", rb_gsl_spline2d_info, 0);
}
#endif
