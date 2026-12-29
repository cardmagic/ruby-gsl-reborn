/*
  common.c
  Ruby/GSL: Ruby extension library for GSL (GNU Scientific Library)
    (C) Copyright 2001-2006 by Yoshiki Tsunesada

  Ruby/GSL is free software: you can redistribute it and/or modify it
  under the terms of the GNU General Public License.
  This library is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY.
*/

#include "include/rb_gsl_array.h"
#include "include/rb_gsl_histogram.h"
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <gsl/gsl_errno.h>

/* Views (subvector, row, col, diagonal, submatrix, real/imag, histogram
   range/bin, solver state, ...) borrow their data from another object. The
   parent is stored in a hidden instance variable, which the GC marks, so
   the parent's memory is not freed while the view can still reach it. */
VALUE
rb_gsl_keep_parent(VALUE view, VALUE parent)
{
  static ID id_parent = 0;

  if (!id_parent) id_parent = rb_intern("__gsl_parent__");
  rb_ivar_set(view, id_parent, parent);
  return view;
}

size_t
rb_gsl_size_from_value(VALUE n)
{
  long v;

  v = NUM2LONG(n);
  if (v < 0)
    rb_raise(rb_eRangeError, "size must be non-negative");
  if (v > INT_MAX)
    rb_raise(rb_eRangeError, "size %ld is too large", v);
  return (size_t)v;
}

size_t
rb_gsl_check_index(VALUE idx, size_t length)
{
  long i;
  unsigned long mag;

  /* NUM2LONG calls to_int once. Later bounds checks use this value. */
  i = NUM2LONG(idx);
  if (i < 0) {
    if (i == LONG_MIN)
      mag = (unsigned long)LONG_MAX + 1UL;
    else
      mag = (unsigned long)(-i);
    if (mag > length || (length - mag) > (size_t)LONG_MAX)
      rb_raise(rb_eRangeError, "index %ld outside length %lu",
               i, (unsigned long)length);
    i = (long)(length - mag);
  }
  if (i < 0 || (unsigned long)i >= length)
    rb_raise(rb_eRangeError, "index %ld outside length %lu",
             i, (unsigned long)length);
  return (size_t)i;
}

/* Report a bad subvector the way GSL's own range checks do (GSL::ERROR::EINVAL
   through the installed handler). If the handler is off, raise RangeError. */
static void
rb_gsl_strided_range_error(const char *msg)
{
  gsl_error(msg, __FILE__, __LINE__, GSL_EINVAL);
  rb_raise(rb_eRangeError, "%s", msg);
}

void
rb_gsl_check_strided_range(size_t length, size_t offset, size_t stride, size_t n)
{
  char msg[160];
  size_t mag, room;
  int negative;

  /* GSL itself reports a zero length or zero stride. */
  if (n == 0 || stride == 0)
    return;
  if (offset >= length) {
    snprintf(msg, sizeof(msg), "offset %lu outside length %lu",
             (unsigned long)offset, (unsigned long)length);
    rb_gsl_strided_range_error(msg);
  }
  /* A negative stride is stored as its two's complement in a size_t. */
  negative = stride > SIZE_MAX / 2;
  mag = negative ? (size_t)0 - stride : stride;
  room = negative ? offset : length - 1 - offset;
  if (n - 1 > room / mag) {
    snprintf(msg, sizeof(msg),
             "%lu elements from offset %lu with stride %s%lu reach outside length %lu",
             (unsigned long)n, (unsigned long)offset, negative ? "-" : "",
             (unsigned long)mag, (unsigned long)length);
    rb_gsl_strided_range_error(msg);
  }
}

size_t
rb_gsl_mul_size(size_t a, size_t b)
{
  if (a != 0 && b > SIZE_MAX / a)
    rb_raise(rb_eRangeError, "dimension product is too large");
  return a * b;
}

FILE* rb_gsl_open_writefile(VALUE io, int *flag)
{
  rb_io_t *fptr = NULL;
  FILE *fp = NULL;
  char *name;
  switch (TYPE(io)) {
  case T_STRING:
    name = RSTRING_PTR(io);
    fp = fopen(name, "w");
    *flag = 1;
    break;
  case T_FILE:
    GetOpenFile(io, fptr);
    rb_io_check_writable(fptr);
    fp = rb_io_stdio_file(fptr);
    *flag = 0;
    break;
  default:
    rb_raise(rb_eTypeError, "argv 1 String or File expected");
    break;
  }
  //  if (fp == NULL) rb_raise(rb_eIOError, "Cannot open file %s.", name);
  if (fp == NULL) rb_raise(rb_eIOError, "Cannot open file.");
  return fp;
}

FILE* rb_gsl_open_readfile(VALUE io, int *flag)
{
  rb_io_t *fptr = NULL;
  FILE *fp = NULL;
  char *name;
  switch (TYPE(io)) {
  case T_STRING:
    name = RSTRING_PTR(io);
    fp = fopen(name, "r");
    *flag = 1;
    break;
  case T_FILE:
    GetOpenFile(io, fptr);
    rb_io_check_readable(fptr);
    fp = rb_io_stdio_file(fptr);
    *flag = 0;
    break;
  default:
    rb_raise(rb_eTypeError, "argv 1 String or File expected");
    break;
  }
  //  if (fp == NULL) rb_raise(rb_eIOError, "Cannot open file %s.", name);
  if (fp == NULL) rb_raise(rb_eIOError, "Cannot open file");
  return fp;
}

/* rb_ensure ensure function for the Vector/Matrix/Block/Histogram file I/O
   family. The GSL error handler raises from inside the GSL I/O call, so the
   FILE* returned by rb_gsl_open_readfile/writefile must be closed on every
   exit path, not by code after the call. fp is closed only when this code
   opened it (owned == 1); a Ruby File object's stdio stream stays open. */
VALUE rb_gsl_io_close(VALUE ctx)
{
  rb_gsl_io_ctx *c = (rb_gsl_io_ctx *) ctx;
  if (c->fp != NULL && c->owned == 1) {
    fclose(c->fp);
    c->fp = NULL;
  }
  return Qnil;
}

VALUE rb_gsl_obj_read_only(int argc, VALUE *argv, VALUE obj)
{
  rb_raise(rb_eRuntimeError, "Read only object.");
}

int str_tail_grep(const char *s0, const char *s1)
{
  size_t len0, len1;
  len0 = strlen(s0);
  len1 = strlen(s1);
  /* A shorter string cannot end with s1. Without this check the pointer
     below would start before s0. */
  if (len0 < len1) return 1;
  return strcmp(s0 + len0 - len1, s1);
}

/* Copy a Ruby string into a fixed-size C buffer. Raises ArgumentError when
   the string (plus its terminating NUL) does not fit, or holds a NUL byte. */
void rb_gsl_copy_cstr(VALUE str, char *buf, size_t size, const char *what)
{
  const char *src;
  long len;
  src = StringValueCStr(str);
  len = RSTRING_LEN(str);
  if (size == 0 || (size_t) len >= size)
    rb_raise(rb_eArgError, "%s is too long (%ld bytes, at most %lu)",
             what, len, (unsigned long) (size == 0 ? 0 : size - 1));
  memcpy(buf, src, (size_t) len);
  buf[len] = '\0';
}

/* Appends to a shell or gnuplot command held in a RB_GSL_COMMAND_SIZE buffer.
 * Raises instead of writing past the end. */
void rb_gsl_command_catf(char *command, const char *fmt, ...)
{
  size_t len = strlen(command);
  va_list ap;
  int n;
  va_start(ap, fmt);
  n = vsnprintf(command + len, RB_GSL_COMMAND_SIZE - len, fmt, ap);
  va_end(ap);
  if (n < 0 || (size_t) n >= RB_GSL_COMMAND_SIZE - len) {
    command[len] = '\0';
    rb_raise(rb_eArgError, "plot command is too long (at most %d bytes)",
             RB_GSL_COMMAND_SIZE - 1);
  }
}

/* Count newline-terminated lines in a file, as "wc -l" does. With
   skip_comments, lines that start with '#' are not counted. Raises IOError
   when the file cannot be opened. */
size_t rb_gsl_count_file_lines(const char *filename, int skip_comments)
{
  FILE *fp;
  int c, at_start = 1, comment = 0;
  size_t n = 0;
  fp = fopen(filename, "r");
  if (fp == NULL) rb_raise(rb_eIOError, "cannot open file %s.", filename);
  while ((c = getc(fp)) != EOF) {
    if (at_start) {
      comment = skip_comments && c == '#';
      at_start = 0;
    }
    if (c != '\n') continue;
    if (!comment) n++;
    at_start = 1;
  }
  fclose(fp);
  return n;
}

/* Read one whole line, newline included, into *buf, growing it with
   ruby_xrealloc as needed. Returns 0 at end of file. */
int rb_gsl_read_line(FILE *fp, char **buf, size_t *cap)
{
  size_t len = 0;
  int c;
  if (*buf == NULL) {
    *cap = 256;
    *buf = ruby_xmalloc(*cap);
  }
  while ((c = getc(fp)) != EOF) {
    if (c == '\0') return -1;
    if (len + 2 > *cap) {
      *cap *= 2;
      *buf = ruby_xrealloc(*buf, *cap);
    }
    (*buf)[len++] = (char) c;
    if (c == '\n') break;
  }
  (*buf)[len] = '\0';
  return len > 0;
}

int str_head_grep(const char *s0, const char *s1)
{
  int len0, len1;
  size_t i, len;
  char *p0, *p1;
  len0 = strlen(s0);
  len1 = strlen(s1);
  len = (size_t) GSL_MIN_INT(len0, len1);
  p0 = (char *) s0;
  p1 = (char *) s1;
  for (i = 0; i < len; i++) if (*p0++ != *p1++) return 1;
  return 0;
}

size_t count_columns(const char *str)
{
  size_t n = 0;
  int flag = 1;
  char *p;
  p = (char *) str;
  do {
    if (isspace(*p)) {
      flag = 1;
    } else {
      if (flag == 1) {
        flag = 0;
        n++;
      }
    }
    p++;
  } while (*p != '\0' && *p != '\n');
  return n;
}

char* str_scan_double(const char *str, double *val)
{
  char buf[256];
  char *p, *q;
  double x;
  int flag = 0;
  p = (char *) str;
  q = buf;
  do {
    if (isspace(*p)) {
      if (flag == 0) {
        /* do nothing */
      } else {
        break;
      }
    } else {
      /* The token comes from file content and can be arbitrarily long.
         Raise rather than overflow buf or parse a truncated number. */
      if ((size_t) (q - buf) >= sizeof(buf) - 1)
        rb_raise(rb_eArgError, "numeric token too long (at most %lu bytes)",
                 (unsigned long) (sizeof(buf) - 1));
      *q++ = *p;
      flag = 1;
    }
    p++;
  } while (*p != '\0' && *p != '\n');
  if (flag == 0) {
    *val = 0;
    return NULL;
  }
  *q = '\0';
  flag = sscanf(buf, "%lf", &x);
  if (flag == 1) {
    *val = x;
    return p;
  } else {
    *val = 0;
    return NULL;
  }
}

char* str_scan_int(const char *str, int *val)
{
  char buf[256];
  char *p, *q;
  int x;
  int flag = 0;
  p = (char *) str;
  q = buf;
  do {
    if (isspace(*p)) {
      if (flag == 0) {
        /* do nothing */
      } else {
        break;
      }
    } else {
      /* The token comes from file content and can be arbitrarily long.
         Raise rather than overflow buf or parse a truncated number. */
      if ((size_t) (q - buf) >= sizeof(buf) - 1)
        rb_raise(rb_eArgError, "numeric token too long (at most %lu bytes)",
                 (unsigned long) (sizeof(buf) - 1));
      *q++ = *p;
      flag = 1;
    }
    p++;
  } while (*p != '\0' && *p != '\n');
  if (flag == 0) {
    *val = 0;
    return NULL;
  }
  *q = '\0';
  flag = sscanf(buf, "%d", &x);
  if (flag == 1) {
    *val = x;
    return p;
  } else {
    *val = 0;
    return NULL;
  }
}

double* get_ptr_double3(VALUE obj, size_t *size, size_t *stride, int *flag)
{
  gsl_vector *v;
#ifdef HAVE_NARRAY_H
  double *ptr;
  struct NARRAY *na;
  if (NA_IsNArray(obj)) {
    obj = na_change_type(obj, NA_DFLOAT);
    GetNArray(obj, na);
    ptr = (double *) na->ptr;
    *size = na->total;
    *stride = 1;
    *flag = 1;
    return ptr;
  }
#endif

#ifdef HAVE_NMATRIX_H
  double *ptr;
  NM_DENSE_STORAGE *nm;
  if (NM_IsNMatrix(obj)) {
    nm = NM_STORAGE_DENSE(obj);
    *size = NM_DENSE_COUNT(obj);
    ptr = (double *) nm->elements;
    *stride = 1;
    *flag = 1;
    return ptr;
  }
#endif
  CHECK_VECTOR(obj);
  Data_Get_Vector(obj, v);
  *size = v->size;
  *stride = v->stride;
  *flag = 0;
  return v->data;
}

gsl_complex ary2complex(VALUE obj)
{
  gsl_complex *z, c;
  switch (TYPE(obj)) {
  case T_ARRAY:
    GSL_SET_REAL(&c, NUM2DBL(rb_ary_entry(obj, 0)));
    GSL_SET_IMAG(&c, NUM2DBL(rb_ary_entry(obj, 1)));
    break;
  default:
    if (COMPLEX_P(obj)) {
      TypedData_Get_Struct(obj, gsl_complex, &gsl_complex_data_type, z);
      c = *z;
    } else {
      rb_raise(rb_eTypeError, "wrong argument type %s (Array or Complex expected)",
               rb_class2name(CLASS_OF(obj)));
    }
    break;
  }
  return c;
}

VALUE vector_eval_create(VALUE obj, double (*func)(double))
{
  gsl_vector *vnew;
  size_t i, size, stride;
  double *ptr;
  ptr = get_vector_ptr(obj, &stride, &size);
  vnew = gsl_vector_alloc(size);
  for (i = 0; i < size; i++) {
    gsl_vector_set(vnew, i, (*func)(ptr[i*stride]));
  }
  return TypedData_Wrap_Struct(cgsl_vector, &gsl_vector_data_type, vnew);
}

VALUE matrix_eval_create(VALUE obj, double (*func)(double))
{
  gsl_matrix *m, *mnew;
  size_t i, j;
  TypedData_Get_Struct(obj, gsl_matrix, &gsl_matrix_data_type, m);
  mnew = gsl_matrix_alloc(m->size1, m->size2);
  for (i = 0; i < m->size1; i++) {
    for (j = 0; j < m->size2; j++) {
      gsl_matrix_set(mnew, i, j, (*func)(gsl_matrix_get(m, i, j)));
    }
  }
  return TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, mnew);
}

VALUE rb_gsl_ary_eval1(VALUE ary, double (*f)(double))
{
  VALUE ary2;
  size_t i, n;
  double val;
  //  n = RARRAY(ary)->len;
  n = RARRAY_LEN(ary);
  ary2 = rb_ary_new2(n);
  for (i = 0; i < n; i++) {
    val = (*f)(NUM2DBL(rb_ary_entry(ary, i)));
    rb_ary_store(ary2, i, rb_float_new(val));
  }
  return ary2;
}

#ifdef HAVE_NARRAY_H
VALUE rb_gsl_nary_eval1(VALUE ary, double (*f)(double))
{
  VALUE ary2;
  struct NARRAY *na;
  double *ptr1, *ptr2;
  size_t i, n;
  ary = na_change_type(ary, NA_DFLOAT);
  GetNArray(ary, na);
  ptr1 = (double *) na->ptr;
  n = na->total;
  ary2 = na_make_object(NA_DFLOAT, na->rank, na->shape, CLASS_OF(ary));
  ptr2 = NA_PTR_TYPE(ary2, double*);
  for (i = 0; i < n; i++) ptr2[i] = (*f)(ptr1[i]);
  return ary2;
}
#endif

#ifdef HAVE_NMATRIX_H
VALUE rb_gsl_nmatrix_eval1(VALUE ary, double (*f)(double))
{
  VALUE ary2;
  NM_DENSE_STORAGE *nm;
  double *ptr1, *ptr2;
  size_t i, n;
  if (NM_DTYPE(ary) != FLOAT64) {
    rb_raise(rb_eTypeError, "only accept :float64 dtype NMatrix");
  }
  nm = NM_STORAGE_DENSE(ary);
  n = NM_DENSE_COUNT(ary);
  ptr1 = (double *) nm->elements;
  ary2 = rb_nmatrix_dense_create(FLOAT64, nm->shape, nm->dim, nm->elements, n);
  ptr2 = (double*)NM_DENSE_ELEMENTS(ary2);
  for (i = 0; i < n; i++) ptr2[i] = (*f)(ptr1[i]);
  return ary2;
}
#endif
