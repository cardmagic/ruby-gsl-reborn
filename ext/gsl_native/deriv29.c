#include "include/rb_gsl_array.h"
#include "include/rb_gsl_function.h"
#include <gsl/gsl_deriv.h>
#include <string.h>

#ifdef GSL_2_9_LATER

static VALUE cParams;
static VALUE cJacobian;

typedef struct {
  gsl_deriv_parameters params;
  VALUE scales;
  VALUE scales_src;
} rb_gsl_deriv_params;

typedef struct {
  gsl_deriv_jacobian_workspace *w;
  VALUE params;
} rb_gsl_deriv_jacobian;

static void rb_params_mark(void *p)
{
  rb_gsl_deriv_params *params = p;
  if (!NIL_P(params->scales))
    rb_gc_mark(params->scales);
  if (!NIL_P(params->scales_src))
    rb_gc_mark(params->scales_src);
}

static void rb_params_free(void *p)
{
  xfree(p);
}

static const rb_data_type_t rb_params_data_type = {
  .wrap_struct_name = "GSL::Deriv::Parameters",
  .function = {
    .dmark = rb_params_mark,
    .dfree = rb_params_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static void rb_jacobian_mark(void *p)
{
  rb_gsl_deriv_jacobian *jac = p;
  if (!NIL_P(jac->params))
    rb_gc_mark(jac->params);
}

static void rb_jacobian_free(void *p)
{
  rb_gsl_deriv_jacobian *jac = p;
  if (jac->w)
    gsl_deriv_jacobian_free(jac->w);
  xfree(jac);
}

static const rb_data_type_t rb_jacobian_data_type = {
  .wrap_struct_name = "GSL::Deriv::Jacobian",
  .function = {
    .dmark = rb_jacobian_mark,
    .dfree = rb_jacobian_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static void rb_deriv_status(int status, const char *what)
{
  if (status != GSL_SUCCESS)
    rb_gsl_error_handler(what, __FILE__, __LINE__, status);
}

static rb_gsl_deriv_params *rb_params_get(VALUE obj)
{
  rb_gsl_deriv_params *p;

  if (!rb_obj_is_kind_of(obj, cParams))
    rb_raise(rb_eTypeError, "wrong argument type %s (Deriv::Parameters expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, rb_gsl_deriv_params, &rb_params_data_type, p);
  return p;
}

static gsl_function *rb_deriv_function(VALUE obj)
{
  gsl_function *f;

  if (!rb_obj_is_kind_of(obj, cgsl_function))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::Function expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, gsl_function, &gsl_function_data_type, f);
  return f;
}

static VALUE rb_deriv_proc(VALUE proc)
{
  if (!rb_obj_is_kind_of(proc, rb_cProc))
    rb_raise(rb_eTypeError, "wrong argument type %s (Proc expected)",
             rb_class2name(CLASS_OF(proc)));
  return proc;
}

static gsl_vector *rb_deriv_vector(VALUE *owner)
{
  gsl_vector *v;
  Data_Get_Vector(*owner, v);
  return v;
}

static gsl_matrix *rb_deriv_matrix(VALUE obj)
{
  gsl_matrix *m;
  Data_Get_Matrix(obj, m);
  return m;
}

static VALUE rb_deriv_new_vector(size_t n)
{
  gsl_vector *v = gsl_vector_alloc(n);
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
}

static VALUE rb_deriv_new_matrix(size_t n1, size_t n2)
{
  gsl_matrix *m = gsl_matrix_alloc(n1, n2);
  return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, m);
}

static unsigned int rb_deriv_order_arg(VALUE v, const char *name, unsigned int max)
{
  unsigned int order;

  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "%s must be an Integer", name);
  order = NUM2UINT(v);
  if (order == 0 || order > max)
    rb_raise(rb_eArgError, "%s must be between 1 and %u", name, max);
  return order;
}

static VALUE rb_deriv_owned_vector(const gsl_vector *x)
{
  gsl_vector *copy = gsl_vector_alloc(x->size);

  if (copy == NULL)
    rb_raise(rb_eNoMemError, "gsl_vector_alloc failed");
  gsl_vector_memcpy(copy, x);
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, copy);
}

static double rb_deriv_call(const gsl_vector *x, void *params)
{
  VALUE proc = (VALUE)params;
  VALUE vx = rb_deriv_owned_vector(x);
  VALUE result = rb_funcall(proc, RBGSL_ID_call, 1, vx);
  double y = NUM2DBL(result);

  RB_GC_GUARD(vx);
  RB_GC_GUARD(result);
  RB_GC_GUARD(proc);
  return y;
}

static void rb_deriv_store_result(VALUE result, gsl_vector *f)
{
  size_t i;

  if (VECTOR_P(result)) {
    gsl_vector *v = rb_deriv_vector(&result);
    if (v->size != f->size)
      rb_raise(rb_eArgError, "function returned %zu values, expected %zu", v->size, f->size);
    gsl_vector_memcpy(f, v);
    RB_GC_GUARD(result);
    return;
  }
  if (!RB_TYPE_P(result, T_ARRAY))
    rb_raise(rb_eTypeError, "function must return an Array or GSL::Vector");
  if ((size_t)RARRAY_LEN(result) != f->size)
    rb_raise(rb_eArgError, "function returned %ld values, expected %zu",
             RARRAY_LEN(result), f->size);
  for (i = 0; i < f->size; i++)
    gsl_vector_set(f, i, NUM2DBL(rb_ary_entry(result, (long)i)));
}

static int rb_deriv_vec_call(const gsl_vector *x, void *params, gsl_vector *f)
{
  VALUE proc = (VALUE)params;
  VALUE vx = rb_deriv_owned_vector(x);
  VALUE result = rb_funcall(proc, RBGSL_ID_call, 1, vx);

  rb_deriv_store_result(result, f);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(result);
  RB_GC_GUARD(proc);
  return GSL_SUCCESS;
}

static VALUE rb_deriv_default_parameters(VALUE module, VALUE vorder, VALUE vmethod)
{
  unsigned int deriv_order = rb_deriv_order_arg(vorder, "derivative order", GSL_DERIV_MAX_DERIV_ORDER);
  unsigned int method_order = rb_deriv_order_arg(vmethod, "method order", GSL_DERIV_MAX_METHOD_ORDER);
  rb_gsl_deriv_params *p = ALLOC(rb_gsl_deriv_params);
  VALUE obj;

  (void)module;
  p->scales = Qnil;
  p->scales_src = Qnil;
  memset(&p->params, 0, sizeof(p->params));
  obj = TypedData_Wrap_Struct(cParams, &rb_params_data_type, p);
  p->params = gsl_deriv_default_parameters(deriv_order, method_order);
  RB_GC_GUARD(obj);
  return obj;
}

static VALUE rb_params_deriv_order(VALUE obj)
{
  return UINT2NUM(rb_params_get(obj)->params.deriv_order);
}

static VALUE rb_params_method_order(VALUE obj)
{
  return UINT2NUM(rb_params_get(obj)->params.method_order);
}

static VALUE rb_params_stencil_type(VALUE obj)
{
  return INT2NUM((int)rb_params_get(obj)->params.stencil_type);
}

static VALUE rb_params_romberg_terms(VALUE obj)
{
  return UINT2NUM(rb_params_get(obj)->params.romberg_terms);
}

static VALUE rb_params_filter(VALUE obj)
{
  return INT2NUM((int)rb_params_get(obj)->params.filter);
}

static VALUE rb_params_step_policy(VALUE obj)
{
  return INT2NUM((int)rb_params_get(obj)->params.step_policy);
}

static VALUE rb_params_min_step(VALUE obj)
{
  return rb_float_new(rb_params_get(obj)->params.min_step);
}

static VALUE rb_params_max_step(VALUE obj)
{
  return rb_float_new(rb_params_get(obj)->params.max_step);
}

static VALUE rb_params_nstep(VALUE obj)
{
  return SIZET2NUM(rb_params_get(obj)->params.nstep);
}

static VALUE rb_params_set_stencil_type(VALUE obj, VALUE v)
{
  rb_gsl_deriv_params *p = rb_params_get(obj);
  int stencil;

  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "stencil type must be an Integer");
  stencil = NUM2INT(v);
  if (stencil != GSL_DERIV_STENCIL_CENTRAL &&
      stencil != GSL_DERIV_STENCIL_FORWARD &&
      stencil != GSL_DERIV_STENCIL_BACKWARD)
    rb_raise(rb_eArgError, "invalid stencil type %d", stencil);
  p->params.stencil_type = (gsl_deriv_stencil_t)stencil;
  return v;
}

static VALUE rb_params_set_step_policy(VALUE obj, VALUE v)
{
  rb_gsl_deriv_params *p = rb_params_get(obj);
  int policy;

  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "step policy must be an Integer");
  policy = NUM2INT(v);
  if (policy != GSL_DERIV_STEP_ABSOLUTE &&
      policy != GSL_DERIV_STEP_RELATIVE &&
      policy != GSL_DERIV_STEP_USER_SCALE)
    rb_raise(rb_eArgError, "invalid step policy %d", policy);
  p->params.step_policy = (gsl_deriv_step_policy_t)policy;
  return v;
}

static VALUE rb_params_set_filter(VALUE obj, VALUE v)
{
  rb_gsl_deriv_params *p = rb_params_get(obj);
  int filter;

  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "filter must be an Integer");
  filter = NUM2INT(v);
  if (filter != GSL_DERIV_FILTER_NONE)
    rb_raise(rb_eArgError, "invalid derivative filter %d", filter);
  p->params.filter = (gsl_deriv_filter_t)filter;
  return v;
}

static VALUE rb_params_set_scales(VALUE obj, VALUE scales)
{
  rb_gsl_deriv_params *p = rb_params_get(obj);
  VALUE source = scales;

  if (NIL_P(scales)) {
    p->scales = Qnil;
    p->scales_src = Qnil;
    p->params.scales = NULL;
    return Qnil;
  }
  p->params.scales = rb_deriv_vector(&scales);
  p->scales = scales;
  p->scales_src = (scales == source) ? Qnil : source;
  RB_GC_GUARD(scales);
  RB_GC_GUARD(source);
  return source;
}

static VALUE rb_params_scales(VALUE obj)
{
  return rb_params_get(obj)->scales;
}

static VALUE rb_deriv_fixed(VALUE module, VALUE params, VALUE func, VALUE vx, VALUE vh)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  gsl_function *f = rb_deriv_function(func);
  double result = 0.0, esterr = 0.0;
  unsigned int neval = 0;

  (void)module;
  rb_deriv_status(gsl_deriv_fixed(&p->params, f, NUM2DBL(vx), NUM2DBL(vh),
                                  &result, &esterr, &neval),
                  "gsl_deriv_fixed");
  RB_GC_GUARD(params);
  RB_GC_GUARD(func);
  return rb_ary_new3(3, rb_float_new(result), rb_float_new(esterr), UINT2NUM(neval));
}

static VALUE rb_deriv_fixed_v(VALUE module, VALUE params, VALUE func, VALUE vx, VALUE vh)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  gsl_function *f = rb_deriv_function(func);
  gsl_vector *x = rb_deriv_vector(&vx);
  VALUE vresult = rb_deriv_new_vector(x->size);
  VALUE verr = rb_deriv_new_vector(x->size);
  unsigned int neval = 0;

  (void)module;
  rb_deriv_status(gsl_deriv_fixed_v(&p->params, f, x, NUM2DBL(vh),
                                    rb_deriv_vector(&vresult), rb_deriv_vector(&verr), &neval),
                  "gsl_deriv_fixed_v");
  RB_GC_GUARD(params);
  RB_GC_GUARD(func);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vresult);
  RB_GC_GUARD(verr);
  return rb_ary_new3(3, vresult, verr, UINT2NUM(neval));
}

static VALUE rb_deriv_adaptive(VALUE module, VALUE params, VALUE func, VALUE vx)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  gsl_function *f = rb_deriv_function(func);
  double result = 0.0, esterr = 0.0, final_step = 0.0;
  unsigned int neval = 0;

  (void)module;
  rb_deriv_status(gsl_deriv_adaptive(&p->params, f, NUM2DBL(vx),
                                     &result, &esterr, &final_step, &neval, NULL),
                  "gsl_deriv_adaptive");
  RB_GC_GUARD(params);
  RB_GC_GUARD(func);
  return rb_ary_new3(4, rb_float_new(result), rb_float_new(esterr),
                     rb_float_new(final_step), UINT2NUM(neval));
}

static VALUE rb_deriv_adaptive_v(VALUE module, VALUE params, VALUE func, VALUE vx)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  gsl_function *f = rb_deriv_function(func);
  gsl_vector *x = rb_deriv_vector(&vx);
  VALUE vresult = rb_deriv_new_vector(x->size);
  VALUE verr = rb_deriv_new_vector(x->size);
  VALUE vstep = rb_deriv_new_vector(x->size);
  unsigned int neval = 0;

  (void)module;
  rb_deriv_status(gsl_deriv_adaptive_v(&p->params, f, x,
                                       rb_deriv_vector(&vresult), rb_deriv_vector(&verr),
                                       rb_deriv_vector(&vstep), &neval, NULL),
                  "gsl_deriv_adaptive_v");
  RB_GC_GUARD(params);
  RB_GC_GUARD(func);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vresult);
  RB_GC_GUARD(verr);
  RB_GC_GUARD(vstep);
  return rb_ary_new3(4, vresult, verr, vstep, UINT2NUM(neval));
}

static VALUE rb_deriv_directional_fixed(VALUE module, VALUE params, VALUE proc, VALUE vx,
                                        VALUE vv, VALUE vh)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  gsl_vector *x = rb_deriv_vector(&vx);
  gsl_vector *v = rb_deriv_vector(&vv);
  VALUE vwork = rb_deriv_new_vector(x->size);
  gsl_deriv_function F;
  double result = 0.0, esterr = 0.0;
  unsigned int neval = 0;

  (void)module;
  rb_deriv_proc(proc);
  F.f = rb_deriv_call;
  F.n = x->size;
  F.params = (void *)proc;
  rb_deriv_status(gsl_deriv_directional_fixed(&p->params, &F, x, v, NUM2DBL(vh),
                                              &result, &esterr, &neval,
                                              rb_deriv_vector(&vwork)),
                  "gsl_deriv_directional_fixed");
  RB_GC_GUARD(params);
  RB_GC_GUARD(proc);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vv);
  RB_GC_GUARD(vwork);
  return rb_ary_new3(3, rb_float_new(result), rb_float_new(esterr), UINT2NUM(neval));
}

static VALUE rb_deriv_directional(VALUE module, VALUE params, VALUE proc, VALUE vx, VALUE vv)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  gsl_vector *x = rb_deriv_vector(&vx);
  gsl_vector *v = rb_deriv_vector(&vv);
  VALUE vwork = rb_deriv_new_vector(x->size);
  gsl_deriv_function F;
  double result = 0.0, esterr = 0.0, final_step = 0.0;
  unsigned int neval = 0;

  (void)module;
  rb_deriv_proc(proc);
  F.f = rb_deriv_call;
  F.n = x->size;
  F.params = (void *)proc;
  rb_deriv_status(gsl_deriv_directional(&p->params, &F, x, v, &result, &esterr,
                                        &final_step, &neval, NULL, rb_deriv_vector(&vwork)),
                  "gsl_deriv_directional");
  RB_GC_GUARD(params);
  RB_GC_GUARD(proc);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vv);
  RB_GC_GUARD(vwork);
  return rb_ary_new3(4, rb_float_new(result), rb_float_new(esterr),
                     rb_float_new(final_step), UINT2NUM(neval));
}

static VALUE rb_deriv_gradient_fixed(VALUE module, VALUE params, VALUE proc, VALUE vx, VALUE vh)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  gsl_vector *x = rb_deriv_vector(&vx);
  gsl_vector *h = rb_deriv_vector(&vh);
  VALUE vresult = rb_deriv_new_vector(x->size);
  VALUE verr = rb_deriv_new_vector(x->size);
  VALUE vwork = rb_deriv_new_vector(x->size);
  gsl_deriv_function F;
  unsigned int neval = 0;

  (void)module;
  rb_deriv_proc(proc);
  F.f = rb_deriv_call;
  F.n = x->size;
  F.params = (void *)proc;
  rb_deriv_status(gsl_deriv_gradient_fixed(&p->params, &F, x, h,
                                           rb_deriv_vector(&vresult), rb_deriv_vector(&verr),
                                           &neval, rb_deriv_vector(&vwork)),
                  "gsl_deriv_gradient_fixed");
  RB_GC_GUARD(params);
  RB_GC_GUARD(proc);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vh);
  RB_GC_GUARD(vresult);
  RB_GC_GUARD(verr);
  RB_GC_GUARD(vwork);
  return rb_ary_new3(3, vresult, verr, UINT2NUM(neval));
}

static VALUE rb_deriv_gradient(VALUE module, VALUE params, VALUE proc, VALUE vx)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  gsl_vector *x = rb_deriv_vector(&vx);
  VALUE vresult = rb_deriv_new_vector(x->size);
  VALUE verr = rb_deriv_new_vector(x->size);
  VALUE vstep = rb_deriv_new_vector(x->size);
  VALUE vwork = rb_deriv_new_vector(x->size);
  gsl_deriv_function F;
  unsigned int neval = 0;

  (void)module;
  rb_deriv_proc(proc);
  F.f = rb_deriv_call;
  F.n = x->size;
  F.params = (void *)proc;
  rb_deriv_status(gsl_deriv_gradient(&p->params, &F, x,
                                     rb_deriv_vector(&vresult), rb_deriv_vector(&verr),
                                     rb_deriv_vector(&vstep), &neval, rb_deriv_vector(&vwork)),
                  "gsl_deriv_gradient");
  RB_GC_GUARD(params);
  RB_GC_GUARD(proc);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vresult);
  RB_GC_GUARD(verr);
  RB_GC_GUARD(vstep);
  RB_GC_GUARD(vwork);
  return rb_ary_new3(4, vresult, verr, vstep, UINT2NUM(neval));
}

static rb_gsl_deriv_jacobian *rb_jacobian_get(VALUE obj)
{
  rb_gsl_deriv_jacobian *jac;

  if (!rb_obj_is_kind_of(obj, cJacobian))
    rb_raise(rb_eTypeError, "wrong argument type %s (Deriv::Jacobian expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, rb_gsl_deriv_jacobian, &rb_jacobian_data_type, jac);
  return jac;
}

static VALUE rb_jacobian_alloc(VALUE klass, VALUE params, VALUE vrows, VALUE vcols)
{
  rb_gsl_deriv_params *p = rb_params_get(params);
  size_t nrows;
  size_t ncols;
  rb_gsl_deriv_jacobian *jac;
  VALUE obj;

  if (!RB_INTEGER_TYPE_P(vrows) || !RB_INTEGER_TYPE_P(vcols))
    rb_raise(rb_eTypeError, "Jacobian dimensions must be Integers");
  nrows = NUM2SIZET(vrows);
  ncols = NUM2SIZET(vcols);
  if (nrows == 0 || ncols == 0)
    rb_raise(rb_eArgError, "Jacobian dimensions must be positive");
  jac = ALLOC(rb_gsl_deriv_jacobian);
  jac->w = NULL;
  jac->params = params;
  obj = TypedData_Wrap_Struct(klass, &rb_jacobian_data_type, jac);
  jac->w = gsl_deriv_jacobian_alloc(&p->params, nrows, ncols);
  RB_GC_GUARD(params);
  RB_GC_GUARD(obj);
  return obj;
}

static VALUE rb_jacobian_fixed(VALUE obj, VALUE proc, VALUE vx, VALUE vh)
{
  rb_gsl_deriv_jacobian *jac = rb_jacobian_get(obj);
  gsl_vector *x = rb_deriv_vector(&vx);
  gsl_vector *h = rb_deriv_vector(&vh);
  VALUE vJ = rb_deriv_new_matrix(jac->w->nrows, jac->w->ncols);
  VALUE verr = rb_deriv_new_matrix(jac->w->nrows, jac->w->ncols);
  gsl_deriv_vec_function F;
  unsigned int neval = 0;

  rb_deriv_proc(proc);
  F.f = rb_deriv_vec_call;
  F.n = jac->w->ncols;
  F.m = jac->w->nrows;
  F.params = (void *)proc;
  rb_deriv_status(gsl_deriv_jacobian_fixed(&F, x, h, rb_deriv_matrix(vJ),
                                           rb_deriv_matrix(verr), &neval, jac->w),
                  "gsl_deriv_jacobian_fixed");
  RB_GC_GUARD(proc);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vh);
  RB_GC_GUARD(vJ);
  RB_GC_GUARD(verr);
  return rb_ary_new3(3, vJ, verr, UINT2NUM(neval));
}

static VALUE rb_jacobian_adaptive(VALUE obj, VALUE proc, VALUE vx)
{
  rb_gsl_deriv_jacobian *jac = rb_jacobian_get(obj);
  gsl_vector *x = rb_deriv_vector(&vx);
  VALUE vJ = rb_deriv_new_matrix(jac->w->nrows, jac->w->ncols);
  VALUE verr = rb_deriv_new_matrix(jac->w->nrows, jac->w->ncols);
  VALUE vstep = rb_deriv_new_matrix(jac->w->nrows, jac->w->ncols);
  gsl_deriv_vec_function F;
  unsigned int neval = 0;

  rb_deriv_proc(proc);
  F.f = rb_deriv_vec_call;
  F.n = jac->w->ncols;
  F.m = jac->w->nrows;
  F.params = (void *)proc;
  rb_deriv_status(gsl_deriv_jacobian(&F, x, rb_deriv_matrix(vJ), rb_deriv_matrix(verr),
                                     rb_deriv_matrix(vstep), &neval, jac->w),
                  "gsl_deriv_jacobian");
  RB_GC_GUARD(proc);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vJ);
  RB_GC_GUARD(verr);
  RB_GC_GUARD(vstep);
  return rb_ary_new3(4, vJ, verr, vstep, UINT2NUM(neval));
}

void Init_gsl_deriv_adaptive(VALUE mgsl_deriv)
{
  cParams = rb_define_class_under(mgsl_deriv, "Parameters", cGSL_Object);
  cJacobian = rb_define_class_under(mgsl_deriv, "Jacobian", cGSL_Object);

  rb_define_singleton_method(mgsl_deriv, "default_parameters", rb_deriv_default_parameters, 2);
  rb_define_singleton_method(mgsl_deriv, "fixed", rb_deriv_fixed, 4);
  rb_define_singleton_method(mgsl_deriv, "fixed_v", rb_deriv_fixed_v, 4);
  rb_define_singleton_method(mgsl_deriv, "adaptive", rb_deriv_adaptive, 3);
  rb_define_singleton_method(mgsl_deriv, "adaptive_v", rb_deriv_adaptive_v, 3);
  rb_define_singleton_method(mgsl_deriv, "directional_fixed", rb_deriv_directional_fixed, 5);
  rb_define_singleton_method(mgsl_deriv, "directional", rb_deriv_directional, 4);
  rb_define_singleton_method(mgsl_deriv, "gradient_fixed", rb_deriv_gradient_fixed, 4);
  rb_define_singleton_method(mgsl_deriv, "gradient", rb_deriv_gradient, 3);

  rb_define_method(cParams, "deriv_order", rb_params_deriv_order, 0);
  rb_define_method(cParams, "method_order", rb_params_method_order, 0);
  rb_define_method(cParams, "stencil_type", rb_params_stencil_type, 0);
  rb_define_method(cParams, "stencil_type=", rb_params_set_stencil_type, 1);
  rb_define_method(cParams, "romberg_terms", rb_params_romberg_terms, 0);
  rb_define_method(cParams, "filter", rb_params_filter, 0);
  rb_define_method(cParams, "filter=", rb_params_set_filter, 1);
  rb_define_method(cParams, "step_policy", rb_params_step_policy, 0);
  rb_define_method(cParams, "step_policy=", rb_params_set_step_policy, 1);
  rb_define_method(cParams, "min_step", rb_params_min_step, 0);
  rb_define_method(cParams, "max_step", rb_params_max_step, 0);
  rb_define_method(cParams, "nstep", rb_params_nstep, 0);
  rb_define_method(cParams, "scales", rb_params_scales, 0);
  rb_define_method(cParams, "scales=", rb_params_set_scales, 1);

  rb_define_singleton_method(cJacobian, "alloc", rb_jacobian_alloc, 3);
  rb_define_method(cJacobian, "fixed", rb_jacobian_fixed, 3);
  rb_define_method(cJacobian, "adaptive", rb_jacobian_adaptive, 2);

  rb_define_const(mgsl_deriv, "STENCIL_CENTRAL", INT2FIX(GSL_DERIV_STENCIL_CENTRAL));
  rb_define_const(mgsl_deriv, "STENCIL_FORWARD", INT2FIX(GSL_DERIV_STENCIL_FORWARD));
  rb_define_const(mgsl_deriv, "STENCIL_BACKWARD", INT2FIX(GSL_DERIV_STENCIL_BACKWARD));
  rb_define_const(mgsl_deriv, "STEP_ABSOLUTE", INT2FIX(GSL_DERIV_STEP_ABSOLUTE));
  rb_define_const(mgsl_deriv, "STEP_RELATIVE", INT2FIX(GSL_DERIV_STEP_RELATIVE));
  rb_define_const(mgsl_deriv, "STEP_USER_SCALE", INT2FIX(GSL_DERIV_STEP_USER_SCALE));
  rb_define_const(mgsl_deriv, "FILTER_NONE", INT2FIX(GSL_DERIV_FILTER_NONE));
  rb_define_const(mgsl_deriv, "MAX_DERIV_ORDER", INT2FIX(GSL_DERIV_MAX_DERIV_ORDER));
  rb_define_const(mgsl_deriv, "MAX_METHOD_ORDER", INT2FIX(GSL_DERIV_MAX_METHOD_ORDER));
  rb_define_const(mgsl_deriv, "MAX_STEPS", INT2FIX(GSL_DERIV_MAX_STEPS));
}

#endif /* GSL_2_9_LATER */
