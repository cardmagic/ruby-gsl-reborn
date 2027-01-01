/*
  interp.c
  Ruby/GSL: Ruby extension library for GSL (GNU Scientific Library)
    (C) Copyright 2001-2006 by Yoshiki Tsunesada

  Ruby/GSL is free software: you can redistribute it and/or modify it
  under the terms of the GNU General Public License.
  This library is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY.
*/

#include "include/rb_gsl_interp.h"

VALUE cgsl_interp_accel; /* this is used also in spline.c */
extern VALUE cgsl_vector, cgsl_matrix;

void rb_gsl_interp_free(rb_gsl_interp *sp);

static VALUE rb_gsl_interp_new(int argc, VALUE *argv, VALUE klass)
{
  rb_gsl_interp *sp = NULL;
  const gsl_interp_type *T = NULL;
  double *ptrx = NULL, *ptry = NULL;
  size_t sizex = 0, sizey = 0, size = 0, stride = 1;
  int i;
  VALUE vx = Qnil, vy = Qnil;
  for (i = 0; i < argc; i++) {
    switch (TYPE(argv[i])) {
    case T_STRING:
      T = get_interp_type(argv[i]);
      break;
    case T_FIXNUM:
      if (T) size = FIX2INT(argv[i]);
      else T = get_interp_type(argv[i]);
      break;
    default:
      if (ptrx == NULL) {
        vx = argv[i];
        ptrx = get_vector_ptr(vx, &stride, &sizex);
      } else {
        vy = argv[i];
        ptry = get_vector_ptr(vy, &stride, &sizey);
        size = GSL_MIN_INT(sizex, sizey);
      }
      break;
    }
  }
  if (size == 0) rb_raise(rb_eRuntimeError, "interp size is not given.");
  sp = ALLOC(rb_gsl_interp);
  sp->initialized = 0;
  if (T == NULL) T = gsl_interp_cspline;
  sp->p = gsl_interp_alloc(T, size);
  if (sp->p == NULL) {
    free(sp);
    rb_raise(rb_eNoMemError, "gsl_interp_alloc failed");
  }
  /* alloc leaves the domain unset; keep eval deterministic until init. */
  sp->p->xmin = GSL_NAN;
  sp->p->xmax = GSL_NAN;
  sp->a = gsl_interp_accel_alloc();
  if (ptrx && ptry) {
    gsl_interp_init(sp->p, ptrx, ptry, size);
    sp->initialized = 1;
  }
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vy);
  return TypedData_Wrap_Struct(klass, &rb_gsl_interp_data_type, sp);
}

void rb_gsl_interp_free(rb_gsl_interp *sp)
{
  gsl_interp_free(sp->p);
  gsl_interp_accel_free(sp->a);
  free((rb_gsl_interp *) sp);
}

static void rb_gsl_interp_prepare(rb_gsl_interp *rgi, VALUE xxa, VALUE yya,
                                  double **ptrx, double **ptry)
{
  size_t sizex, sizey, stridex, stridey;
  *ptrx = get_vector_ptr(xxa, &stridex, &sizex);
  if (sizex != rgi->p->size)
    rb_raise(rb_eTypeError, "size mismatch (xa:%d != %d)", (int) sizex, (int) rgi->p->size);
  *ptry = get_vector_ptr(yya, &stridey, &sizey);
  if (sizey != rgi->p->size)
    rb_raise(rb_eTypeError, "size mismatch (ya:%d != %d)", (int) sizey, (int) rgi->p->size);
  if (!rgi->initialized) {
    gsl_interp_init(rgi->p, *ptrx, *ptry, rgi->p->size);
    rgi->initialized = 1;
  }
}

static VALUE rb_gsl_interp_init(VALUE obj, VALUE xxa, VALUE yya)
{
  rb_gsl_interp *rgi = NULL;
  double *ptrx = NULL, *ptry = NULL;
  size_t sizex, sizey, stridex, stridey;
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  ptrx = get_vector_ptr(xxa, &stridex, &sizex);
  ptry = get_vector_ptr(yya, &stridey, &sizey);
  if (sizex != rgi->p->size || sizey != rgi->p->size)
    rb_raise(rb_eArgError, "vector length does not match interpolation size");
  gsl_interp_init(rgi->p, ptrx, ptry, rgi->p->size);
  rgi->initialized = 1;
  RB_GC_GUARD(xxa);
  RB_GC_GUARD(yya);
  return obj;
}

static VALUE rb_gsl_interp_name(VALUE obj)
{
  rb_gsl_interp *rgi = NULL;
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  return rb_str_new2(gsl_interp_name(rgi->p));
}

static VALUE rb_gsl_interp_min_size(VALUE obj)
{
  rb_gsl_interp *rgi = NULL;
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  return INT2FIX(gsl_interp_min_size(rgi->p));
}

/* gsl_interp_bsearch reads v->data[index] directly, so the vector must be
   contiguous and both indexes must lie inside it. The one- and two-argument
   forms search the whole vector. */
static size_t rb_gsl_bsearch_last(const gsl_vector *v)
{
  if (v->size == 0) rb_raise(rb_eArgError, "vector must not be empty");
  if (v->stride != 1) rb_raise(rb_eArgError, "vector must be contiguous");
  return v->size - 1;
}

static size_t rb_gsl_bsearch_index(VALUE idx, const gsl_vector *v)
{
  double d = NUM2DBL(idx);
  size_t last = rb_gsl_bsearch_last(v);
  if (!(d >= 0.0 && d <= (double) last))
    rb_raise(rb_eRangeError, "index %g outside 0..%lu", d, (unsigned long) last);
  return (size_t) d;
}

static VALUE rb_gsl_interp_bsearch(int argc, VALUE *argv, VALUE obj)
{
  gsl_vector *v = NULL;
  double x;
  size_t indexl, indexh;
  switch (TYPE(obj)) {
  case T_MODULE:  case T_CLASS:  case T_OBJECT:
    switch (argc) {
    case 2:
      CHECK_VECTOR(argv[0]);
      Need_Float(argv[1]);
      TypedData_Get_Struct(argv[0], gsl_vector, &gsl_vector_data_type, v);
      x = NUM2DBL(argv[1]);
      indexl = 0;
      indexh = rb_gsl_bsearch_last(v);
      break;
    case 4:
      CHECK_VECTOR(argv[0]);
      Need_Float(argv[1]); Need_Float(argv[2]); Need_Float(argv[3]);
      TypedData_Get_Struct(argv[0], gsl_vector, &gsl_vector_data_type, v);
      x = NUM2DBL(argv[1]);
      indexl = rb_gsl_bsearch_index(argv[2], v);
      indexh = rb_gsl_bsearch_index(argv[3], v);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or 4)", argc);
      break;
    }
    break;
  default:
    TypedData_Get_Struct(obj, gsl_vector, &gsl_vector_data_type, v);
    switch (argc) {
    case 1:
      Need_Float(argv[0]);
      x = NUM2DBL(argv[0]);
      indexl = 0;
      indexh = rb_gsl_bsearch_last(v);
      break;
    case 3:
      Need_Float(argv[0]); Need_Float(argv[1]); Need_Float(argv[2]);
      x = NUM2DBL(argv[0]);
      indexl = rb_gsl_bsearch_index(argv[1], v);
      indexh = rb_gsl_bsearch_index(argv[2], v);
      break;
    default:
      rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 3)", argc);
      break;
    }
    break;
  }
  if (indexl > indexh)
    rb_raise(rb_eArgError, "lower index %lu is above upper index %lu",
             (unsigned long) indexl, (unsigned long) indexh);
  return INT2FIX(gsl_interp_bsearch(v->data, x, indexl, indexh));
}

static VALUE rb_gsl_interp_accel(VALUE obj)
{
  rb_gsl_interp *rgi = NULL;
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  return rb_gsl_keep_parent(
      TypedData_Wrap_Struct(cgsl_interp_accel, &gsl_interp_accel_borrowed_data_type, rgi->a),
      obj);
}

static VALUE rb_gsl_interp_find(VALUE obj, VALUE vv, VALUE xx)
{
  rb_gsl_interp *rgi = NULL;
  double *ptr = NULL, x;
  size_t size, stride, index, owner_size;
  Need_Float(xx);
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  owner_size = rgi->p->size;
  ptr = get_vector_ptr(vv, &stride, &size);
  if (size < 2) rb_raise(rb_eArgError, "vector must have at least two elements");
  if (stride != 1) rb_raise(rb_eArgError, "vector must be contiguous");
  /* gsl_interp_accel_find reads x_array[cache + 1] before checking bounds */
  if (rgi->a->cache >= size - 1) gsl_interp_accel_reset(rgi->a);
  x = NUM2DBL(xx);
  index = gsl_interp_accel_find(rgi->a, ptr, size, x);
  /* A lookup in a longer vector can leave a cache index past the
     interpolation's own array, which eval reuses this accelerator with. */
  if (owner_size < 2 || rgi->a->cache >= owner_size - 1) gsl_interp_accel_reset(rgi->a);
  RB_GC_GUARD(vv);
  return INT2FIX((int) index);
}

/* Accelerator wrappers from Interp#accel and Spline#accel keep their owner
   in the __gsl_parent__ ivar set by rb_gsl_keep_parent. Return the length
   of the array that owner evaluates on, or 0 when the parent is unknown. */
static size_t rb_gsl_interp_accel_owner_size(VALUE obj)
{
  VALUE parent = rb_ivar_get(obj, rb_intern("__gsl_parent__"));
  rb_gsl_interp *interp;
  rb_gsl_spline *spline;

  if (!RB_TYPE_P(parent, T_DATA) || !RTYPEDDATA_P(parent)) return 0;
  if (rb_typeddata_is_kind_of(parent, &rb_gsl_interp_data_type)) {
    TypedData_Get_Struct(parent, rb_gsl_interp, &rb_gsl_interp_data_type, interp);
    return interp->p->size;
  }
  if (rb_typeddata_is_kind_of(parent, &rb_gsl_spline_data_type)) {
    TypedData_Get_Struct(parent, rb_gsl_spline, &rb_gsl_spline_data_type, spline);
    return spline->s->size;
  }
  return 0;
}

static VALUE rb_gsl_interp_accel_find(VALUE obj, VALUE vv, VALUE xx)
{
  gsl_interp_accel *a = NULL;
  double x, *ptr = NULL;
  size_t size, stride, index, owner_size;
  Need_Float(xx);
  TypedData_Get_Struct(obj, gsl_interp_accel, &gsl_interp_accel_data_type, a);
  owner_size = rb_gsl_interp_accel_owner_size(obj);
  ptr = get_vector_ptr(vv, &stride, &size);
  if (size < 2) rb_raise(rb_eArgError, "vector must have at least two elements");
  if (stride != 1) rb_raise(rb_eArgError, "vector must be contiguous");
  /* gsl_interp_accel_find reads x_array[cache + 1] before checking bounds */
  if (a->cache >= size - 1) gsl_interp_accel_reset(a);
  x = NUM2DBL(xx);
  index = gsl_interp_accel_find(a, ptr, size, x);
  /* A lookup in a vector longer than the owner's array leaves a cache
     index that eval could read past the owner's array; clear it. */
  if (owner_size < 2 || a->cache >= owner_size - 1) gsl_interp_accel_reset(a);
  RB_GC_GUARD(vv);
  return INT2FIX((int) index);
}

static VALUE rb_gsl_interp_evaluate(VALUE obj, VALUE xxa, VALUE yya, VALUE xx,
                                    double (*eval)(const gsl_interp *, const double [],
                                                   const double [], double,
                                                   gsl_interp_accel *))
{
  rb_gsl_interp *rgi = NULL;
  double *ptrx = NULL, *ptry = NULL;
  gsl_vector *v = NULL, *vnew = NULL;
  gsl_matrix *m = NULL, *mnew = NULL;
  VALUE ary, x;
  double val;
  size_t n, i, j;
  VALUE retval = Qnil;
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  rb_gsl_interp_prepare(rgi, xxa, yya, &ptrx, &ptry);
  if (CLASS_OF(xx) == rb_cRange) xx = rb_gsl_range2ary(xx);
  switch (TYPE(xx)) {
  case T_FIXNUM:  case T_BIGNUM:  case T_FLOAT:
    Need_Float(xx);
    retval = rb_float_new((*eval)(rgi->p, ptrx, ptry, NUM2DBL(xx), rgi->a));
    break;
  case T_ARRAY:
    //    n = RARRAY(xx)->len;
    n = RARRAY_LEN(xx);
    ary = rb_ary_new2(n);
    for (i = 0; i < n; i++) {
      x = rb_ary_entry(xx, i);
      Need_Float(x);
      val = (*eval)(rgi->p, ptrx, ptry, NUM2DBL(x), rgi->a);
      rb_ary_store(ary, i, rb_float_new(val));
    }
    retval = ary;
    break;
  default:
#ifdef HAVE_NARRAY_H
    if (NA_IsNArray(xx)) {
      struct NARRAY *na = NULL;
      double *ptrz = NULL, *ptr = NULL;
      GetNArray(xx, na);
      ptrz = (double*) na->ptr;
      ary = na_make_object(NA_DFLOAT, na->rank, na->shape, CLASS_OF(xx));
      ptr = NA_PTR_TYPE(ary, double*);
      for (i = 0; (int) i < na->total; i++)
        ptr[i] = (*eval)(rgi->p, ptrx, ptry, ptrz[i], rgi->a);
      retval = ary;
      break;
    }
#endif
#ifdef HAVE_NMATRIX_H
    if (NM_IsNMatrix(xx)) {
      NM_DENSE_STORAGE *nm;
      double *ptrz = NULL, *ptr = NULL;
      size_t count = NM_DENSE_COUNT(xx);
      nm = NM_STORAGE_DENSE(xx);
      ptrz = (double*) nm->elements;
      ary = rb_nmatrix_dense_create(FLOAT64, nm->shape, nm->dim, nm->elements, count);
      ptr = (double*)NM_DENSE_ELEMENTS(ary);
      for (i = 0; (int) i < count; i++)
        ptr[i] = (*eval)(rgi->p, ptrx, ptry, ptrz[i], rgi->a);
      retval = ary;
      break;
    }
#endif
    if (VECTOR_P(xx)) {
      TypedData_Get_Struct(xx, gsl_vector, &gsl_vector_data_type, v);
      vnew = gsl_vector_alloc(v->size);
      for (i = 0; i < v->size; i++) {
        val = (*eval)(rgi->p, ptrx, ptry, gsl_vector_get(v, i), rgi->a);
        gsl_vector_set(vnew, i, val);
      }
      retval = TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
    } else if (MATRIX_P(xx)) {
      TypedData_Get_Struct(xx, gsl_matrix, &gsl_matrix_data_type, m);
      mnew = gsl_matrix_alloc(m->size1, m->size2);
      for (i = 0; i < m->size1; i++) {
        for (j = 0; j < m->size2; j++) {
          val = (*eval)(rgi->p, ptrx, ptry, gsl_matrix_get(m, i, j), rgi->a);
          gsl_matrix_set(mnew, i, j, val);
        }
      }
      retval = TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
    } else {
      rb_raise(rb_eTypeError, "wrong argument type %s", rb_class2name(CLASS_OF(xx)));
    }
    break;
  }

  RB_GC_GUARD(xxa);
  RB_GC_GUARD(yya);
  RB_GC_GUARD(xx);
  return retval;
}

static VALUE rb_gsl_interp_eval(VALUE obj, VALUE xxa, VALUE yya, VALUE xx)
{
  return rb_gsl_interp_evaluate(obj, xxa, yya, xx, gsl_interp_eval);
}

static VALUE rb_gsl_interp_eval_e(VALUE obj, VALUE xxa, VALUE yya, VALUE xx)
{
  rb_gsl_interp *rgi = NULL;
  double *ptr1 = NULL, *ptr2 = NULL;
  double x, y;
  int status;
  VALUE retval = Qnil;
  Need_Float(xx);
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  rb_gsl_interp_prepare(rgi, xxa, yya, &ptr1, &ptr2);
  x = NUM2DBL(xx);
  status = gsl_interp_eval_e(rgi->p, ptr1, ptr2, x, rgi->a, &y);
  switch (status) {
  case GSL_EDOM:
    rb_gsl_error_handler("gsl_interp_eval_e error", __FILE__, __LINE__, status);
    break;
  default:
    retval = rb_float_new(y);
    break;
  }
  RB_GC_GUARD(xxa);
  RB_GC_GUARD(yya);
  return retval;
}

static VALUE rb_gsl_interp_eval_deriv(VALUE obj, VALUE xxa, VALUE yya, VALUE xx)
{
  return rb_gsl_interp_evaluate(obj, xxa, yya, xx, gsl_interp_eval_deriv);
}

static VALUE rb_gsl_interp_eval_deriv_e(VALUE obj, VALUE xxa, VALUE yya, VALUE xx)
{
  rb_gsl_interp *rgi = NULL;
  double *ptr1 = NULL, *ptr2 = NULL;
  double x, y;
  int status;
  VALUE retval = Qnil;
  Need_Float(xx);
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  rb_gsl_interp_prepare(rgi, xxa, yya, &ptr1, &ptr2);
  x = NUM2DBL(xx);
  status = gsl_interp_eval_deriv_e(rgi->p, ptr1, ptr2, x, rgi->a, &y);
  switch (status) {
  case GSL_EDOM:
    rb_gsl_error_handler("gsl_interp_eval_deriv_e error", __FILE__, __LINE__, status);
    break;
  default:
    retval = rb_float_new(y);
    break;
  }
  RB_GC_GUARD(xxa);
  RB_GC_GUARD(yya);
  return retval;
}

static VALUE rb_gsl_interp_eval_deriv2(VALUE obj, VALUE xxa, VALUE yya, VALUE xx)
{
  return rb_gsl_interp_evaluate(obj, xxa, yya, xx, gsl_interp_eval_deriv2);
}

static VALUE rb_gsl_interp_eval_deriv2_e(VALUE obj, VALUE xxa, VALUE yya, VALUE xx)
{
  rb_gsl_interp *rgi = NULL;
  double *ptr1 = NULL, *ptr2 = NULL, x, y;
  int status;
  VALUE retval = Qnil;
  Need_Float(xx);
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  rb_gsl_interp_prepare(rgi, xxa, yya, &ptr1, &ptr2);
  x = NUM2DBL(xx);
  status = gsl_interp_eval_deriv2_e(rgi->p, ptr1, ptr2, x, rgi->a, &y);
  switch (status) {
  case GSL_EDOM:
    rb_gsl_error_handler("gsl_interp_eval_deriv2_e error", __FILE__, __LINE__, status);
    break;
  default:
    retval = rb_float_new(y);
    break;
  }
  RB_GC_GUARD(xxa);
  RB_GC_GUARD(yya);
  return retval;
}

static VALUE rb_gsl_interp_eval_integ(VALUE obj, VALUE xxa, VALUE yya,
                                      VALUE aa, VALUE bb)
{
  rb_gsl_interp *rgi = NULL;
  double *ptr1 = NULL, *ptr2 = NULL;
  double a, b;
  VALUE retval;
  Need_Float(aa); Need_Float(bb);
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  rb_gsl_interp_prepare(rgi, xxa, yya, &ptr1, &ptr2);
  a = NUM2DBL(aa);
  b = NUM2DBL(bb);
  retval = rb_float_new(gsl_interp_eval_integ(rgi->p, ptr1, ptr2, a, b, rgi->a));
  RB_GC_GUARD(xxa);
  RB_GC_GUARD(yya);
  return retval;
}

static VALUE rb_gsl_interp_eval_integ_e(VALUE obj, VALUE xxa, VALUE yya,
                                        VALUE aa, VALUE bb)
{
  rb_gsl_interp *rgi = NULL;
  double *ptr1 = NULL, *ptr2 = NULL;
  double y, a, b;
  int status;
  VALUE retval = Qnil;
  Need_Float(aa);
  Need_Float(bb);
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, rgi);
  rb_gsl_interp_prepare(rgi, xxa, yya, &ptr1, &ptr2);
  a = NUM2DBL(aa);
  b = NUM2DBL(bb);
  status = gsl_interp_eval_integ_e(rgi->p, ptr1, ptr2, a, b, rgi->a, &y);
  switch (status) {
  case GSL_EDOM:
    rb_gsl_error_handler("gsl_interp_eval_integ_e error", __FILE__, __LINE__, status);
    break;
  default:
    retval = rb_float_new(y);
    break;
  }
  RB_GC_GUARD(xxa);
  RB_GC_GUARD(yya);
  return retval;
}

/******/

const gsl_interp_type* get_interp_type(VALUE t)
{
  int type;
  char name[32];
  switch (TYPE(t)) {
  case T_FIXNUM:
    type = FIX2INT(t);
    switch (type) {
    case GSL_INTERP_LINEAR: return gsl_interp_linear; break;
    case GSL_INTERP_POLYNOMIAL: return gsl_interp_polynomial; break;
    case GSL_INTERP_CSPLINE: return gsl_interp_cspline; break;
    case GSL_INTERP_CSPLINE_PERIODIC: return gsl_interp_cspline_periodic; break;
    case GSL_INTERP_AKIMA: return gsl_interp_akima; break;
    case GSL_INTERP_AKIMA_PERIODIC: return gsl_interp_akima_periodic; break;
    default:
      rb_raise(rb_eTypeError, "unknown type %d\n", type);
      break;
    }
    break;
  case T_STRING:
    RB_GSL_COPY_CSTR(name, t, "type name");
    if (str_tail_grep(name, "linear") == 0) {
      return gsl_interp_linear;
    } else if (str_tail_grep(name, "polynomial") == 0) {
      return gsl_interp_polynomial;
    } else if (str_tail_grep(name, "cspline") == 0) {
      return gsl_interp_cspline;
    } else if (str_tail_grep(name, "cspline_periodic") == 0) {
      return gsl_interp_cspline_periodic;
    } else if (str_tail_grep(name, "akima") == 0) {
      return gsl_interp_akima;
    } else if (str_tail_grep(name, "akima_periodic") == 0) {
      return gsl_interp_akima_periodic;
    } else {
      rb_raise(rb_eTypeError, "Unknown type");
    }
    break;
  default:
    rb_raise(rb_eTypeError, "Unknown type");
    break;
  }
}

static VALUE rb_gsl_interp_info(VALUE obj)
{
  rb_gsl_interp *p;
  VALUE str;
  TypedData_Get_Struct(obj, rb_gsl_interp, &rb_gsl_interp_data_type, p);
  str = rb_sprintf("Class:      %s\n", rb_class2name(CLASS_OF(obj)));
  rb_str_catf(str, "SuperClass: %s\n", rb_class2name(RCLASS_SUPER(CLASS_OF(obj))));
  rb_str_catf(str, "Type:       %s\n", gsl_interp_name(p->p));
  rb_str_catf(str, "xmin:       %f\n", p->p->xmin);
  rb_str_catf(str, "xmax:       %f\n", p->p->xmax);
  rb_str_catf(str, "Size:       %d\n", (int) p->p->size);
  return str;
}

static void rb_gsl_interp_define_const(VALUE klass)
{
  rb_define_const(klass, "LINEAR", INT2FIX(GSL_INTERP_LINEAR));
  rb_define_const(klass, "CSPLINE", INT2FIX(GSL_INTERP_CSPLINE));
  rb_define_const(klass, "CSPLINE_PERIODIC", INT2FIX(GSL_INTERP_CSPLINE_PERIODIC));
  rb_define_const(klass, "AKIMA", INT2FIX(GSL_INTERP_AKIMA));
  rb_define_const(klass, "AKIMA_PERIODIC", INT2FIX(GSL_INTERP_AKIMA_PERIODIC));

  rb_define_const(klass, "Linear", INT2FIX(GSL_INTERP_LINEAR));
  rb_define_const(klass, "POLYNOMIAL", INT2FIX(GSL_INTERP_POLYNOMIAL));
  rb_define_const(klass, "Polynomial", INT2FIX(GSL_INTERP_POLYNOMIAL));
  rb_define_const(klass, "CSpline", INT2FIX(GSL_INTERP_CSPLINE));
  rb_define_const(klass, "CSpline_Periodic", INT2FIX(GSL_INTERP_CSPLINE_PERIODIC));
  rb_define_const(klass, "Akima", INT2FIX(GSL_INTERP_AKIMA));
  rb_define_const(klass, "Akima_Periodic", INT2FIX(GSL_INTERP_AKIMA_PERIODIC));
}

void Init_gsl_interp(VALUE module)
{
  VALUE cgsl_interp;

  cgsl_interp = rb_define_class_under(module, "Interp", cGSL_Object);
  cgsl_interp_accel = rb_define_class_under(cgsl_interp, "Accel", cGSL_Object);

  rb_define_singleton_method(cgsl_interp, "alloc", rb_gsl_interp_new, -1);

  rb_gsl_interp_define_const(cgsl_interp);

  /*****/

  rb_define_singleton_method(cgsl_interp, "bsearch", rb_gsl_interp_bsearch, -1);
  rb_define_method(cgsl_vector, "bsearch", rb_gsl_interp_bsearch, -1);
  rb_define_method(cgsl_interp, "name", rb_gsl_interp_name, 0);
  rb_define_alias(cgsl_interp, "type", "name");
  rb_define_method(cgsl_interp, "min_size", rb_gsl_interp_min_size, 0);
  rb_define_method(cgsl_interp, "init", rb_gsl_interp_init, 2);
  rb_define_method(cgsl_interp, "accel", rb_gsl_interp_accel, 0);
  rb_define_method(cgsl_interp, "eval", rb_gsl_interp_eval, 3);
  rb_define_alias(cgsl_interp, "[]", "eval");
  rb_define_method(cgsl_interp, "eval_e", rb_gsl_interp_eval_e, 3);
  rb_define_method(cgsl_interp, "eval_deriv", rb_gsl_interp_eval_deriv, 3);
  rb_define_alias(cgsl_interp, "deriv", "eval_deriv");
  rb_define_method(cgsl_interp, "eval_deriv_e", rb_gsl_interp_eval_deriv_e, 3);
  rb_define_method(cgsl_interp, "eval_deriv2", rb_gsl_interp_eval_deriv2, 3);
  rb_define_alias(cgsl_interp, "deriv2", "eval_deriv2");
  rb_define_method(cgsl_interp, "eval_deriv2_e", rb_gsl_interp_eval_deriv2_e, 3);
  rb_define_method(cgsl_interp, "eval_integ", rb_gsl_interp_eval_integ, 4);
  rb_define_alias(cgsl_interp, "integ", "eval_integ");
  rb_define_method(cgsl_interp, "eval_integ_e", rb_gsl_interp_eval_integ_e, 4);


  /*****/
  rb_define_method(cgsl_interp_accel, "find", rb_gsl_interp_accel_find, 2);

  rb_define_method(cgsl_interp, "find", rb_gsl_interp_find, 2);
  rb_define_alias(cgsl_interp, "accel_find", "find");

  rb_define_method(cgsl_interp, "info", rb_gsl_interp_info, 0);
}
