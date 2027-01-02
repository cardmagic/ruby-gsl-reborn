/*
  spline.c
  Ruby/GSL: Ruby extension library for GSL (GNU Scientific Library)
    (C) Copyright 2001-2006 by Yoshiki Tsunesada

  Ruby/GSL is free software: you can redistribute it and/or modify it
  under the terms of the GNU General Public License.
  This library is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY.
*/

#include "include/rb_gsl_interp.h"

extern VALUE cgsl_interp_accel;  /* defined in interp.c */

void rb_gsl_spline_free(rb_gsl_spline *sp);

static VALUE rb_gsl_spline_new(int argc, VALUE *argv, VALUE klass)
{
  rb_gsl_spline *sp = NULL;
  const gsl_interp_type *T = NULL;
  double *ptrx = NULL, *ptry = NULL;
  size_t sizex = 0, sizey = 0, size = 0, given_size = 0, stride = 1;
  int have_size = 0, have_x = 0, have_y = 0, i;
  for (i = 0; i < argc; i++) {
    switch (TYPE(argv[i])) {
    case T_STRING:
      T = get_interp_type(argv[i]);
      break;
    case T_FIXNUM:
      if (T) {
        given_size = FIX2INT(argv[i]);
        have_size = 1;
      } else T = get_interp_type(argv[i]);
      break;
    default:
      if (!have_x) {
        ptrx = get_vector_ptr(argv[i], &stride, &sizex);
        have_x = 1;
        if (stride != 1) rb_raise(rb_eArgError, "vector must be contiguous");
      } else {
        ptry = get_vector_ptr(argv[i], &stride, &sizey);
        have_y = 1;
        if (stride != 1) rb_raise(rb_eArgError, "vector must be contiguous");
        size = GSL_MIN_INT(sizex, sizey);
      }
      break;
    }
  }
  if (have_size) size = given_size;
  if (have_x && have_y && sizex != sizey)
    rb_raise(rb_eArgError, "x and y must have the same length (%zu != %zu)",
             sizex, sizey);
  if (have_x && have_y && have_size && given_size != sizex)
    rb_raise(rb_eArgError, "spline size %zu does not match data length %zu",
             given_size, sizex);
  if (size == 0) rb_raise(rb_eRuntimeError, "spline size is not given.");
  sp = ALLOC(rb_gsl_spline);
  if (T == NULL) T = gsl_interp_cspline;
  sp->s = gsl_spline_alloc(T, size);
  sp->a = gsl_interp_accel_alloc();
  if (have_x && have_y) gsl_spline_init(sp->s, ptrx, ptry, size);
  return TypedData_Wrap_Struct(klass, &rb_gsl_spline_data_type, sp);
}

void rb_gsl_spline_free(rb_gsl_spline *sp)
{
  gsl_spline_free(sp->s);
  gsl_interp_accel_free(sp->a);
  free((rb_gsl_spline *) sp);
}

/* The array inputs are copied into temporary GSL vectors before
   gsl_spline_init. rb_ensure frees both temporaries when an element does not
   convert to Float or gsl_spline_init raises. */
typedef struct {
  gsl_spline *p;
  VALUE xxa;
  VALUE yya;
  size_t size;
  double *ptr1;
  double *ptr2;
  int flagx;
  int flagy;
  gsl_vector *xa;
  gsl_vector *ya;
} rb_gsl_spline_init_ctx;

static VALUE rb_gsl_spline_init_body(VALUE arg)
{
  rb_gsl_spline_init_ctx *c = (rb_gsl_spline_init_ctx *) arg;
  size_t i;
  if (c->flagx) {
    c->xa = gsl_vector_alloc(c->size);
    for (i = 0; i < c->size; i++)
      gsl_vector_set(c->xa, i, NUM2DBL(rb_ary_entry(c->xxa, i)));
    c->ptr1 = c->xa->data;
  }
  if (c->flagy) {
    c->ya = gsl_vector_alloc(c->size);
    for (i = 0; i < c->size; i++)
      gsl_vector_set(c->ya, i, NUM2DBL(rb_ary_entry(c->yya, i)));
    c->ptr2 = c->ya->data;
  }
  gsl_spline_init(c->p, c->ptr1, c->ptr2, c->size);
  return Qnil;
}

static VALUE rb_gsl_spline_init_free(VALUE arg)
{
  rb_gsl_spline_init_ctx *c = (rb_gsl_spline_init_ctx *) arg;
  if (c->xa != NULL) {
    gsl_vector_free(c->xa);
    c->xa = NULL;
  }
  if (c->ya != NULL) {
    gsl_vector_free(c->ya);
    c->ya = NULL;
  }
  return Qnil;
}

static VALUE rb_gsl_spline_init(VALUE obj, VALUE xxa, VALUE yya)
{
  rb_gsl_spline *sp = NULL;
  gsl_spline *p = NULL;
  gsl_vector *xa = NULL, *ya = NULL;
  rb_gsl_spline_init_ctx ctx;
  size_t size, ysize = 0;
  double *ptr1 = NULL, *ptr2 = NULL;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, sp);
  p = sp->s;
  if (TYPE(xxa) == T_ARRAY) {
    size = RARRAY_LEN(xxa);
#ifdef HAVE_NMATRIX_H
  } else if (NM_IsNMatrix(xxa)) {
    NM_DENSE_STORAGE *nmx = NULL;
    nmx = NM_STORAGE_DENSE(xxa);
    if (nmx->dtype != FLOAT64)
      rb_raise(rb_eTypeError, "NMatrix must be :float64");
    size = NM_DENSE_COUNT(xxa);
    ptr1 = (double *) nmx->elements;
#endif
  } else {
    Data_Get_Vector(xxa, xa);
    if (xa->stride != 1)
      rb_raise(rb_eArgError, "vector must be contiguous");
    size = xa->size;
    ptr1 = xa->data;
  }
  if (TYPE(yya) == T_ARRAY) {
    ysize = RARRAY_LEN(yya);
#ifdef HAVE_NMATRIX_H
  } else if (NM_IsNMatrix(yya)) {
    NM_DENSE_STORAGE *nmy;
    nmy = NM_STORAGE_DENSE(yya);
    if (nmy->dtype != FLOAT64)
      rb_raise(rb_eTypeError, "NMatrix must be :float64");
    ysize = NM_DENSE_COUNT(yya);
    ptr2 = (double *) nmy->elements;
#endif
  } else {
    Data_Get_Vector(yya, ya);
    if (ya->stride != 1)
      rb_raise(rb_eArgError, "vector must be contiguous");
    ysize = ya->size;
    ptr2 = ya->data;
  }
  if (ysize != size) {
    rb_raise(rb_eArgError, "x and y must have the same length (%zu != %zu)",
             size, ysize);
  }
  if (p->size != size) {
    rb_raise(rb_eArgError, "data length %zu does not match spline size %zu",
             size, p->size);
  }
  ctx.p = p;
  ctx.xxa = xxa;
  ctx.yya = yya;
  ctx.size = size;
  ctx.ptr1 = ptr1;
  ctx.ptr2 = ptr2;
  ctx.flagx = (TYPE(xxa) == T_ARRAY);
  ctx.flagy = (TYPE(yya) == T_ARRAY);
  ctx.xa = NULL;
  ctx.ya = NULL;
  rb_ensure(rb_gsl_spline_init_body, (VALUE) &ctx,
            rb_gsl_spline_init_free, (VALUE) &ctx);
  RB_GC_GUARD(xxa);
  RB_GC_GUARD(yya);
  return obj;
}

static VALUE rb_gsl_spline_accel(VALUE obj)
{
  rb_gsl_spline *rgi = NULL;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, rgi);
  return rb_gsl_keep_parent(
      TypedData_Wrap_Struct(cgsl_interp_accel, &gsl_interp_accel_borrowed_data_type, rgi->a),
      obj);
}

static VALUE rb_gsl_spline_evaluate(VALUE obj, VALUE xx,
                                    double (*eval)(const gsl_spline *, double,
                                                   gsl_interp_accel *))
{
  rb_gsl_spline *rgs = NULL;
  gsl_vector *v = NULL, *vnew = NULL;
  gsl_matrix *m = NULL, *mnew = NULL;
  VALUE ary, x;
  double val;
  size_t n, i, j;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, rgs);
  if (CLASS_OF(xx) == rb_cRange) xx = rb_gsl_range2ary(xx);
  switch (TYPE(xx)) {
  case T_FIXNUM:  case T_BIGNUM:  case T_FLOAT:
    Need_Float(xx);
    return rb_float_new((*eval)(rgs->s, NUM2DBL(xx), rgs->a));
    break;
  case T_ARRAY:
    //    n = RARRAY(xx)->len;
    n = RARRAY_LEN(xx);
    ary = rb_ary_new2(n);
    for (i = 0; i < n; i++) {
      x = rb_ary_entry(xx, i);
      Need_Float(x);
      val = (*eval)(rgs->s, NUM2DBL(x), rgs->a);
      rb_ary_store(ary, i, rb_float_new(val));
    }
    return ary;
    break;
  default:
#ifdef HAVE_NARRAY_H
    if (NA_IsNArray(xx)) {
      double *ptr1 = NULL, *ptr2 = NULL;
      struct NARRAY *na = NULL;
      GetNArray(xx, na);
      ptr1 = (double *) na->ptr;
      n = na->total;
      ary = na_make_object(NA_DFLOAT, na->rank, na->shape, CLASS_OF(xx));
      ptr2 = NA_PTR_TYPE(ary, double*);
      for (i = 0; i < n; i++)
        ptr2[i] = (*eval)(rgs->s, ptr1[i], rgs->a);
      return ary;
    }
#endif

#ifdef HAVE_NMATRIX_H
    if (NM_IsNMatrix(xx)) {
      double *ptr1 = NULL, *ptr2 = NULL;
      NM_DENSE_STORAGE *nm = NULL;
      nm = NM_STORAGE_DENSE(xx);
      n = NM_DENSE_COUNT(xx);
      ptr1 = (double *) nm->elements;
      ary = rb_nmatrix_dense_create(FLOAT64, nm->shape, nm->dim, nm->elements, n);
      ptr2 = (double*)NM_DENSE_ELEMENTS(ary);
      for (i = 0; i < n; i++)
        ptr2[i] = (*eval)(rgs->s, ptr1[i], rgs->a);
      return ary;
    }
#endif
    if (VECTOR_P(xx)) {
      TypedData_Get_Struct(xx, gsl_vector, &gsl_vector_data_type, v);
      vnew = gsl_vector_alloc(v->size);
      for (i = 0; i < v->size; i++) {
        val = (*eval)(rgs->s, gsl_vector_get(v, i), rgs->a);
        gsl_vector_set(vnew, i, val);
      }
      return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
    } else if (MATRIX_P(xx)) {
      TypedData_Get_Struct(xx, gsl_matrix, &gsl_matrix_data_type, m);
      mnew = gsl_matrix_alloc(m->size1, m->size2);
      for (i = 0; i < m->size1; i++) {
        for (j = 0; j < m->size2; j++) {
          val = (*eval)(rgs->s, gsl_matrix_get(m, i, j), rgs->a);
          gsl_matrix_set(mnew, i, j, val);
        }
      }
      return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
    } else {
      rb_raise(rb_eTypeError, "wrong argument type %s", rb_class2name(CLASS_OF(xx)));
    }
    break;
  }

  /* never reach here */
  return Qnil;
}

static VALUE rb_gsl_spline_eval(VALUE obj, VALUE xx)
{
  return rb_gsl_spline_evaluate(obj, xx, gsl_spline_eval);
}

static VALUE rb_gsl_spline_eval_deriv(VALUE obj, VALUE xx)
{
  return rb_gsl_spline_evaluate(obj, xx, gsl_spline_eval_deriv);
}

static VALUE rb_gsl_spline_eval_deriv2(VALUE obj, VALUE xx)
{
  return rb_gsl_spline_evaluate(obj, xx, gsl_spline_eval_deriv2);
}

static VALUE rb_gsl_spline_eval_integ(VALUE obj, VALUE aa, VALUE bb)
{
  rb_gsl_spline *sp = NULL;
  gsl_spline *s = NULL;
  gsl_interp_accel *acc = NULL;
  double a, b;
  Need_Float(aa);
  Need_Float(bb);
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, sp);
  s = sp->s;
  acc = sp->a;
  a = NUM2DBL(aa);
  b = NUM2DBL(bb);
  return rb_float_new(gsl_spline_eval_integ(s, a, b, acc));
}

static VALUE rb_gsl_spline_find(VALUE obj, VALUE vv, VALUE xx)
{
  rb_gsl_spline *sp = NULL;
  double *ptr = NULL, x;
  size_t size, stride, index, owner_size;
  Need_Float(xx);
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, sp);
  owner_size = sp->s->size;
  ptr = get_vector_ptr(vv, &stride, &size);
  if (size < 2) rb_raise(rb_eArgError, "vector must have at least two elements");
  if (stride != 1) rb_raise(rb_eArgError, "vector must be contiguous");
  /* gsl_interp_accel_find reads x_array[cache + 1] before checking bounds */
  if (sp->a->cache >= size - 1) gsl_interp_accel_reset(sp->a);
  x = NUM2DBL(xx);
  index = gsl_interp_accel_find(sp->a, ptr, size, x);
  /* A lookup in a longer vector can leave a cache index past the spline's
     own array, which eval reuses this accelerator with. */
  if (owner_size < 2 || sp->a->cache >= owner_size - 1) gsl_interp_accel_reset(sp->a);
  RB_GC_GUARD(vv);
  return INT2FIX((int) index);
}

static VALUE rb_gsl_spline_eval_e(VALUE obj, VALUE xx)
{
  rb_gsl_spline *rgs = NULL;
  double val;
  int status;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, rgs);
  Need_Float(xx);
  status = gsl_spline_eval_e(rgs->s, NUM2DBL(xx), rgs->a, &val);
  switch (status) {
  case GSL_EDOM:
    rb_gsl_error_handler("gsl_spline_eval_e error", __FILE__, __LINE__, status);
    break;
  default:
    return rb_float_new(val);
    break;
  }
  return Qnil;
}

static VALUE rb_gsl_spline_eval_deriv_e(VALUE obj, VALUE xx)
{
  rb_gsl_spline *rgs = NULL;
  double val;
  int status;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, rgs);
  Need_Float(xx);
  status = gsl_spline_eval_deriv_e(rgs->s, NUM2DBL(xx), rgs->a, &val);
  switch (status) {
  case GSL_EDOM:
    rb_gsl_error_handler("gsl_spline_eval_deriv_e error", __FILE__, __LINE__, status);
    break;
  default:
    return rb_float_new(val);
    break;
  }
  return Qnil;
}

static VALUE rb_gsl_spline_eval_deriv2_e(VALUE obj, VALUE xx)
{
  rb_gsl_spline *rgs = NULL;
  double val;
  int status;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, rgs);
  Need_Float(xx);
  status = gsl_spline_eval_deriv2_e(rgs->s, NUM2DBL(xx), rgs->a, &val);
  switch (status) {
  case GSL_EDOM:
    rb_gsl_error_handler("gsl_spline_eval_deriv2_e error", __FILE__, __LINE__, status);
    break;
  default:
    return rb_float_new(val);
    break;
  }
  return Qnil;
}

static VALUE rb_gsl_spline_eval_integ_e(VALUE obj, VALUE a, VALUE b)
{
  rb_gsl_spline *rgs = NULL;
  double val;
  int status;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, rgs);
  Need_Float(a); Need_Float(b);
  status = gsl_spline_eval_integ_e(rgs->s, NUM2DBL(a), NUM2DBL(b), rgs->a, &val);
  switch (status) {
  case GSL_EDOM:
    rb_gsl_error_handler("gsl_spline_eval_integ_e error", __FILE__, __LINE__, status);
    break;
  default:
    return rb_float_new(val);
    break;
  }
  return Qnil;
}

static VALUE rb_gsl_spline_info(VALUE obj)
{
  rb_gsl_spline *p = NULL;
  VALUE str;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, p);
  str = rb_sprintf("Class:      %s\n", rb_class2name(CLASS_OF(obj)));
  rb_str_catf(str, "SuperClass: %s\n", rb_class2name(RCLASS_SUPER(CLASS_OF(obj))));
  rb_str_catf(str, "Type:       %s\n", gsl_interp_name(p->s->interp));
  rb_str_catf(str, "xmin:       %f\n", p->s->interp->xmin);
  rb_str_catf(str, "xmax:       %f\n", p->s->interp->xmax);
  rb_str_catf(str, "Size:       %d\n", (int) p->s->size);
  return str;
}

static VALUE rb_gsl_spline_name(VALUE obj)
{
  rb_gsl_spline *p = NULL;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, p);
  return rb_str_new2(gsl_spline_name(p->s));
}
static VALUE rb_gsl_spline_min_size(VALUE obj)
{
  rb_gsl_spline *sp = NULL;
  TypedData_Get_Struct(obj, rb_gsl_spline, &rb_gsl_spline_data_type, sp);
  return UINT2NUM(gsl_spline_min_size(sp->s));
}

void Init_gsl_spline(VALUE module)
{
  VALUE cgsl_spline;

  cgsl_spline = rb_define_class_under(module, "Spline", cGSL_Object);

  rb_define_singleton_method(cgsl_spline, "alloc", rb_gsl_spline_new, -1);

  /*****/

  rb_define_method(cgsl_spline, "init", rb_gsl_spline_init, 2);
  rb_define_method(cgsl_spline, "accel", rb_gsl_spline_accel, 0);
  rb_define_method(cgsl_spline, "eval", rb_gsl_spline_eval, 1);
  rb_define_alias(cgsl_spline, "[]", "eval");
  rb_define_method(cgsl_spline, "eval_deriv", rb_gsl_spline_eval_deriv, 1);
  rb_define_alias(cgsl_spline, "deriv", "eval_deriv");
  rb_define_method(cgsl_spline, "eval_deriv2", rb_gsl_spline_eval_deriv2, 1);
  rb_define_alias(cgsl_spline, "deriv2", "eval_deriv2");
  rb_define_method(cgsl_spline, "eval_integ", rb_gsl_spline_eval_integ, 2);
  rb_define_alias(cgsl_spline, "integ", "eval_integ");

  rb_define_method(cgsl_spline, "name", rb_gsl_spline_name, 0);
  rb_define_alias(cgsl_spline, "type", "name");

  rb_define_method(cgsl_spline, "find", rb_gsl_spline_find, 2);
  rb_define_alias(cgsl_spline, "accel_find", "find");

  rb_define_method(cgsl_spline, "eval_e", rb_gsl_spline_eval_e, 1);
  rb_define_method(cgsl_spline, "eval_deriv_e", rb_gsl_spline_eval_deriv_e, 1);
  rb_define_alias(cgsl_spline, "deriv_e", "eval_deriv_e");
  rb_define_method(cgsl_spline, "eval_deriv2_e", rb_gsl_spline_eval_deriv2_e, 1);
  rb_define_alias(cgsl_spline, "deri2v_e", "eval_deriv2_e");
  rb_define_method(cgsl_spline, "eval_integ_e", rb_gsl_spline_eval_integ_e, 2);
  rb_define_alias(cgsl_spline, "integ_e", "eval_integ_e");

  rb_define_method(cgsl_spline, "info", rb_gsl_spline_info, 0);

  rb_define_method(cgsl_spline, "min_size", rb_gsl_spline_min_size, 0);
}
