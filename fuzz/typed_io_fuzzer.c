/*
 * Fuzz the sparse and typed dense file I/O paths in the gsl_native C
 * extension that the io_fuzzer target does not reach: SpMatrix
 * fscanf/fread/fprintf/fwrite on COO, CCS and CRS storage, plus fscanf
 * and fread on Matrix::Int, Matrix::Complex, Vector::Complex,
 * Block::Int and Block::Byte.
 *
 * The input bytes are written to a temporary file. The first four bytes
 * pick the matrix shapes and the number of entries; the same file is
 * passed to the Ruby methods that open and parse it.
 */

#include "gsl_embed.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { GSL_FUZZ_MAX_INPUT = 4096, MAX_DIM = 8, MAX_N = 16, MAX_ENTRIES = 8 };

static VALUE cSpMatrix;
static VALUE cMatrixInt;
static VALUE cMatrixComplex;
static VALUE cVectorComplex;
static VALUE cBlockInt;
static VALUE cBlockByte;

static VALUE storageCoo = Qnil;
static VALUE storageCsc = Qnil;
static VALUE storageCsr = Qnil;

static VALUE path_value(const char *path)
{
  return gsl_fuzz_keep(rb_str_new_cstr(path));
}

static VALUE class_const(VALUE klass, const char *name)
{
  VALUE sym = ID2SYM(rb_intern(name));

  return gsl_fuzz_call(klass, rb_intern("const_get"), 1, &sym);
}

/* Make an empty scratch file whose name gsl_fuzz_reset() recognizes. */
static int make_output_path(char *path, size_t path_len)
{
  int fd;

  if (path_len < sizeof("/tmp/gsl_fuzz_wXXXXXX")) {
    return -1;
  }
  snprintf(path, path_len, "/tmp/gsl_fuzz_wXXXXXX");
  fd = mkstemp(path);
  if (fd < 0) {
    return -1;
  }
  close(fd);
  return 0;
}

static void fuzz_sp_write(VALUE matrix, VALUE bin_path, VALUE txt_path)
{
  VALUE argv[2];
  VALUE fmt;

  (void)gsl_fuzz_call(matrix, rb_intern("fwrite"), 1, &bin_path);
  fmt = gsl_fuzz_keep(rb_str_new_cstr("%g"));
  argv[0] = txt_path;
  argv[1] = fmt;
  (void)gsl_fuzz_call(matrix, rb_intern("fprintf"), 2, argv);
}

static void fuzz_sp_read_back(VALUE bin_path, VALUE txt_path, const VALUE *args)
{
  VALUE obj;

  obj = gsl_fuzz_call(cSpMatrix, rb_intern("alloc_nzmax"), 4, args);
  if (!NIL_P(obj)) {
    (void)gsl_fuzz_call(obj, rb_intern("fread"), 1, &bin_path);
  }
  (void)gsl_fuzz_call(cSpMatrix, rb_intern("fscanf"), 1, &txt_path);
}

static void fuzz_sparse(VALUE path, const uint8_t *data, size_t size,
                        size_t *offset, size_t rows, size_t cols,
                        size_t entries)
{
  VALUE raw_args[2];
  VALUE read_args[4];
  VALUE cell_count;
  VALUE build;
  VALUE comp;
  VALUE pair[2];
  char bin_path[64] = {0};
  char txt_path[64] = {0};
  char cbin_path[64] = {0};
  char ctxt_path[64] = {0};
  size_t i;

  if (NIL_P(cSpMatrix) || NIL_P(storageCoo)) {
    return;
  }

  /* fscanf the raw input as sparse matrix text. */
  comp = gsl_fuzz_call(cSpMatrix, rb_intern("fscanf"), 1, &path);
  if (!NIL_P(comp)) {
    (void)gsl_fuzz_call(comp, rb_intern("nnz"), 0, NULL);
  }

  cell_count = SIZET2NUM(rows * cols);

  /* fread the raw input into fresh COO, CCS and CRS matrices. */
  raw_args[0] = SIZET2NUM(rows);
  raw_args[1] = SIZET2NUM(cols);
  comp = gsl_fuzz_call(cSpMatrix, rb_intern("alloc"), 2, raw_args);
  if (!NIL_P(comp)) {
    (void)gsl_fuzz_call(comp, rb_intern("fread"), 1, &path);
  }
  read_args[0] = raw_args[0];
  read_args[1] = raw_args[1];
  read_args[2] = cell_count;
  read_args[3] = storageCsc;
  if (!NIL_P(storageCsc)) {
    comp = gsl_fuzz_call(cSpMatrix, rb_intern("alloc_nzmax"), 4, read_args);
    if (!NIL_P(comp)) {
      (void)gsl_fuzz_call(comp, rb_intern("fread"), 1, &path);
    }
  }
  read_args[3] = storageCsr;
  if (!NIL_P(storageCsr)) {
    comp = gsl_fuzz_call(cSpMatrix, rb_intern("alloc_nzmax"), 4, read_args);
    if (!NIL_P(comp)) {
      (void)gsl_fuzz_call(comp, rb_intern("fread"), 1, &path);
    }
  }

  /* Build a COO matrix, write it in text and binary, and read both back. */
  read_args[2] = SIZET2NUM(entries);
  read_args[3] = storageCoo;
  build = gsl_fuzz_call(cSpMatrix, rb_intern("alloc_nzmax"), 4, read_args);
  if (NIL_P(build)) {
    return;
  }
  for (i = 0; i < entries; i++) {
    VALUE set_argv[3];
    long r = (long)(gsl_fuzz_u8(data, size, offset) % rows);
    long c = (long)(gsl_fuzz_u8(data, size, offset) % cols);

    set_argv[0] = LONG2NUM(r);
    set_argv[1] = LONG2NUM(c);
    set_argv[2] = rb_float_new(gsl_fuzz_double(data, size, offset));
    (void)gsl_fuzz_call(build, rb_intern("set"), 3, set_argv);
  }

  if (make_output_path(bin_path, sizeof(bin_path)) == 0 &&
      make_output_path(txt_path, sizeof(txt_path)) == 0) {
    pair[0] = path_value(bin_path);
    pair[1] = path_value(txt_path);
    fuzz_sp_write(build, pair[0], pair[1]);
    read_args[2] = cell_count;
    read_args[3] = storageCoo;
    fuzz_sp_read_back(pair[0], pair[1], read_args);
  }
  gsl_fuzz_unlink(bin_path);
  gsl_fuzz_unlink(txt_path);

  /* Compress to CCS, then write and read back binary and text. */
  if (!NIL_P(storageCsc)) {
    comp = gsl_fuzz_call(build, rb_intern("ccs"), 0, NULL);
    if (!NIL_P(comp) &&
        make_output_path(cbin_path, sizeof(cbin_path)) == 0 &&
        make_output_path(ctxt_path, sizeof(ctxt_path)) == 0) {
      pair[0] = path_value(cbin_path);
      pair[1] = path_value(ctxt_path);
      fuzz_sp_write(comp, pair[0], pair[1]);
      read_args[2] = cell_count;
      read_args[3] = storageCsc;
      fuzz_sp_read_back(pair[0], pair[1], read_args);
    }
    gsl_fuzz_unlink(cbin_path);
    gsl_fuzz_unlink(ctxt_path);
  }

  /* Compress to CRS and do the same. */
  if (!NIL_P(storageCsr)) {
    comp = gsl_fuzz_call(build, rb_intern("crs"), 0, NULL);
    if (!NIL_P(comp) &&
        make_output_path(cbin_path, sizeof(cbin_path)) == 0 &&
        make_output_path(ctxt_path, sizeof(ctxt_path)) == 0) {
      pair[0] = path_value(cbin_path);
      pair[1] = path_value(ctxt_path);
      fuzz_sp_write(comp, pair[0], pair[1]);
      read_args[2] = cell_count;
      read_args[3] = storageCsr;
      fuzz_sp_read_back(pair[0], pair[1], read_args);
    }
    gsl_fuzz_unlink(cbin_path);
    gsl_fuzz_unlink(ctxt_path);
  }
}

static void fuzz_dense_class(VALUE klass, ID alloc_mid, int argc,
                             const VALUE *alloc_argv, VALUE path)
{
  VALUE obj;

  if (NIL_P(klass)) {
    return;
  }
  obj = gsl_fuzz_call(klass, alloc_mid, argc, alloc_argv);
  if (NIL_P(obj)) {
    return;
  }
  (void)gsl_fuzz_call(obj, rb_intern("fscanf"), 1, &path);
  (void)gsl_fuzz_call(obj, rb_intern("fread"), 1, &path);
}

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  VALUE mgsl;

  gsl_fuzz_ruby_init(argc, argv);
  cSpMatrix = gsl_fuzz_class("GSL::SpMatrix");
  cMatrixInt = gsl_fuzz_class("GSL::Matrix::Int");
  cMatrixComplex = gsl_fuzz_class("GSL::Matrix::Complex");
  cVectorComplex = gsl_fuzz_class("GSL::Vector::Complex");
  cBlockInt = gsl_fuzz_class("GSL::Block::Int");
  cBlockByte = gsl_fuzz_class("GSL::Block::Byte");

  /* The SpMatrix file I/O methods need GSL 2.2 or newer. */
  if (!NIL_P(cSpMatrix) && rb_respond_to(cSpMatrix, rb_intern("fscanf"))) {
    storageCoo = class_const(cSpMatrix, "COO");
    storageCsc = class_const(cSpMatrix, "CSC");
    storageCsr = class_const(cSpMatrix, "CSR");
  }

  /* Keep GSL parse errors on the return path so the C methods close. */
  mgsl = gsl_fuzz_class("GSL");
  if (!NIL_P(mgsl)) {
    (void)gsl_fuzz_call(mgsl, rb_intern("set_error_handler_off"), 0, NULL);
  }
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  char in_path[64] = {0};
  size_t offset = 0;
  size_t rows;
  size_t cols;
  size_t n;
  size_t entries;
  VALUE argv[2];
  VALUE path;

  if (size > GSL_FUZZ_MAX_INPUT) {
    size = GSL_FUZZ_MAX_INPUT;
  }
  if (!gsl_fuzz_ruby_ready() || size < 4) {
    return 0;
  }

  rows = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  cols = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  n = gsl_fuzz_dim(data, size, &offset, MAX_N);
  entries = gsl_fuzz_dim(data, size, &offset, MAX_ENTRIES) + 1;
  if (rows == 0) {
    rows = 1;
  }
  if (cols == 0) {
    cols = 1;
  }
  if (n == 0) {
    n = 1;
  }

  if (gsl_fuzz_write_temp(data, size, in_path, sizeof(in_path)) != 0) {
    return 0;
  }
  path = path_value(in_path);

  fuzz_sparse(path, data, size, &offset, rows, cols, entries);

  argv[0] = SIZET2NUM(rows);
  argv[1] = SIZET2NUM(cols);
  fuzz_dense_class(cMatrixInt, rb_intern("alloc"), 2, argv, path);
  fuzz_dense_class(cMatrixComplex, rb_intern("alloc"), 2, argv, path);

  argv[0] = SIZET2NUM(n);
  fuzz_dense_class(cVectorComplex, rb_intern("calloc"), 1, argv, path);
  fuzz_dense_class(cBlockInt, rb_intern("alloc"), 1, argv, path);
  fuzz_dense_class(cBlockByte, rb_intern("alloc"), 1, argv, path);

  gsl_fuzz_unlink(in_path);
  gsl_fuzz_reset();
  return 0;
}