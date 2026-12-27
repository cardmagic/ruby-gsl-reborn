/*
 * Fuzz file and buffer parsers in the gsl_native C extension.
 *
 * Input bytes are written to a temporary file, then the harness calls
 * Vector.filescan, vector/matrix/block/histogram fscanf and fread, and
 * Histogram.alloc on that path. Those methods open the file in C and
 * parse it with sscanf, fscanf, or fread.
 */

#include "gsl_embed.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { GSL_FUZZ_MAX_INPUT = 4096, MAX_BINS = 32 };

static VALUE cVector;
static VALUE cVectorInt;
static VALUE cMatrix;
static VALUE cBlock;
static VALUE cHistogram;
static VALUE cHistogram2d;
static VALUE cHistogram3d;

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  gsl_fuzz_ruby_init(argc, argv);
  cVector = gsl_fuzz_class("GSL::Vector");
  cVectorInt = gsl_fuzz_class("GSL::Vector::Int");
  cMatrix = gsl_fuzz_class("GSL::Matrix");
  cBlock = gsl_fuzz_class("GSL::Block");
  cHistogram = gsl_fuzz_class("GSL::Histogram");
  cHistogram2d = gsl_fuzz_class("GSL::Histogram2d");
  cHistogram3d = gsl_fuzz_class("GSL::Histogram3d");
  /* Keep parse failures on the return path so the C methods fclose. */
  {
    VALUE mgsl = gsl_fuzz_class("GSL");
    if (!NIL_P(mgsl)) {
      (void)gsl_fuzz_call(mgsl, rb_intern("set_error_handler_off"), 0, NULL);
    }
  }
  return 0;
}

static VALUE path_value(const char *path)
{
  return gsl_fuzz_keep(rb_str_new_cstr(path));
}

static void fuzz_filescan(VALUE klass, VALUE path)
{
  VALUE cols;
  long i;
  long n;

  if (NIL_P(klass)) {
    return;
  }
  cols = gsl_fuzz_call(klass, rb_intern("filescan"), 1, &path);
  if (NIL_P(cols) || TYPE(cols) != T_ARRAY) {
    return;
  }
  n = RARRAY_LEN(cols);
  if (n > 8) {
    n = 8;
  }
  for (i = 0; i < n; i++) {
    VALUE col = rb_ary_entry(cols, i);
    (void)gsl_fuzz_call(col, rb_intern("sum"), 0, NULL);
  }
}

static void fuzz_io_object(VALUE klass, int argc_alloc, const VALUE *alloc_argv,
                           VALUE path, int do_fscanf, int do_fread, int do_fread2)
{
  VALUE obj;

  if (NIL_P(klass)) {
    return;
  }
  obj = gsl_fuzz_call(klass, rb_intern("alloc"), argc_alloc, alloc_argv);
  if (NIL_P(obj)) {
    return;
  }
  if (do_fscanf) {
    (void)gsl_fuzz_call(obj, rb_intern("fscanf"), 1, &path);
  }
  if (do_fread) {
    (void)gsl_fuzz_call(obj, rb_intern("fread"), 1, &path);
  }
  if (do_fread2) {
    (void)gsl_fuzz_call(obj, rb_intern("fread2"), 1, &path);
  }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  char path[64];
  VALUE rpath;
  size_t offset = 0;
  size_t n;
  size_t rows;
  size_t cols;
  size_t bins;
  VALUE argv[6];

  if (!gsl_fuzz_ruby_ready() || size == 0) {
    return 0;
  }
  if (size > GSL_FUZZ_MAX_INPUT) {
    size = GSL_FUZZ_MAX_INPUT;
  }
  if (gsl_fuzz_write_temp(data, size, path, sizeof(path)) != 0) {
    return 0;
  }
  rpath = path_value(path);

  fuzz_filescan(cVector, rpath);
  fuzz_filescan(cVectorInt, rpath);

  n = gsl_fuzz_dim(data, size, &offset, 16);
  if (n == 0) {
    n = 1;
  }
  argv[0] = SIZET2NUM(n);
  fuzz_io_object(cVector, 1, argv, rpath, 1, 1, 0);
  fuzz_io_object(cVectorInt, 1, argv, rpath, 1, 1, 0);
  fuzz_io_object(cBlock, 1, argv, rpath, 1, 1, 0);

  rows = gsl_fuzz_dim(data, size, &offset, 8);
  cols = gsl_fuzz_dim(data, size, &offset, 8);
  if (rows == 0) {
    rows = 1;
  }
  if (cols == 0) {
    cols = 1;
  }
  argv[0] = SIZET2NUM(rows);
  argv[1] = SIZET2NUM(cols);
  fuzz_io_object(cMatrix, 2, argv, rpath, 1, 1, 0);

  (void)gsl_fuzz_call(cHistogram, rb_intern("alloc"), 1, &rpath);

  bins = gsl_fuzz_dim(data, size, &offset, MAX_BINS);
  if (bins == 0) {
    bins = 1;
  }
  argv[0] = SIZET2NUM(bins);
  argv[1] = rb_float_new(0.0);
  argv[2] = rb_float_new(1.0);
  fuzz_io_object(cHistogram, 3, argv, rpath, 1, 1, 1);

  argv[0] = SIZET2NUM(bins > 8 ? 8 : bins);
  argv[1] = SIZET2NUM(bins > 8 ? 8 : bins);
  fuzz_io_object(cHistogram2d, 2, argv, rpath, 1, 1, 1);

  argv[0] = INT2FIX(4);
  argv[1] = INT2FIX(4);
  argv[2] = INT2FIX(4);
  fuzz_io_object(cHistogram3d, 3, argv, rpath, 0, 1, 0);

  gsl_fuzz_unlink(path);
  gsl_fuzz_reset();
  return 0;
}
