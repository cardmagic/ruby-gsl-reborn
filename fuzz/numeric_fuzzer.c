/*
 * Fuzz numeric entry points whose sizes, indices, and strides come from
 * caller data: vector and matrix allocation, element access, subvector
 * views, arithmetic, SVD, histogram increments, and polynomial eval.
 */

#include "gsl_embed.h"

#include <stdint.h>

enum { MAX_DIM = 8 };

static VALUE cVector;
static VALUE cMatrix;
static VALUE cHistogram;
static VALUE cPoly;

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  gsl_fuzz_ruby_init(argc, argv);
  cVector = gsl_fuzz_class("GSL::Vector");
  cMatrix = gsl_fuzz_class("GSL::Matrix");
  cHistogram = gsl_fuzz_class("GSL::Histogram");
  cPoly = gsl_fuzz_class("GSL::Poly");
  return 0;
}

static VALUE build_vector(size_t n, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE vec;
  VALUE argv[1];
  size_t i;

  argv[0] = SIZET2NUM(n);
  vec = gsl_fuzz_call(cVector, rb_intern("alloc"), 1, argv);
  if (NIL_P(vec)) {
    return Qnil;
  }
  for (i = 0; i < n; i++) {
    VALUE set_argv[2];
    set_argv[0] = SIZET2NUM(i);
    set_argv[1] = rb_float_new(gsl_fuzz_double(data, size, offset));
    (void)gsl_fuzz_call(vec, rb_intern("[]="), 2, set_argv);
  }
  return vec;
}

static VALUE build_matrix(size_t rows, size_t cols, const uint8_t *data, size_t size,
                          size_t *offset)
{
  VALUE matrix;
  VALUE argv[2];
  size_t i;
  size_t j;

  argv[0] = SIZET2NUM(rows);
  argv[1] = SIZET2NUM(cols);
  matrix = gsl_fuzz_call(cMatrix, rb_intern("alloc"), 2, argv);
  if (NIL_P(matrix)) {
    return Qnil;
  }
  for (i = 0; i < rows; i++) {
    for (j = 0; j < cols; j++) {
      VALUE set_argv[3];
      set_argv[0] = SIZET2NUM(i);
      set_argv[1] = SIZET2NUM(j);
      set_argv[2] = rb_float_new(gsl_fuzz_double(data, size, offset));
      (void)gsl_fuzz_call(matrix, rb_intern("[]="), 3, set_argv);
    }
  }
  return matrix;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  size_t offset = 0;
  size_t n;
  size_t rows;
  size_t cols;
  VALUE vec;
  VALUE other;
  VALUE matrix;
  VALUE view;
  VALUE hist;
  VALUE argv[4];
  long idx;

  if (!gsl_fuzz_ruby_ready() || size < 3) {
    return 0;
  }

  n = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  rows = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  cols = gsl_fuzz_dim(data, size, &offset, MAX_DIM);

  vec = build_vector(n, data, size, &offset);
  if (!NIL_P(vec)) {
    idx = gsl_fuzz_index(data, size, &offset);
    argv[0] = LONG2NUM(idx);
    (void)gsl_fuzz_call(vec, rb_intern("[]"), 1, argv);

    argv[0] = LONG2NUM(gsl_fuzz_index(data, size, &offset));
    argv[1] = LONG2NUM((long)(gsl_fuzz_u8(data, size, &offset) % 5) - 2);
    argv[2] = LONG2NUM(gsl_fuzz_index(data, size, &offset));
    view = gsl_fuzz_call(vec, rb_intern("subvector"), 3, argv);
    if (!NIL_P(view)) {
      (void)gsl_fuzz_call(view, rb_intern("sum"), 0, NULL);
    }

    argv[0] = LONG2NUM(gsl_fuzz_index(data, size, &offset));
    argv[1] = LONG2NUM((long)(gsl_fuzz_u8(data, size, &offset) % 7) - 3);
    (void)gsl_fuzz_call(vec, rb_intern("subvector_with_stride"), 2, argv);

    (void)gsl_fuzz_call(vec, rb_intern("sum"), 0, NULL);
    (void)gsl_fuzz_call(vec, rb_intern("normalize"), 0, NULL);

    other = build_vector(n, data, size, &offset);
    if (!NIL_P(other)) {
      (void)gsl_fuzz_call(vec, rb_intern("+"), 1, &other);
      (void)gsl_fuzz_call(vec, rb_intern("*"), 1, &other);
    }

    if (!NIL_P(cPoly) && n > 0) {
      VALUE poly_argv[1];
      VALUE poly;
      size_t i;
      poly_argv[0] = SIZET2NUM(n);
      poly = gsl_fuzz_call(cPoly, rb_intern("alloc"), 1, poly_argv);
      if (!NIL_P(poly)) {
        for (i = 0; i < n; i++) {
          VALUE set_argv[2];
          set_argv[0] = SIZET2NUM(i);
          set_argv[1] = gsl_fuzz_call(vec, rb_intern("[]"), 1, set_argv);
          if (!NIL_P(set_argv[1])) {
            (void)gsl_fuzz_call(poly, rb_intern("[]="), 2, set_argv);
          }
        }
        argv[0] = rb_float_new(gsl_fuzz_double(data, size, &offset));
        (void)gsl_fuzz_call(poly, rb_intern("eval"), 1, argv);
      }
    }
  }

  matrix = build_matrix(rows, cols, data, size, &offset);
  if (!NIL_P(matrix)) {
    argv[0] = LONG2NUM(gsl_fuzz_index(data, size, &offset));
    argv[1] = LONG2NUM(gsl_fuzz_index(data, size, &offset));
    (void)gsl_fuzz_call(matrix, rb_intern("[]"), 2, argv);

    argv[0] = LONG2NUM(gsl_fuzz_index(data, size, &offset));
    (void)gsl_fuzz_call(matrix, rb_intern("row"), 1, argv);
    (void)gsl_fuzz_call(matrix, rb_intern("column"), 1, argv);

    (void)gsl_fuzz_call(matrix, rb_intern("transpose"), 0, NULL);
    if (!NIL_P(vec) && cols == n) {
      (void)gsl_fuzz_call(matrix, rb_intern("*"), 1, &vec);
    }
    if (rows > 0 && cols > 0) {
      (void)gsl_fuzz_call(matrix, rb_intern("SV_decomp"), 0, NULL);
    }
  }

  if (!NIL_P(cHistogram)) {
    size_t bins = n == 0 ? 1 : n;
    argv[0] = SIZET2NUM(bins);
    argv[1] = rb_float_new(0.0);
    argv[2] = rb_float_new(1.0);
    hist = gsl_fuzz_call(cHistogram, rb_intern("alloc"), 3, argv);
    if (!NIL_P(hist)) {
      argv[0] = rb_float_new(gsl_fuzz_double(data, size, &offset));
      (void)gsl_fuzz_call(hist, rb_intern("increment"), 1, argv);
      argv[0] = LONG2NUM(gsl_fuzz_index(data, size, &offset));
      (void)gsl_fuzz_call(hist, rb_intern("get"), 1, argv);
    }
  }

  gsl_fuzz_reset();
  return 0;
}
