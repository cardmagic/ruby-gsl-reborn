#include "include/rb_gsl_array.h"
#include "include/rb_gsl_function.h"
#include "include/rb_gsl_integration.h"
#include <gsl/gsl_math.h>

static VALUE rb_quad_vector_copy(const double *src, size_t n)
{
  gsl_vector *v = gsl_vector_alloc(n);
  size_t i;
  VALUE obj;

  for (i = 0; i < n; i++)
    gsl_vector_set(v, i, src[i]);
  obj = TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
  RB_GC_GUARD(obj);
  return obj;
}

static size_t rb_quad_size(VALUE v, const char *name)
{
  size_t n;

  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "%s must be an Integer", name);
  n = NUM2SIZET(v);
  if (n == 0)
    rb_raise(rb_eArgError, "%s must be positive", name);
  return n;
}

static void rb_quad_status(int status, const char *what)
{
  if (status != GSL_SUCCESS)
    rb_gsl_error_handler(what, __FILE__, __LINE__, status);
}

static void rb_quad_require(const void *ptr, const char *what)
{
  if (ptr == NULL)
    rb_raise(rb_eRuntimeError, "%s failed", what);
}

#ifdef GSL_2_4_LATER

static VALUE cFixed;

enum {
  RB_GSL_FIXED_LEGENDRE = 0,
  RB_GSL_FIXED_CHEBYSHEV,
  RB_GSL_FIXED_GEGENBAUER,
  RB_GSL_FIXED_JACOBI,
  RB_GSL_FIXED_LAGUERRE,
  RB_GSL_FIXED_HERMITE,
  RB_GSL_FIXED_EXPONENTIAL,
  RB_GSL_FIXED_RATIONAL,
  RB_GSL_FIXED_CHEBYSHEV2
};

static void rb_fixed_free(void *p)
{
  gsl_integration_fixed_free((gsl_integration_fixed_workspace *)p);
}

static const rb_data_type_t rb_fixed_data_type = {
  .wrap_struct_name = "GSL::Integration::Fixed",
  .function = {
    .dmark = NULL,
    .dfree = rb_fixed_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static gsl_integration_fixed_workspace *rb_fixed_get(VALUE obj)
{
  gsl_integration_fixed_workspace *w;

  if (!rb_obj_is_kind_of(obj, cFixed))
    rb_raise(rb_eTypeError, "wrong argument type %s (Integration::Fixed expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, gsl_integration_fixed_workspace, &rb_fixed_data_type, w);
  return w;
}

static const gsl_integration_fixed_type *rb_fixed_type_name(const char *name)
{
  if (strcmp(name, "legendre") == 0)
    return gsl_integration_fixed_legendre;
  if (strcmp(name, "chebyshev") == 0 || strcmp(name, "chebyshev1") == 0)
    return gsl_integration_fixed_chebyshev;
  if (strcmp(name, "gegenbauer") == 0)
    return gsl_integration_fixed_gegenbauer;
  if (strcmp(name, "jacobi") == 0)
    return gsl_integration_fixed_jacobi;
  if (strcmp(name, "laguerre") == 0)
    return gsl_integration_fixed_laguerre;
  if (strcmp(name, "hermite") == 0)
    return gsl_integration_fixed_hermite;
  if (strcmp(name, "exponential") == 0)
    return gsl_integration_fixed_exponential;
  if (strcmp(name, "rational") == 0)
    return gsl_integration_fixed_rational;
  if (strcmp(name, "chebyshev2") == 0)
    return gsl_integration_fixed_chebyshev2;
  rb_raise(rb_eArgError, "unknown fixed quadrature type \"%s\"", name);
}

static const gsl_integration_fixed_type *rb_fixed_type(VALUE t)
{
  const char *name;
  const gsl_integration_fixed_type *type;

  if (SYMBOL_P(t))
    return rb_fixed_type_name(rb_id2name(SYM2ID(t)));
  if (RB_TYPE_P(t, T_STRING)) {
    name = StringValueCStr(t);
    type = rb_fixed_type_name(name);
    RB_GC_GUARD(t);
    return type;
  }
  if (RB_INTEGER_TYPE_P(t)) {
    switch (NUM2INT(t)) {
    case RB_GSL_FIXED_LEGENDRE:
      return gsl_integration_fixed_legendre;
    case RB_GSL_FIXED_CHEBYSHEV:
      return gsl_integration_fixed_chebyshev;
    case RB_GSL_FIXED_GEGENBAUER:
      return gsl_integration_fixed_gegenbauer;
    case RB_GSL_FIXED_JACOBI:
      return gsl_integration_fixed_jacobi;
    case RB_GSL_FIXED_LAGUERRE:
      return gsl_integration_fixed_laguerre;
    case RB_GSL_FIXED_HERMITE:
      return gsl_integration_fixed_hermite;
    case RB_GSL_FIXED_EXPONENTIAL:
      return gsl_integration_fixed_exponential;
    case RB_GSL_FIXED_RATIONAL:
      return gsl_integration_fixed_rational;
    case RB_GSL_FIXED_CHEBYSHEV2:
      return gsl_integration_fixed_chebyshev2;
    default:
      rb_raise(rb_eArgError, "unknown fixed quadrature type %d", NUM2INT(t));
    }
  }
  rb_raise(rb_eTypeError, "quadrature type must be a String, Symbol, or Integer");
}

static VALUE rb_fixed_alloc(int argc, VALUE *argv, VALUE klass)
{
  const gsl_integration_fixed_type *type;
  size_t n;
  double a, b, alpha, beta;
  gsl_integration_fixed_workspace *w;

  if (argc < 4 || argc > 6)
    rb_raise(rb_eArgError, "wrong number of arguments (%d for 4..6)", argc);
  type = rb_fixed_type(argv[0]);
  n = rb_quad_size(argv[1], "n");
  a = NUM2DBL(argv[2]);
  b = NUM2DBL(argv[3]);
  alpha = argc > 4 ? NUM2DBL(argv[4]) : 0.0;
  beta = argc > 5 ? NUM2DBL(argv[5]) : 0.0;
  w = gsl_integration_fixed_alloc(type, n, a, b, alpha, beta);
  rb_quad_require(w, "gsl_integration_fixed_alloc");
  return TypedData_Wrap_Struct(klass, &rb_fixed_data_type, w);
}

static VALUE rb_fixed_n(VALUE obj)
{
  return SIZET2NUM(gsl_integration_fixed_n(rb_fixed_get(obj)));
}

static VALUE rb_fixed_nodes(VALUE obj)
{
  gsl_integration_fixed_workspace *w = rb_fixed_get(obj);
  return rb_quad_vector_copy(gsl_integration_fixed_nodes(w), gsl_integration_fixed_n(w));
}

static VALUE rb_fixed_weights(VALUE obj)
{
  gsl_integration_fixed_workspace *w = rb_fixed_get(obj);
  return rb_quad_vector_copy(gsl_integration_fixed_weights(w), gsl_integration_fixed_n(w));
}

static VALUE rb_fixed_integrate(VALUE obj, VALUE func)
{
  gsl_integration_fixed_workspace *w = rb_fixed_get(obj);
  gsl_function *F;
  double result = 0.0;

  if (!rb_obj_is_kind_of(func, cgsl_function))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::Function expected)",
             rb_class2name(CLASS_OF(func)));
  TypedData_Get_Struct(func, gsl_function, &gsl_function_data_type, F);
  rb_quad_status(gsl_integration_fixed(F, &result, w), "gsl_integration_fixed");
  RB_GC_GUARD(func);
  return rb_float_new(result);
}

static VALUE rb_function_integration_fixed(VALUE func, VALUE table)
{
  return rb_fixed_integrate(table, func);
}

static VALUE rb_module_integration_fixed(VALUE module, VALUE func, VALUE table)
{
  (void)module;
  return rb_fixed_integrate(table, func);
}

static void Init_gsl_integration_fixed(VALUE mgsl_integ)
{
  cFixed = rb_define_class_under(mgsl_integ, "Fixed", cGSL_Object);
  rb_define_singleton_method(cFixed, "alloc", rb_fixed_alloc, -1);
  rb_define_method(cFixed, "n", rb_fixed_n, 0);
  rb_define_method(cFixed, "nodes", rb_fixed_nodes, 0);
  rb_define_method(cFixed, "weights", rb_fixed_weights, 0);
  rb_define_method(cFixed, "integrate", rb_fixed_integrate, 1);
  rb_define_method(cgsl_function, "integration_fixed", rb_function_integration_fixed, 1);
  rb_define_alias(cgsl_function, "fixed", "integration_fixed");
  rb_define_module_function(mgsl_integ, "fixed", rb_module_integration_fixed, 2);

  rb_define_const(cFixed, "LEGENDRE", INT2FIX(RB_GSL_FIXED_LEGENDRE));
  rb_define_const(cFixed, "CHEBYSHEV", INT2FIX(RB_GSL_FIXED_CHEBYSHEV));
  rb_define_const(cFixed, "GEGENBAUER", INT2FIX(RB_GSL_FIXED_GEGENBAUER));
  rb_define_const(cFixed, "JACOBI", INT2FIX(RB_GSL_FIXED_JACOBI));
  rb_define_const(cFixed, "LAGUERRE", INT2FIX(RB_GSL_FIXED_LAGUERRE));
  rb_define_const(cFixed, "HERMITE", INT2FIX(RB_GSL_FIXED_HERMITE));
  rb_define_const(cFixed, "EXPONENTIAL", INT2FIX(RB_GSL_FIXED_EXPONENTIAL));
  rb_define_const(cFixed, "RATIONAL", INT2FIX(RB_GSL_FIXED_RATIONAL));
  rb_define_const(cFixed, "CHEBYSHEV2", INT2FIX(RB_GSL_FIXED_CHEBYSHEV2));
}

#endif /* GSL_2_4_LATER */

#ifdef GSL_2_5_LATER

static VALUE cRomberg;

static void rb_romberg_free(void *p)
{
  gsl_integration_romberg_free((gsl_integration_romberg_workspace *)p);
}

static const rb_data_type_t rb_romberg_data_type = {
  .wrap_struct_name = "GSL::Integration::Romberg",
  .function = {
    .dmark = NULL,
    .dfree = rb_romberg_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static gsl_integration_romberg_workspace *rb_romberg_get(VALUE obj)
{
  gsl_integration_romberg_workspace *w;

  if (!rb_obj_is_kind_of(obj, cRomberg))
    rb_raise(rb_eTypeError, "wrong argument type %s (Integration::Romberg expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, gsl_integration_romberg_workspace, &rb_romberg_data_type, w);
  return w;
}

static VALUE rb_romberg_alloc(VALUE klass, VALUE n)
{
  gsl_integration_romberg_workspace *w;
  w = gsl_integration_romberg_alloc(rb_quad_size(n, "n"));
  rb_quad_require(w, "gsl_integration_romberg_alloc");
  return TypedData_Wrap_Struct(klass, &rb_romberg_data_type, w);
}

static VALUE rb_romberg_n(VALUE obj)
{
  gsl_integration_romberg_workspace *w = rb_romberg_get(obj);
  return SIZET2NUM(w->n);
}

static VALUE rb_romberg_eval(VALUE func, double a, double b, double epsabs, double epsrel, VALUE ws)
{
  gsl_function *F;
  gsl_integration_romberg_workspace *w = rb_romberg_get(ws);
  double result = 0.0;
  size_t neval = 0;

  if (!rb_obj_is_kind_of(func, cgsl_function))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::Function expected)",
             rb_class2name(CLASS_OF(func)));
  TypedData_Get_Struct(func, gsl_function, &gsl_function_data_type, F);
  rb_quad_status(gsl_integration_romberg(F, a, b, epsabs, epsrel, &result, &neval, w),
                 "gsl_integration_romberg");
  RB_GC_GUARD(func);
  RB_GC_GUARD(ws);
  return rb_ary_new3(2, rb_float_new(result), SIZET2NUM(neval));
}

static VALUE rb_romberg_parse(int argc, VALUE *argv, VALUE func, int func_is_argv0)
{
  int base = func_is_argv0 ? 1 : 0;
  int narg = argc - base;
  double a, b, epsabs = 0.0, epsrel = 1.0e-10;
  VALUE ws;
  VALUE function;

  if (narg < 2 || narg > 5)
    rb_raise(rb_eArgError, "wrong number of arguments (%d for 2..5)", narg);
  function = func_is_argv0 ? argv[0] : func;
  a = NUM2DBL(argv[base]);
  b = NUM2DBL(argv[base + 1]);
  if (!(a < b))
    rb_raise(rb_eArgError, "interval must satisfy a < b");

  if (narg == 2) {
    ws = rb_romberg_alloc(cRomberg, INT2FIX(16));
  } else if (narg == 3) {
    ws = argv[base + 2];
  } else if (narg == 4) {
    epsabs = NUM2DBL(argv[base + 2]);
    epsrel = NUM2DBL(argv[base + 3]);
    ws = rb_romberg_alloc(cRomberg, INT2FIX(16));
  } else {
    epsabs = NUM2DBL(argv[base + 2]);
    epsrel = NUM2DBL(argv[base + 3]);
    ws = argv[base + 4];
  }
  if (!(epsabs >= 0.0) || !(epsrel >= 0.0))
    rb_raise(rb_eArgError, "tolerances must be non-negative");
  return rb_romberg_eval(function, a, b, epsabs, epsrel, ws);
}

static VALUE rb_function_integration_romberg(int argc, VALUE *argv, VALUE func)
{
  return rb_romberg_parse(argc, argv, func, 0);
}

static VALUE rb_module_integration_romberg(int argc, VALUE *argv, VALUE module)
{
  (void)module;
  return rb_romberg_parse(argc, argv, Qnil, 1);
}

static void Init_gsl_integration_romberg(VALUE mgsl_integ)
{
  cRomberg = rb_define_class_under(mgsl_integ, "Romberg", cGSL_Object);
  rb_define_singleton_method(cRomberg, "alloc", rb_romberg_alloc, 1);
  rb_define_method(cRomberg, "n", rb_romberg_n, 0);
  rb_define_method(cgsl_function, "integration_romberg", rb_function_integration_romberg, -1);
  rb_define_alias(cgsl_function, "romberg", "integration_romberg");
  rb_define_module_function(mgsl_integ, "romberg", rb_module_integration_romberg, -1);
}

#endif /* GSL_2_5_LATER */

#ifdef GSL_2_8_LATER

static VALUE cLebedev;

static void rb_lebedev_free(void *p)
{
  gsl_integration_lebedev_free((gsl_integration_lebedev_workspace *)p);
}

static const rb_data_type_t rb_lebedev_data_type = {
  .wrap_struct_name = "GSL::Integration::Lebedev",
  .function = {
    .dmark = NULL,
    .dfree = rb_lebedev_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static gsl_integration_lebedev_workspace *rb_lebedev_get(VALUE obj)
{
  gsl_integration_lebedev_workspace *w;
  TypedData_Get_Struct(obj, gsl_integration_lebedev_workspace, &rb_lebedev_data_type, w);
  return w;
}

static VALUE rb_lebedev_alloc(VALUE klass, VALUE n)
{
  gsl_integration_lebedev_workspace *w;
  w = gsl_integration_lebedev_alloc(rb_quad_size(n, "n"));
  rb_quad_require(w, "gsl_integration_lebedev_alloc");
  return TypedData_Wrap_Struct(klass, &rb_lebedev_data_type, w);
}

static VALUE rb_lebedev_n(VALUE obj)
{
  return SIZET2NUM(gsl_integration_lebedev_n(rb_lebedev_get(obj)));
}

static VALUE rb_lebedev_coord(VALUE obj, double *(*field)(gsl_integration_lebedev_workspace *))
{
  gsl_integration_lebedev_workspace *w = rb_lebedev_get(obj);
  return rb_quad_vector_copy(field(w), gsl_integration_lebedev_n(w));
}

static double *rb_lebedev_x(gsl_integration_lebedev_workspace *w) { return w->x; }
static double *rb_lebedev_y(gsl_integration_lebedev_workspace *w) { return w->y; }
static double *rb_lebedev_z(gsl_integration_lebedev_workspace *w) { return w->z; }
static double *rb_lebedev_theta(gsl_integration_lebedev_workspace *w) { return w->theta; }
static double *rb_lebedev_phi(gsl_integration_lebedev_workspace *w) { return w->phi; }
static double *rb_lebedev_weights(gsl_integration_lebedev_workspace *w) { return w->weights; }

static VALUE rb_lebedev_get_x(VALUE obj) { return rb_lebedev_coord(obj, rb_lebedev_x); }
static VALUE rb_lebedev_get_y(VALUE obj) { return rb_lebedev_coord(obj, rb_lebedev_y); }
static VALUE rb_lebedev_get_z(VALUE obj) { return rb_lebedev_coord(obj, rb_lebedev_z); }
static VALUE rb_lebedev_get_theta(VALUE obj) { return rb_lebedev_coord(obj, rb_lebedev_theta); }
static VALUE rb_lebedev_get_phi(VALUE obj) { return rb_lebedev_coord(obj, rb_lebedev_phi); }
static VALUE rb_lebedev_get_weights(VALUE obj) { return rb_lebedev_coord(obj, rb_lebedev_weights); }

static VALUE rb_lebedev_integrate(VALUE obj)
{
  gsl_integration_lebedev_workspace *w = rb_lebedev_get(obj);
  size_t n = gsl_integration_lebedev_n(w);
  size_t i;
  double sum = 0.0;

  if (!rb_block_given_p())
    rb_raise(rb_eArgError, "Lebedev#integrate requires a block");

  for (i = 0; i < n; i++) {
    VALUE theta = rb_float_new(w->theta[i]);
    VALUE phi = rb_float_new(w->phi[i]);
    VALUE result = rb_yield_values(2, theta, phi);
    sum += w->weights[i] * NUM2DBL(result);
    RB_GC_GUARD(theta);
    RB_GC_GUARD(phi);
    RB_GC_GUARD(result);
  }
  return rb_float_new(sum * 4.0 * M_PI);
}

static void Init_gsl_integration_lebedev(VALUE mgsl_integ)
{
  cLebedev = rb_define_class_under(mgsl_integ, "Lebedev", cGSL_Object);
  rb_define_singleton_method(cLebedev, "alloc", rb_lebedev_alloc, 1);
  rb_define_method(cLebedev, "n", rb_lebedev_n, 0);
  rb_define_method(cLebedev, "x", rb_lebedev_get_x, 0);
  rb_define_method(cLebedev, "y", rb_lebedev_get_y, 0);
  rb_define_method(cLebedev, "z", rb_lebedev_get_z, 0);
  rb_define_method(cLebedev, "theta", rb_lebedev_get_theta, 0);
  rb_define_method(cLebedev, "phi", rb_lebedev_get_phi, 0);
  rb_define_method(cLebedev, "weights", rb_lebedev_get_weights, 0);
  rb_define_method(cLebedev, "integrate", rb_lebedev_integrate, 0);
}

#endif /* GSL_2_8_LATER */

void Init_gsl_integration_quad(VALUE mgsl_integ)
{
#ifdef GSL_2_4_LATER
  Init_gsl_integration_fixed(mgsl_integ);
#endif
#ifdef GSL_2_5_LATER
  Init_gsl_integration_romberg(mgsl_integ);
#endif
#ifdef GSL_2_8_LATER
  Init_gsl_integration_lebedev(mgsl_integ);
#endif
  (void)mgsl_integ;
}
