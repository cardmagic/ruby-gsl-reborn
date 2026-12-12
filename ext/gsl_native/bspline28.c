#include "include/rb_gsl_array.h"
#include "include/rb_gsl_function.h"
#include <gsl/gsl_bspline.h>

#ifdef GSL_2_8_LATER

static void rb_bspline_status(int status, const char *what)
{
  if (status != GSL_SUCCESS)
    rb_gsl_error_handler(what, __FILE__, __LINE__, status);
}

static gsl_bspline_workspace *rb_bspline_workspace(VALUE obj)
{
  gsl_bspline_workspace *w;
  TypedData_Get_Struct(obj, gsl_bspline_workspace, &gsl_bspline_workspace_data_type, w);
  return w;
}

static gsl_vector *rb_bspline_vector_arg(VALUE *owner)
{
  gsl_vector *v;
  Data_Get_Vector(*owner, v);
  return v;
}

static gsl_matrix *rb_bspline_matrix_arg(VALUE obj)
{
  gsl_matrix *m;
  Data_Get_Matrix(obj, m);
  return m;
}

static gsl_vector *rb_bspline_weights(VALUE *owner)
{
  gsl_vector *wts;

  if (NIL_P(*owner))
    return NULL;
  Data_Get_Vector(*owner, wts);
  return wts;
}

static size_t rb_bspline_size(VALUE v, const char *name)
{
  size_t n;

  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "%s must be an Integer", name);
  n = NUM2SIZET(v);
  if (n == 0)
    rb_raise(rb_eArgError, "%s must be positive", name);
  return n;
}

static size_t rb_bspline_nderiv(VALUE v)
{
  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "derivative order must be an Integer");
  return NUM2SIZET(v);
}

static void rb_bspline_interval(VALUE va, VALUE vb, double *a, double *b)
{
  *a = NUM2DBL(va);
  *b = NUM2DBL(vb);
  if (!(*a < *b))
    rb_raise(rb_eArgError, "interval must satisfy a < b");
}

static VALUE rb_bspline_new_vector(size_t n)
{
  gsl_vector *v = gsl_vector_alloc(n);
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
}

static VALUE rb_bspline_new_matrix(size_t n1, size_t n2)
{
  gsl_matrix *m = gsl_matrix_alloc(n1, n2);
  return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, m);
}

static VALUE rb_gsl_bspline_alloc_ncontrol(VALUE klass, VALUE order, VALUE ncontrol)
{
  size_t k = rb_bspline_size(order, "spline order");
  size_t n = rb_bspline_size(ncontrol, "ncontrol");
  gsl_bspline_workspace *w;

  if (n < k)
    rb_raise(rb_eArgError, "ncontrol must be at least the spline order");
  w = gsl_bspline_alloc_ncontrol(k, n);
  return TypedData_Wrap_Struct(klass, &gsl_bspline_workspace_data_type, w);
}

static VALUE rb_gsl_bspline_ncontrol(VALUE obj)
{
  return SIZET2NUM(gsl_bspline_ncontrol(rb_bspline_workspace(obj)));
}

static VALUE rb_gsl_bspline_init_uniform(VALUE obj, VALUE va, VALUE vb)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  double a, b;

  rb_bspline_interval(va, vb, &a, &b);
  rb_bspline_status(gsl_bspline_init_uniform(a, b, w), "gsl_bspline_init_uniform");
  return obj;
}

static VALUE rb_gsl_bspline_init_periodic(VALUE obj, VALUE va, VALUE vb)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  double a, b;

  rb_bspline_interval(va, vb, &a, &b);
  rb_bspline_status(gsl_bspline_init_periodic(a, b, w), "gsl_bspline_init_periodic");
  return obj;
}

static VALUE rb_gsl_bspline_init_greville(VALUE obj, VALUE abscissae)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&abscissae);
  double abserr = 0.0;

  rb_bspline_status(gsl_bspline_init_greville(x, w, &abserr), "gsl_bspline_init_greville");
  RB_GC_GUARD(abscissae);
  return rb_float_new(abserr);
}

static VALUE rb_gsl_bspline_init_interp(VALUE obj, VALUE vx)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&vx);

  rb_bspline_status(gsl_bspline_init_interp(x, w), "gsl_bspline_init_interp");
  RB_GC_GUARD(vx);
  return obj;
}

static VALUE rb_gsl_bspline_init_hermite(VALUE obj, VALUE vnderiv, VALUE vx)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&vx);
  size_t nderiv = rb_bspline_nderiv(vnderiv);

  rb_bspline_status(gsl_bspline_init_hermite(nderiv, x, w), "gsl_bspline_init_hermite");
  RB_GC_GUARD(vx);
  return obj;
}

static VALUE rb_gsl_bspline_init_augment(VALUE obj, VALUE breaks)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *tau = rb_bspline_vector_arg(&breaks);

  rb_bspline_status(gsl_bspline_init_augment(tau, w), "gsl_bspline_init_augment");
  RB_GC_GUARD(breaks);
  return obj;
}

static VALUE rb_gsl_bspline_basis(VALUE obj, VALUE vx)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  VALUE vbk = rb_bspline_new_vector(gsl_bspline_order(w));
  gsl_vector *bk = rb_bspline_vector_arg(&vbk);
  size_t istart = 0;

  rb_bspline_status(gsl_bspline_basis(NUM2DBL(vx), bk, &istart, w), "gsl_bspline_basis");
  RB_GC_GUARD(vbk);
  return rb_ary_new3(2, vbk, SIZET2NUM(istart));
}

static VALUE rb_gsl_bspline_basis_deriv(VALUE obj, VALUE vx, VALUE vnderiv)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  size_t nderiv = rb_bspline_nderiv(vnderiv);
  size_t order = gsl_bspline_order(w);
  VALUE vdB;
  gsl_matrix *dB;
  size_t istart = 0;

  if (nderiv >= order)
    rb_raise(rb_eArgError, "derivative order must be less than spline order %zu", order);
  vdB = rb_bspline_new_matrix(order, nderiv + 1);
  dB = rb_bspline_matrix_arg(vdB);
  rb_bspline_status(gsl_bspline_basis_deriv(NUM2DBL(vx), nderiv, dB, &istart, w),
                    "gsl_bspline_basis_deriv");
  RB_GC_GUARD(vdB);
  return rb_ary_new3(2, vdB, SIZET2NUM(istart));
}

static VALUE rb_gsl_bspline_basis_integ(VALUE obj, VALUE va, VALUE vb)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  double a, b;
  VALUE vbint = rb_bspline_new_vector(gsl_bspline_ncontrol(w));
  gsl_vector *bint = rb_bspline_vector_arg(&vbint);

  rb_bspline_interval(va, vb, &a, &b);
  rb_bspline_status(gsl_bspline_basis_integ(a, b, bint, w), "gsl_bspline_basis_integ");
  RB_GC_GUARD(vbint);
  return vbint;
}

static VALUE rb_gsl_bspline_eval_basis(VALUE obj, VALUE vx)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  VALUE vB = rb_bspline_new_vector(gsl_bspline_ncontrol(w));
  gsl_vector *B = rb_bspline_vector_arg(&vB);

  rb_bspline_status(gsl_bspline_eval_basis(NUM2DBL(vx), B, w), "gsl_bspline_eval_basis");
  RB_GC_GUARD(vB);
  return vB;
}

static VALUE rb_gsl_bspline_eval_deriv_basis(VALUE obj, VALUE vx, VALUE vnderiv)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  size_t nderiv = rb_bspline_nderiv(vnderiv);
  size_t order = gsl_bspline_order(w);
  VALUE vdB;
  gsl_matrix *dB;

  if (nderiv >= order)
    rb_raise(rb_eArgError, "derivative order must be less than spline order %zu", order);
  vdB = rb_bspline_new_matrix(gsl_bspline_ncontrol(w), nderiv + 1);
  dB = rb_bspline_matrix_arg(vdB);
  rb_bspline_status(gsl_bspline_eval_deriv_basis(NUM2DBL(vx), nderiv, dB, w),
                    "gsl_bspline_eval_deriv_basis");
  RB_GC_GUARD(vdB);
  return vdB;
}

static VALUE rb_gsl_bspline_calc(VALUE obj, VALUE vx, VALUE vc)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *c = rb_bspline_vector_arg(&vc);
  double result = 0.0;

  rb_bspline_status(gsl_bspline_calc(NUM2DBL(vx), c, &result, w), "gsl_bspline_calc");
  RB_GC_GUARD(vc);
  return rb_float_new(result);
}

static VALUE rb_gsl_bspline_calc_deriv(VALUE obj, VALUE vx, VALUE vc, VALUE vnderiv)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *c = rb_bspline_vector_arg(&vc);
  double result = 0.0;

  rb_bspline_status(gsl_bspline_calc_deriv(NUM2DBL(vx), c, rb_bspline_nderiv(vnderiv),
                                           &result, w),
                    "gsl_bspline_calc_deriv");
  RB_GC_GUARD(vc);
  return rb_float_new(result);
}

static VALUE rb_gsl_bspline_calc_integ(VALUE obj, VALUE va, VALUE vb, VALUE vc)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *c = rb_bspline_vector_arg(&vc);
  double a, b, result = 0.0;

  rb_bspline_interval(va, vb, &a, &b);
  rb_bspline_status(gsl_bspline_calc_integ(a, b, c, &result, w), "gsl_bspline_calc_integ");
  RB_GC_GUARD(vc);
  return rb_float_new(result);
}

static VALUE rb_gsl_bspline_vector_calc(VALUE obj, VALUE vx, VALUE vc)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_matrix *c = rb_bspline_matrix_arg(vc);
  VALUE vr = rb_bspline_new_vector(c->size1);
  gsl_vector *result = rb_bspline_vector_arg(&vr);

  rb_bspline_status(gsl_bspline_vector_calc(NUM2DBL(vx), c, result, w),
                    "gsl_bspline_vector_calc");
  RB_GC_GUARD(vc);
  RB_GC_GUARD(vr);
  return vr;
}

static VALUE rb_gsl_bspline_vector_calc_deriv(VALUE obj, VALUE vx, VALUE vc, VALUE vnderiv)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_matrix *c = rb_bspline_matrix_arg(vc);
  VALUE vr = rb_bspline_new_vector(c->size1);
  gsl_vector *result = rb_bspline_vector_arg(&vr);

  rb_bspline_status(gsl_bspline_vector_calc_deriv(NUM2DBL(vx), c, rb_bspline_nderiv(vnderiv),
                                                  result, w),
                    "gsl_bspline_vector_calc_deriv");
  RB_GC_GUARD(vc);
  RB_GC_GUARD(vr);
  return vr;
}

static VALUE rb_bspline_fit2(VALUE obj, VALUE vx, VALUE vy,
                             int (*solve)(const gsl_vector *, const gsl_vector *,
                                          gsl_vector *, double *, gsl_bspline_workspace *),
                             const char *what)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&vx);
  gsl_vector *y = rb_bspline_vector_arg(&vy);
  VALUE vc = rb_bspline_new_vector(gsl_bspline_ncontrol(w));
  gsl_vector *c = rb_bspline_vector_arg(&vc);
  double chisq = 0.0;

  rb_bspline_status(solve(x, y, c, &chisq, w), what);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vy);
  RB_GC_GUARD(vc);
  return rb_ary_new3(2, vc, rb_float_new(chisq));
}

static VALUE rb_bspline_fit3(VALUE obj, VALUE vx, VALUE vy, VALUE vwts,
                             int (*solve)(const gsl_vector *, const gsl_vector *,
                                          const gsl_vector *, gsl_vector *, double *,
                                          gsl_bspline_workspace *),
                             const char *what)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&vx);
  gsl_vector *y = rb_bspline_vector_arg(&vy);
  gsl_vector *wts = rb_bspline_weights(&vwts);
  VALUE vc = rb_bspline_new_vector(gsl_bspline_ncontrol(w));
  gsl_vector *c = rb_bspline_vector_arg(&vc);
  double chisq = 0.0;

  rb_bspline_status(solve(x, y, wts, c, &chisq, w), what);
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vy);
  RB_GC_GUARD(vwts);
  RB_GC_GUARD(vc);
  return rb_ary_new3(2, vc, rb_float_new(chisq));
}

static VALUE rb_gsl_bspline_lssolve(VALUE obj, VALUE vx, VALUE vy)
{
  return rb_bspline_fit2(obj, vx, vy, gsl_bspline_lssolve, "gsl_bspline_lssolve");
}

static VALUE rb_gsl_bspline_wlssolve(VALUE obj, VALUE vx, VALUE vy, VALUE vwts)
{
  return rb_bspline_fit3(obj, vx, vy, vwts, gsl_bspline_wlssolve, "gsl_bspline_wlssolve");
}

static VALUE rb_gsl_bspline_plssolve(VALUE obj, VALUE vx, VALUE vy)
{
  return rb_bspline_fit2(obj, vx, vy, gsl_bspline_plssolve, "gsl_bspline_plssolve");
}

static VALUE rb_gsl_bspline_pwlssolve(VALUE obj, VALUE vx, VALUE vy, VALUE vwts)
{
  return rb_bspline_fit3(obj, vx, vy, vwts, gsl_bspline_pwlssolve, "gsl_bspline_pwlssolve");
}

static VALUE rb_gsl_bspline_plsqr(VALUE obj, VALUE vx, VALUE vy, VALUE vwts)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&vx);
  gsl_vector *y = rb_bspline_vector_arg(&vy);
  gsl_vector *wts = rb_bspline_weights(&vwts);
  size_t ncoef = gsl_bspline_ncontrol(w) - gsl_bspline_order(w) + 1;
  VALUE vR = rb_bspline_new_matrix(ncoef, ncoef);
  VALUE vqty = rb_bspline_new_vector(ncoef);
  gsl_matrix *R = rb_bspline_matrix_arg(vR);
  gsl_vector *qty = rb_bspline_vector_arg(&vqty);
  double rnorm = 0.0;

  rb_bspline_status(gsl_bspline_plsqr(x, y, wts, R, qty, &rnorm, w), "gsl_bspline_plsqr");
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vy);
  RB_GC_GUARD(vwts);
  RB_GC_GUARD(vR);
  RB_GC_GUARD(vqty);
  return rb_ary_new3(3, vR, vqty, rb_float_new(rnorm));
}

static VALUE rb_gsl_bspline_lsnormal(VALUE obj, VALUE vx, VALUE vy, VALUE vwts)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&vx);
  gsl_vector *y = rb_bspline_vector_arg(&vy);
  gsl_vector *wts = rb_bspline_weights(&vwts);
  size_t n = gsl_bspline_ncontrol(w);
  VALUE vxty = rb_bspline_new_vector(n);
  VALUE vxtx = rb_bspline_new_matrix(n, gsl_bspline_order(w));
  gsl_vector *xty = rb_bspline_vector_arg(&vxty);
  gsl_matrix *xtx = rb_bspline_matrix_arg(vxtx);

  rb_bspline_status(gsl_bspline_lsnormal(x, y, wts, xty, xtx, w), "gsl_bspline_lsnormal");
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vy);
  RB_GC_GUARD(vwts);
  RB_GC_GUARD(vxty);
  RB_GC_GUARD(vxtx);
  return rb_ary_new3(2, vxty, vxtx);
}

static VALUE rb_gsl_bspline_gram(VALUE obj, VALUE vnderiv)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  size_t n = gsl_bspline_ncontrol(w);
  VALUE vG = rb_bspline_new_matrix(n, gsl_bspline_order(w));
  gsl_matrix *G = rb_bspline_matrix_arg(vG);

  rb_bspline_status(gsl_bspline_gram(rb_bspline_nderiv(vnderiv), G, w), "gsl_bspline_gram");
  RB_GC_GUARD(vG);
  return vG;
}

static gsl_matrix *rb_bspline_factor(VALUE obj, int argc, VALUE *argv, VALUE *guard)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);

  if (argc == 0) {
    *guard = Qnil;
    return w->XTX;
  }
  if (argc == 1) {
    *guard = argv[0];
    return rb_bspline_matrix_arg(argv[0]);
  }
  rb_raise(rb_eArgError, "wrong number of arguments (%d for 0..1)", argc);
}

static VALUE rb_gsl_bspline_covariance(int argc, VALUE *argv, VALUE obj)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  size_t n = gsl_bspline_ncontrol(w);
  VALUE guard = Qnil;
  gsl_matrix *xtx = rb_bspline_factor(obj, argc, argv, &guard);
  VALUE vcov = rb_bspline_new_matrix(n, n);
  gsl_matrix *cov = rb_bspline_matrix_arg(vcov);

  rb_bspline_status(gsl_bspline_covariance(xtx, cov, w), "gsl_bspline_covariance");
  RB_GC_GUARD(guard);
  RB_GC_GUARD(vcov);
  return vcov;
}

static VALUE rb_gsl_bspline_rcond(int argc, VALUE *argv, VALUE obj)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  VALUE guard = Qnil;
  gsl_matrix *xtx = rb_bspline_factor(obj, argc, argv, &guard);
  double rcond = 0.0;

  rb_bspline_status(gsl_bspline_rcond(xtx, &rcond, w), "gsl_bspline_rcond");
  RB_GC_GUARD(guard);
  return rb_float_new(rcond);
}

static VALUE rb_gsl_bspline_residuals(VALUE obj, VALUE vx, VALUE vy, VALUE vc)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&vx);
  gsl_vector *y = rb_bspline_vector_arg(&vy);
  gsl_vector *c = rb_bspline_vector_arg(&vc);
  VALUE vr = rb_bspline_new_vector(x->size);
  gsl_vector *r = rb_bspline_vector_arg(&vr);

  rb_bspline_status(gsl_bspline_residuals(x, y, c, r, w), "gsl_bspline_residuals");
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vy);
  RB_GC_GUARD(vc);
  RB_GC_GUARD(vr);
  return vr;
}

static VALUE rb_gsl_bspline_proj_rhs(VALUE obj, VALUE func)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_function *F;
  VALUE vy;
  gsl_vector *y;

  if (!rb_obj_is_kind_of(func, cgsl_function))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::Function expected)",
             rb_class2name(CLASS_OF(func)));
  TypedData_Get_Struct(func, gsl_function, &gsl_function_data_type, F);
  vy = rb_bspline_new_vector(gsl_bspline_ncontrol(w));
  y = rb_bspline_vector_arg(&vy);
  rb_bspline_status(gsl_bspline_proj_rhs(F, y, w), "gsl_bspline_proj_rhs");
  RB_GC_GUARD(func);
  RB_GC_GUARD(vy);
  return vy;
}

static VALUE rb_gsl_bspline_oprod(VALUE obj, VALUE vnderiv, VALUE vx)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  VALUE vA = rb_bspline_new_matrix(gsl_bspline_ncontrol(w), gsl_bspline_order(w));
  gsl_matrix *A = rb_bspline_matrix_arg(vA);

  rb_bspline_status(gsl_bspline_oprod(rb_bspline_nderiv(vnderiv), NUM2DBL(vx), A, w),
                    "gsl_bspline_oprod");
  RB_GC_GUARD(vA);
  return vA;
}

static VALUE rb_gsl_bspline_col_interp(VALUE obj, VALUE vtau)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *tau = rb_bspline_vector_arg(&vtau);
  size_t k = gsl_bspline_order(w);
  size_t cols = 3 * (k - 1) + 1;
  VALUE vxb = rb_bspline_new_matrix(gsl_bspline_ncontrol(w), cols);
  gsl_matrix *xb = rb_bspline_matrix_arg(vxb);

  rb_bspline_status(gsl_bspline_col_interp(tau, xb, w), "gsl_bspline_col_interp");
  RB_GC_GUARD(vtau);
  RB_GC_GUARD(vxb);
  return vxb;
}

static VALUE rb_gsl_bspline_interp_chermite(VALUE obj, VALUE vx, VALUE vy, VALUE vdy)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  gsl_vector *x = rb_bspline_vector_arg(&vx);
  gsl_vector *y = rb_bspline_vector_arg(&vy);
  gsl_vector *dy = rb_bspline_vector_arg(&vdy);
  VALUE vc = rb_bspline_new_vector(gsl_bspline_ncontrol(w));
  gsl_vector *c = rb_bspline_vector_arg(&vc);

  rb_bspline_status(gsl_bspline_interp_chermite(x, y, dy, c, w),
                    "gsl_bspline_interp_chermite");
  RB_GC_GUARD(vx);
  RB_GC_GUARD(vy);
  RB_GC_GUARD(vdy);
  RB_GC_GUARD(vc);
  return vc;
}

static VALUE rb_gsl_bspline_find_interval(VALUE obj, VALUE vx)
{
  gsl_bspline_workspace *w = rb_bspline_workspace(obj);
  int flag = 0;
  size_t i = gsl_bspline_find_interval(NUM2DBL(vx), &flag, w);

  return rb_ary_new3(2, SIZET2NUM(i), INT2NUM(flag));
}

void Init_gsl_bspline_28(VALUE klass)
{
  rb_define_singleton_method(klass, "alloc_ncontrol", rb_gsl_bspline_alloc_ncontrol, 2);
  rb_define_method(klass, "ncontrol", rb_gsl_bspline_ncontrol, 0);
  rb_define_method(klass, "init_uniform", rb_gsl_bspline_init_uniform, 2);
  rb_define_method(klass, "init_periodic", rb_gsl_bspline_init_periodic, 2);
  rb_define_method(klass, "init_greville", rb_gsl_bspline_init_greville, 1);
  rb_define_method(klass, "init_interp", rb_gsl_bspline_init_interp, 1);
  rb_define_method(klass, "init_hermite", rb_gsl_bspline_init_hermite, 2);
  rb_define_method(klass, "init_augment", rb_gsl_bspline_init_augment, 1);
  rb_define_method(klass, "basis", rb_gsl_bspline_basis, 1);
  rb_define_method(klass, "basis_deriv", rb_gsl_bspline_basis_deriv, 2);
  rb_define_method(klass, "basis_integ", rb_gsl_bspline_basis_integ, 2);
  rb_define_method(klass, "eval_basis", rb_gsl_bspline_eval_basis, 1);
  rb_define_method(klass, "eval_deriv_basis", rb_gsl_bspline_eval_deriv_basis, 2);
  rb_define_method(klass, "calc", rb_gsl_bspline_calc, 2);
  rb_define_method(klass, "calc_deriv", rb_gsl_bspline_calc_deriv, 3);
  rb_define_method(klass, "calc_integ", rb_gsl_bspline_calc_integ, 3);
  rb_define_method(klass, "vector_calc", rb_gsl_bspline_vector_calc, 2);
  rb_define_method(klass, "vector_calc_deriv", rb_gsl_bspline_vector_calc_deriv, 3);
  rb_define_method(klass, "lssolve", rb_gsl_bspline_lssolve, 2);
  rb_define_method(klass, "wlssolve", rb_gsl_bspline_wlssolve, 3);
  rb_define_method(klass, "pwlssolve", rb_gsl_bspline_pwlssolve, 3);
  rb_define_method(klass, "plssolve", rb_gsl_bspline_plssolve, 2);
  rb_define_method(klass, "plsqr", rb_gsl_bspline_plsqr, 3);
  rb_define_method(klass, "lsnormal", rb_gsl_bspline_lsnormal, 3);
  rb_define_method(klass, "gram", rb_gsl_bspline_gram, 1);
  rb_define_method(klass, "covariance", rb_gsl_bspline_covariance, -1);
  rb_define_method(klass, "rcond", rb_gsl_bspline_rcond, -1);
  rb_define_method(klass, "residuals", rb_gsl_bspline_residuals, 3);
  rb_define_method(klass, "proj_rhs", rb_gsl_bspline_proj_rhs, 1);
  rb_define_method(klass, "oprod", rb_gsl_bspline_oprod, 2);
  rb_define_method(klass, "col_interp", rb_gsl_bspline_col_interp, 1);
  rb_define_method(klass, "interp_chermite", rb_gsl_bspline_interp_chermite, 3);
  rb_define_method(klass, "find_interval", rb_gsl_bspline_find_interval, 1);
}

#endif /* GSL_2_8_LATER */
