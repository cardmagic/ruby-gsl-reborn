/*
 * movstat.c
 * Ruby bindings for GSL moving-window statistics (gsl_movstat), GSL 2.5+.
 */

#include "gsl_config.h"

#ifdef GSL_2_5_LATER

#include "include/rb_gsl.h"
#include "include/rb_gsl_array.h"

#include <stdint.h>
#include <gsl/gsl_movstat.h>

static VALUE cMovStat;

static ID id_call;
static ID id_init;
static ID id_insert;
static ID id_delete_oldest;
static ID id_get;
static ID id_respond_to;
static ID id_lt;

static void rb_gsl_movstat_free(void *p)
{
  if (p)
    gsl_movstat_free((gsl_movstat_workspace *)p);
}

static const rb_data_type_t gsl_movstat_workspace_data_type = {
  .wrap_struct_name = "GSL::MovStat",
  .function = {
    .dmark = NULL,
    .dfree = rb_gsl_movstat_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static int rb_movstat_responds(VALUE obj, ID mid)
{
  return RTEST(rb_funcall(obj, id_respond_to, 1, ID2SYM(mid)));
}

static size_t rb_movstat_size_arg(VALUE v, const char *name, int must_be_positive)
{
  size_t n;

  if (NIL_P(v))
    rb_raise(rb_eArgError, "%s is nil", name);
  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "%s must be an Integer", name);
  if (RTEST(rb_funcall(v, id_lt, 1, INT2FIX(0))))
    rb_raise(rb_eArgError, "%s must be non-negative", name);

  n = NUM2SIZET(v);
  if (must_be_positive && n == 0)
    rb_raise(rb_eArgError, "%s must be positive", name);
  return n;
}

/* GSL rounds an even K up to the next odd length. Reject that here so the
 * workspace window is the length the caller asked for. */
static size_t rb_movstat_odd_window(VALUE v)
{
  size_t k = rb_movstat_size_arg(v, "window size", 1);
  if ((k % 2) == 0)
    rb_raise(rb_eArgError, "window size must be odd (got %zu)", k);
  return k;
}

static void rb_movstat_check_span(size_t h, size_t j)
{
  if (h > SIZE_MAX - 1 || j > SIZE_MAX - 1 - h)
    rb_raise(rb_eArgError, "window is too large");
}

static gsl_movstat_end_t rb_movstat_endtype(VALUE v)
{
  int end;

  if (NIL_P(v))
    rb_raise(rb_eArgError, "end type is nil");
  if (!RB_INTEGER_TYPE_P(v))
    rb_raise(rb_eTypeError, "end type must be an Integer");

  end = NUM2INT(v);
  switch (end) {
  case GSL_MOVSTAT_END_PADZERO:
  case GSL_MOVSTAT_END_PADVALUE:
  case GSL_MOVSTAT_END_TRUNCATE:
    return (gsl_movstat_end_t)end;
  default:
    rb_raise(rb_eArgError, "invalid moving-window end type %d", end);
  }
}

static gsl_movstat_workspace *rb_movstat_workspace(VALUE obj)
{
  gsl_movstat_workspace *w = NULL;

  if (NIL_P(obj))
    rb_raise(rb_eArgError, "workspace is nil");
  TypedData_Get_Struct(obj, gsl_movstat_workspace, &gsl_movstat_workspace_data_type, w);
  if (w == NULL)
    rb_raise(rb_eRuntimeError, "NULL moving-window workspace");
  return w;
}

/* Drop a trailing workspace when called as GSL::MovStat.method(...). */
static gsl_movstat_workspace *rb_movstat_bind(VALUE obj, int *argc, VALUE *argv)
{
  VALUE ws;

  if (rb_obj_is_kind_of(obj, cMovStat))
    return rb_movstat_workspace(obj);
  if (*argc < 1)
    rb_raise(rb_eArgError, "too few arguments");

  ws = argv[*argc - 1];
  if (!rb_obj_is_kind_of(ws, cMovStat))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::MovStat expected)",
             rb_class2name(CLASS_OF(ws)));
  *argc -= 1;
  return rb_movstat_workspace(ws);
}

/* Data_Get_Vector may replace *obj with a converted view. The caller keeps
 * that VALUE alive for as long as the returned pointer is used. */
static gsl_vector *rb_movstat_vector(VALUE *obj)
{
  gsl_vector *v = NULL;

  if (NIL_P(*obj))
    rb_raise(rb_eArgError, "vector is nil");
  Data_Get_Vector(*obj, v);
  if (v == NULL)
    rb_raise(rb_eArgError, "vector is NULL");
  return v;
}

static VALUE rb_movstat_make_vector(size_t n)
{
  gsl_vector *v = gsl_vector_alloc(n);
  if (v == NULL)
    rb_raise(rb_eNoMemError, "gsl_vector_alloc failed");
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, v);
}

static void rb_movstat_same_length(const gsl_vector *x, const gsl_vector *y, const char *name)
{
  if (x->size != y->size)
    rb_raise(rb_eArgError, "%s length %zu does not match input length %zu",
             name, y->size, x->size);
}

static void rb_movstat_check(int status, const char *what)
{
  if (status != GSL_SUCCESS)
    rb_raise(rb_eRuntimeError, "%s failed: %s", what, gsl_strerror(status));
}

/* Built-in accumulators write into the workspace state. A custom
 * alloc_with_size can be smaller than they need; refuse that instead of
 * letting GSL write past the allocation. */
static void rb_movstat_require_state(const gsl_movstat_workspace *w,
                                    const gsl_movstat_accum *acc,
                                    const char *name)
{
  size_t need;

  if (acc == NULL || acc->size == NULL)
    return;
  need = (acc->size)(w->K);
  if (w->state_size < need)
    rb_raise(rb_eArgError,
             "%s needs %zu bytes of accumulator state, workspace has %zu",
             name, need, w->state_size);
}

static VALUE rb_movstat_alloc(VALUE klass, VALUE kk)
{
  size_t k = rb_movstat_odd_window(kk);
  gsl_movstat_workspace *w = gsl_movstat_alloc(k);

  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_movstat_alloc failed");
  return TypedData_Wrap_Struct(klass, &gsl_movstat_workspace_data_type, w);
}

static VALUE rb_movstat_alloc2(VALUE klass, VALUE hh, VALUE jj)
{
  size_t h = rb_movstat_size_arg(hh, "h", 0);
  size_t j = rb_movstat_size_arg(jj, "j", 0);
  gsl_movstat_workspace *w;

  rb_movstat_check_span(h, j);
  w = gsl_movstat_alloc2(h, j);
  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_movstat_alloc2 failed");
  return TypedData_Wrap_Struct(klass, &gsl_movstat_workspace_data_type, w);
}

static VALUE rb_movstat_alloc_with_size(VALUE klass, VALUE bytes, VALUE hh, VALUE jj)
{
  size_t state = rb_movstat_size_arg(bytes, "accumulator state size", 0);
  size_t h = rb_movstat_size_arg(hh, "h", 0);
  size_t j = rb_movstat_size_arg(jj, "j", 0);
  gsl_movstat_workspace *w;

  rb_movstat_check_span(h, j);
  w = gsl_movstat_alloc_with_size(state, h, j);
  if (w == NULL)
    rb_raise(rb_eNoMemError, "gsl_movstat_alloc_with_size failed");
  return TypedData_Wrap_Struct(klass, &gsl_movstat_workspace_data_type, w);
}

static VALUE rb_movstat_size(VALUE obj)
{
  return SIZET2NUM(rb_movstat_workspace(obj)->K);
}

static VALUE rb_movstat_h(VALUE obj)
{
  return SIZET2NUM(rb_movstat_workspace(obj)->H);
}

static VALUE rb_movstat_j(VALUE obj)
{
  return SIZET2NUM(rb_movstat_workspace(obj)->J);
}

static VALUE rb_movstat_state_size(VALUE obj)
{
  return SIZET2NUM(rb_movstat_workspace(obj)->state_size);
}

static VALUE rb_movstat_inspect(VALUE obj)
{
  gsl_movstat_workspace *w = rb_movstat_workspace(obj);
  char buf[128];

  snprintf(buf, sizeof(buf), "#<GSL::MovStat H=%zu J=%zu K=%zu>", w->H, w->J, w->K);
  return rb_str_new2(buf);
}

typedef int (*rb_movstat_unary_fn)(const gsl_movstat_end_t, const gsl_vector *,
                                   gsl_vector *, gsl_movstat_workspace *);

static VALUE rb_movstat_unary(int argc, VALUE *argv, VALUE obj,
                              rb_movstat_unary_fn fn, const gsl_movstat_accum *acc,
                              const char *name)
{
  gsl_movstat_workspace *w;
  gsl_movstat_end_t end;
  gsl_vector *x;
  gsl_vector *y;
  VALUE xv;
  VALUE yv;
  int status;

  w = rb_movstat_bind(obj, &argc, argv);
  if (argc < 2 || argc > 3)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 2..3)", argc);

  end = rb_movstat_endtype(argv[0]);
  xv = argv[1];
  x = rb_movstat_vector(&xv);
  if (argc == 3) {
    yv = argv[2];
    y = rb_movstat_vector(&yv);
    rb_movstat_same_length(x, y, "output");
  } else {
    yv = rb_movstat_make_vector(x->size);
    y = rb_movstat_vector(&yv);
  }

  rb_movstat_require_state(w, acc, name);
  status = fn(end, x, y, w);
  rb_movstat_check(status, name);
  RB_GC_GUARD(xv);
  RB_GC_GUARD(yv);
  return yv;
}

#define MOVSTAT_UNARY(method, fn, acc)                                 \
  static VALUE rb_movstat_##method(int argc, VALUE *argv, VALUE obj)  \
  {                                                                    \
    return rb_movstat_unary(argc, argv, obj, fn, acc, #method);        \
  }

MOVSTAT_UNARY(mean, gsl_movstat_mean, gsl_movstat_accum_mean)
MOVSTAT_UNARY(variance, gsl_movstat_variance, gsl_movstat_accum_variance)
MOVSTAT_UNARY(sd, gsl_movstat_sd, gsl_movstat_accum_sd)
MOVSTAT_UNARY(median, gsl_movstat_median, gsl_movstat_accum_median)
MOVSTAT_UNARY(min, gsl_movstat_min, gsl_movstat_accum_min)
MOVSTAT_UNARY(max, gsl_movstat_max, gsl_movstat_accum_max)
MOVSTAT_UNARY(sum, gsl_movstat_sum, gsl_movstat_accum_sum)
MOVSTAT_UNARY(Sn, gsl_movstat_Sn, gsl_movstat_accum_Sn)
MOVSTAT_UNARY(Qn, gsl_movstat_Qn, gsl_movstat_accum_Qn)

static VALUE rb_movstat_two(int argc, VALUE *argv, VALUE obj,
                            int (*fn)(const gsl_movstat_end_t, const gsl_vector *,
                                      gsl_vector *, gsl_vector *, gsl_movstat_workspace *),
                            const gsl_movstat_accum *acc, const char *name,
                            const char *first_name, const char *second_name)
{
  gsl_movstat_workspace *w;
  gsl_movstat_end_t end;
  gsl_vector *x;
  gsl_vector *a;
  gsl_vector *b;
  VALUE xv, av, bv;
  int status;

  w = rb_movstat_bind(obj, &argc, argv);
  if (argc != 2 && argc != 4)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 2 or 4)", argc);

  end = rb_movstat_endtype(argv[0]);
  xv = argv[1];
  x = rb_movstat_vector(&xv);
  if (argc == 4) {
    av = argv[2];
    bv = argv[3];
    a = rb_movstat_vector(&av);
    b = rb_movstat_vector(&bv);
    rb_movstat_same_length(x, a, first_name);
    rb_movstat_same_length(x, b, second_name);
  } else {
    av = rb_movstat_make_vector(x->size);
    bv = rb_movstat_make_vector(x->size);
    a = rb_movstat_vector(&av);
    b = rb_movstat_vector(&bv);
  }
  if (a == b)
    rb_raise(rb_eArgError, "%s and %s must be different vectors", first_name, second_name);

  rb_movstat_require_state(w, acc, name);
  status = fn(end, x, a, b, w);
  rb_movstat_check(status, name);
  RB_GC_GUARD(xv);
  RB_GC_GUARD(av);
  RB_GC_GUARD(bv);
  return rb_assoc_new(av, bv);
}

static VALUE rb_movstat_minmax(int argc, VALUE *argv, VALUE obj)
{
  return rb_movstat_two(argc, argv, obj, gsl_movstat_minmax, gsl_movstat_accum_minmax,
                        "minmax", "minimum output", "maximum output");
}

static VALUE rb_movstat_mad(int argc, VALUE *argv, VALUE obj)
{
  return rb_movstat_two(argc, argv, obj, gsl_movstat_mad, gsl_movstat_accum_mad,
                        "mad", "median output", "mad output");
}

static VALUE rb_movstat_mad0(int argc, VALUE *argv, VALUE obj)
{
  return rb_movstat_two(argc, argv, obj, gsl_movstat_mad0, gsl_movstat_accum_mad,
                        "mad0", "median output", "mad output");
}

static VALUE rb_movstat_qqr(int argc, VALUE *argv, VALUE obj)
{
  gsl_movstat_workspace *w;
  gsl_movstat_end_t end;
  gsl_vector *x;
  gsl_vector *y;
  VALUE xv, yv;
  double q;
  int status;

  w = rb_movstat_bind(obj, &argc, argv);
  if (argc != 3 && argc != 4)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 3 or 4)", argc);

  end = rb_movstat_endtype(argv[0]);
  xv = argv[1];
  x = rb_movstat_vector(&xv);
  if (NIL_P(argv[2]))
    rb_raise(rb_eArgError, "q is nil");
  q = NUM2DBL(argv[2]);
  if (!(q >= 0.0 && q <= 0.5))
    rb_raise(rb_eArgError, "q must be between 0 and 0.5");

  if (argc == 4) {
    yv = argv[3];
    y = rb_movstat_vector(&yv);
    rb_movstat_same_length(x, y, "output");
  } else {
    yv = rb_movstat_make_vector(x->size);
    y = rb_movstat_vector(&yv);
  }

  rb_movstat_require_state(w, gsl_movstat_accum_qqr, "qqr");
  status = gsl_movstat_qqr(end, x, q, y, w);
  rb_movstat_check(status, "qqr");
  RB_GC_GUARD(xv);
  RB_GC_GUARD(yv);
  return yv;
}

static VALUE rb_movstat_fill_window(gsl_movstat_end_t end, gsl_vector *x,
                                    size_t idx, size_t h, size_t j)
{
  size_t k, n, i;
  double *buf;
  gsl_vector *out;
  VALUE result;

  if (x->size == 0)
    rb_raise(rb_eArgError, "cannot fill a window of an empty vector");
  if (idx >= x->size)
    rb_raise(rb_eArgError, "index %zu is outside the vector of length %zu", idx, x->size);

  rb_movstat_check_span(h, j);
  k = h + j + 1;
  buf = ALLOC_N(double, k);
  /* idx was checked, so GSL does not take its error path and buf is freed. */
  n = gsl_movstat_fill(end, x, idx, h, j, buf);
  if (n > k) {
    xfree(buf);
    rb_raise(rb_eRuntimeError, "moving window fill returned %zu samples for a window of %zu", n, k);
  }

  result = rb_movstat_make_vector(n);
  out = rb_movstat_vector(&result);
  for (i = 0; i < n; i++)
    gsl_vector_set(out, i, buf[i]);
  xfree(buf);
  return result;
}

static VALUE rb_movstat_fill(int argc, VALUE *argv, VALUE obj)
{
  gsl_movstat_end_t end;
  gsl_vector *x;
  VALUE xv;
  size_t idx, h, j;

  if (rb_obj_is_kind_of(obj, cMovStat)) {
    gsl_movstat_workspace *w;
    if (argc != 3)
      rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 3)", argc);
    w = rb_movstat_workspace(obj);
    h = w->H;
    j = w->J;
  } else {
    if (argc != 5)
      rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 5)", argc);
    h = rb_movstat_size_arg(argv[3], "h", 0);
    j = rb_movstat_size_arg(argv[4], "j", 0);
  }

  end = rb_movstat_endtype(argv[0]);
  xv = argv[1];
  x = rb_movstat_vector(&xv);
  idx = rb_movstat_size_arg(argv[2], "index", 0);
  {
    VALUE window = rb_movstat_fill_window(end, x, idx, h, j);
    RB_GC_GUARD(xv);
    return window;
  }
}

typedef struct {
  VALUE callable;
  int jump_state;
  const double *samples;
  size_t n;
  double result;
} rb_movstat_fn_ctx;

static VALUE rb_movstat_fn_invoke(VALUE arg)
{
  rb_movstat_fn_ctx *ctx = (rb_movstat_fn_ctx *)arg;
  VALUE window = rb_ary_new_capa(ctx->n);
  VALUE result;
  size_t i;

  /* GSL's ring buffer yields the newest sample first. Expose the window in
   * chronological order, matching gsl_movstat_fill. */
  for (i = 0; i < ctx->n; i++)
    rb_ary_push(window, DBL2NUM(ctx->samples[ctx->n - 1 - i]));

  result = rb_funcall(ctx->callable, id_call, 1, window);
  ctx->result = NUM2DBL(result);
  return Qnil;
}

static double rb_movstat_fn_eval(const size_t n, double x[], void *params)
{
  rb_movstat_fn_ctx *ctx = (rb_movstat_fn_ctx *)params;

  if (ctx->jump_state)
    return 0.0;

  ctx->samples = x;
  ctx->n = n;
  rb_protect(rb_movstat_fn_invoke, (VALUE)ctx, &ctx->jump_state);
  if (ctx->jump_state)
    return 0.0;
  return ctx->result;
}

static VALUE rb_movstat_apply(int argc, VALUE *argv, VALUE obj)
{
  gsl_movstat_workspace *w;
  gsl_movstat_end_t end;
  gsl_vector *x;
  gsl_vector *y;
  VALUE xv, yv, proc;
  rb_movstat_fn_ctx ctx;
  gsl_movstat_function fn;
  int status;

  w = rb_movstat_bind(obj, &argc, argv);
  proc = Qnil;
  yv = Qnil;

  if (rb_block_given_p()) {
    if (argc == 2) {
      /* end, x */
    } else if (argc == 3) {
      yv = argv[2];
    } else {
      rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 2 or 3)", argc);
    }
    proc = rb_block_proc();
  } else if (argc == 3) {
    proc = argv[2];
  } else if (argc == 4) {
    yv = argv[2];
    proc = argv[3];
  } else {
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 2..4)", argc);
  }

  if (NIL_P(proc))
    rb_raise(rb_eArgError, "moving-window function is nil");
  if (!rb_movstat_responds(proc, id_call))
    rb_raise(rb_eTypeError, "moving-window function must respond to call");

  end = rb_movstat_endtype(argv[0]);
  xv = argv[1];
  x = rb_movstat_vector(&xv);
  if (!NIL_P(yv)) {
    y = rb_movstat_vector(&yv);
    rb_movstat_same_length(x, y, "output");
  } else {
    yv = rb_movstat_make_vector(x->size);
    y = rb_movstat_vector(&yv);
  }

  ctx.callable = proc;
  ctx.jump_state = 0;
  ctx.samples = NULL;
  ctx.n = 0;
  ctx.result = 0.0;
  fn.function = rb_movstat_fn_eval;
  fn.params = &ctx;

  rb_movstat_require_state(w, gsl_movstat_accum_userfunc, "apply");
  status = gsl_movstat_apply(end, &fn, x, y, w);
  RB_GC_GUARD(xv);
  RB_GC_GUARD(yv);
  RB_GC_GUARD(proc);
  if (ctx.jump_state)
    rb_jump_tag(ctx.jump_state);
  rb_movstat_check(status, "apply");
  return yv;
}

typedef struct rb_movstat_accum_ctx_struct {
  struct rb_movstat_accum_ctx_struct *prev;
  VALUE accum;
  int jump_state;
  int has_init;
  int has_delete;
  size_t n_arg;
  double x_arg;
  double result0;
  double result1;
} rb_movstat_accum_ctx;

static __thread rb_movstat_accum_ctx *rb_movstat_accum_current;

static size_t rb_acc_size(const size_t n)
{
  (void)n;
  return 1;
}

static VALUE rb_acc_invoke_init(VALUE arg)
{
  rb_movstat_accum_ctx *ctx = (rb_movstat_accum_ctx *)arg;
  rb_funcall(ctx->accum, id_init, 1, SIZET2NUM(ctx->n_arg));
  return Qnil;
}

static VALUE rb_acc_invoke_insert(VALUE arg)
{
  rb_movstat_accum_ctx *ctx = (rb_movstat_accum_ctx *)arg;
  rb_funcall(ctx->accum, id_insert, 1, DBL2NUM(ctx->x_arg));
  return Qnil;
}

static VALUE rb_acc_invoke_delete(VALUE arg)
{
  rb_movstat_accum_ctx *ctx = (rb_movstat_accum_ctx *)arg;
  rb_funcall(ctx->accum, id_delete_oldest, 0);
  return Qnil;
}

static VALUE rb_acc_invoke_get(VALUE arg)
{
  rb_movstat_accum_ctx *ctx = (rb_movstat_accum_ctx *)arg;
  VALUE result = rb_funcall(ctx->accum, id_get, 0);

  if (RB_TYPE_P(result, T_ARRAY)) {
    if (RARRAY_LEN(result) < 1)
      rb_raise(rb_eArgError, "accumulator get returned an empty array");
    ctx->result0 = NUM2DBL(rb_ary_entry(result, 0));
    if (RARRAY_LEN(result) >= 2)
      ctx->result1 = NUM2DBL(rb_ary_entry(result, 1));
    else
      ctx->result1 = 0.0;
  } else {
    ctx->result0 = NUM2DBL(result);
    ctx->result1 = 0.0;
  }
  return Qnil;
}

static int rb_acc_init(const size_t n, void *vstate)
{
  rb_movstat_accum_ctx *ctx = rb_movstat_accum_current;
  (void)vstate;

  if (ctx == NULL || ctx->jump_state || !ctx->has_init)
    return GSL_SUCCESS;
  ctx->n_arg = n;
  rb_protect(rb_acc_invoke_init, (VALUE)ctx, &ctx->jump_state);
  return GSL_SUCCESS;
}

static int rb_acc_insert(const double x, void *vstate)
{
  rb_movstat_accum_ctx *ctx = rb_movstat_accum_current;
  (void)vstate;

  if (ctx == NULL || ctx->jump_state)
    return GSL_SUCCESS;
  ctx->x_arg = x;
  rb_protect(rb_acc_invoke_insert, (VALUE)ctx, &ctx->jump_state);
  return GSL_SUCCESS;
}

static int rb_acc_delete(void *vstate)
{
  rb_movstat_accum_ctx *ctx = rb_movstat_accum_current;
  (void)vstate;

  if (ctx == NULL || ctx->jump_state || !ctx->has_delete)
    return GSL_SUCCESS;
  rb_protect(rb_acc_invoke_delete, (VALUE)ctx, &ctx->jump_state);
  return GSL_SUCCESS;
}

static int rb_acc_get(void *params, double *result, const void *vstate)
{
  rb_movstat_accum_ctx *ctx = rb_movstat_accum_current;
  (void)params;
  (void)vstate;

  result[0] = 0.0;
  result[1] = 0.0;
  if (ctx == NULL || ctx->jump_state)
    return GSL_SUCCESS;

  rb_protect(rb_acc_invoke_get, (VALUE)ctx, &ctx->jump_state);
  if (!ctx->jump_state) {
    result[0] = ctx->result0;
    result[1] = ctx->result1;
  }
  return GSL_SUCCESS;
}

static const gsl_movstat_accum rb_movstat_ruby_accum = {
  rb_acc_size,
  rb_acc_init,
  rb_acc_insert,
  rb_acc_delete,
  rb_acc_get
};

static const gsl_movstat_accum rb_movstat_ruby_accum_no_delete = {
  rb_acc_size,
  rb_acc_init,
  rb_acc_insert,
  NULL,
  rb_acc_get
};

typedef struct {
  rb_movstat_accum_ctx *ctx;
  gsl_movstat_end_t end;
  const gsl_vector *x;
  const gsl_movstat_accum *acc;
  gsl_vector *y;
  gsl_vector *z;
  gsl_movstat_workspace *w;
  int status;
} rb_movstat_accum_apply;

static VALUE rb_movstat_accum_body(VALUE arg)
{
  rb_movstat_accum_apply *a = (rb_movstat_accum_apply *)arg;

  a->ctx->prev = rb_movstat_accum_current;
  rb_movstat_accum_current = a->ctx;
  a->status = gsl_movstat_apply_accum(a->end, a->x, a->acc, a->ctx, a->y, a->z, a->w);
  return Qnil;
}

static VALUE rb_movstat_accum_ensure(VALUE arg)
{
  rb_movstat_accum_apply *a = (rb_movstat_accum_apply *)arg;

  if (rb_movstat_accum_current == a->ctx)
    rb_movstat_accum_current = a->ctx->prev;
  return Qnil;
}

static VALUE rb_movstat_apply_accum(int argc, VALUE *argv, VALUE obj)
{
  gsl_movstat_workspace *w;
  rb_movstat_accum_ctx ctx;
  rb_movstat_accum_apply apply;
  gsl_vector *x, *y, *z;
  VALUE xv, yv, zv, accum;
  int with_z;

  w = rb_movstat_bind(obj, &argc, argv);
  if (argc < 3 || argc > 5)
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 3..5)", argc);

  accum = argv[2];
  if (NIL_P(accum))
    rb_raise(rb_eArgError, "accumulator is nil");
  if (!rb_movstat_responds(accum, id_insert) || !rb_movstat_responds(accum, id_get))
    rb_raise(rb_eTypeError, "accumulator must respond to insert and get");

  xv = argv[1];
  x = rb_movstat_vector(&xv);
  yv = Qnil;
  zv = Qnil;
  z = NULL;
  with_z = 0;

  if (argc >= 4) {
    yv = argv[3];
    y = rb_movstat_vector(&yv);
    rb_movstat_same_length(x, y, "output");
  } else {
    yv = rb_movstat_make_vector(x->size);
    y = rb_movstat_vector(&yv);
  }
  if (argc == 5) {
    zv = argv[4];
    z = rb_movstat_vector(&zv);
    rb_movstat_same_length(x, z, "second output");
    if (y == z)
      rb_raise(rb_eArgError, "output vectors must be different");
    with_z = 1;
  }

  ctx.prev = NULL;
  ctx.accum = accum;
  ctx.jump_state = 0;
  ctx.has_init = rb_movstat_responds(accum, id_init);
  ctx.has_delete = rb_movstat_responds(accum, id_delete_oldest);
  ctx.n_arg = 0;
  ctx.x_arg = 0.0;
  ctx.result0 = 0.0;
  ctx.result1 = 0.0;

  apply.ctx = &ctx;
  apply.end = rb_movstat_endtype(argv[0]);
  apply.x = x;
  apply.acc = ctx.has_delete ? &rb_movstat_ruby_accum : &rb_movstat_ruby_accum_no_delete;
  apply.y = y;
  apply.z = z;
  apply.w = w;
  apply.status = GSL_SUCCESS;

  rb_ensure(rb_movstat_accum_body, (VALUE)&apply, rb_movstat_accum_ensure, (VALUE)&apply);

  RB_GC_GUARD(xv);
  RB_GC_GUARD(yv);
  RB_GC_GUARD(zv);
  RB_GC_GUARD(accum);
  if (ctx.jump_state)
    rb_jump_tag(ctx.jump_state);
  rb_movstat_check(apply.status, "apply_accum");
  if (with_z)
    return rb_assoc_new(yv, zv);
  return yv;
}

void Init_gsl_movstat(VALUE module)
{
  id_call = rb_intern("call");
  id_init = rb_intern("init");
  id_insert = rb_intern("insert");
  id_delete_oldest = rb_intern("delete_oldest");
  id_get = rb_intern("get");
  id_respond_to = rb_intern("respond_to?");
  id_lt = rb_intern("<");

  cMovStat = rb_define_class_under(module, "MovStat", cGSL_Object);

  rb_define_const(cMovStat, "END_PADZERO", INT2FIX(GSL_MOVSTAT_END_PADZERO));
  rb_define_const(cMovStat, "END_PADVALUE", INT2FIX(GSL_MOVSTAT_END_PADVALUE));
  rb_define_const(cMovStat, "END_TRUNCATE", INT2FIX(GSL_MOVSTAT_END_TRUNCATE));

  rb_define_singleton_method(cMovStat, "alloc", rb_movstat_alloc, 1);
  rb_define_singleton_method(cMovStat, "alloc2", rb_movstat_alloc2, 2);
  rb_define_singleton_method(cMovStat, "alloc_with_size", rb_movstat_alloc_with_size, 3);

  rb_define_method(cMovStat, "size", rb_movstat_size, 0);
  rb_define_method(cMovStat, "h", rb_movstat_h, 0);
  rb_define_method(cMovStat, "j", rb_movstat_j, 0);
  rb_define_method(cMovStat, "state_size", rb_movstat_state_size, 0);
  rb_define_method(cMovStat, "inspect", rb_movstat_inspect, 0);

  rb_define_method(cMovStat, "mean", rb_movstat_mean, -1);
  rb_define_singleton_method(cMovStat, "mean", rb_movstat_mean, -1);
  rb_define_method(cMovStat, "variance", rb_movstat_variance, -1);
  rb_define_singleton_method(cMovStat, "variance", rb_movstat_variance, -1);
  rb_define_method(cMovStat, "sd", rb_movstat_sd, -1);
  rb_define_singleton_method(cMovStat, "sd", rb_movstat_sd, -1);
  rb_define_method(cMovStat, "median", rb_movstat_median, -1);
  rb_define_singleton_method(cMovStat, "median", rb_movstat_median, -1);
  rb_define_method(cMovStat, "min", rb_movstat_min, -1);
  rb_define_singleton_method(cMovStat, "min", rb_movstat_min, -1);
  rb_define_method(cMovStat, "max", rb_movstat_max, -1);
  rb_define_singleton_method(cMovStat, "max", rb_movstat_max, -1);
  rb_define_method(cMovStat, "minmax", rb_movstat_minmax, -1);
  rb_define_singleton_method(cMovStat, "minmax", rb_movstat_minmax, -1);
  rb_define_method(cMovStat, "sum", rb_movstat_sum, -1);
  rb_define_singleton_method(cMovStat, "sum", rb_movstat_sum, -1);
  rb_define_method(cMovStat, "mad", rb_movstat_mad, -1);
  rb_define_singleton_method(cMovStat, "mad", rb_movstat_mad, -1);
  rb_define_method(cMovStat, "mad0", rb_movstat_mad0, -1);
  rb_define_singleton_method(cMovStat, "mad0", rb_movstat_mad0, -1);
  rb_define_method(cMovStat, "qqr", rb_movstat_qqr, -1);
  rb_define_singleton_method(cMovStat, "qqr", rb_movstat_qqr, -1);
  rb_define_method(cMovStat, "Sn", rb_movstat_Sn, -1);
  rb_define_singleton_method(cMovStat, "Sn", rb_movstat_Sn, -1);
  rb_define_method(cMovStat, "Qn", rb_movstat_Qn, -1);
  rb_define_singleton_method(cMovStat, "Qn", rb_movstat_Qn, -1);
  rb_define_method(cMovStat, "fill", rb_movstat_fill, -1);
  rb_define_singleton_method(cMovStat, "fill", rb_movstat_fill, -1);
  rb_define_method(cMovStat, "apply", rb_movstat_apply, -1);
  rb_define_singleton_method(cMovStat, "apply", rb_movstat_apply, -1);
  rb_define_method(cMovStat, "apply_accum", rb_movstat_apply_accum, -1);
  rb_define_singleton_method(cMovStat, "apply_accum", rb_movstat_apply_accum, -1);
}

#endif /* GSL_2_5_LATER */
