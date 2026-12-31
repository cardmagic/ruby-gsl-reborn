/*
 * spmatrix.c
 * Ruby bindings for GSL sparse matrices (gsl_spmatrix), double precision.
 *
 * The base module requires GSL 2.1. Conversion, transpose, the element
 * pointer, and file I/O require GSL 2.2. Compression, scaling by a vector,
 * min_index, and add_to_dense require GSL 2.6. dense_add, dense_sub, and
 * norm1 require GSL 2.7.
 */

#include "gsl_config.h"

#ifdef GSL_2_1_LATER

#include "include/rb_gsl.h"
#include "include/rb_gsl_array.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <gsl/gsl_spmatrix.h>

static VALUE cSpMatrix;

static void rb_sp_free(void *p)
{
  if (p)
    gsl_spmatrix_free((gsl_spmatrix *)p);
}

static const rb_data_type_t gsl_spmatrix_data_type = {
  .wrap_struct_name = "GSL::SpMatrix",
  .function = {
    .dmark = NULL,
    .dfree = rb_sp_free,
    .dsize = NULL,
  },
  .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

static gsl_spmatrix *rb_sp_matrix(VALUE obj)
{
  gsl_spmatrix *m = NULL;

  if (!rb_obj_is_kind_of(obj, cSpMatrix))
    rb_raise(rb_eTypeError, "wrong argument type %s (GSL::SpMatrix expected)",
             rb_class2name(CLASS_OF(obj)));
  TypedData_Get_Struct(obj, gsl_spmatrix, &gsl_spmatrix_data_type, m);
  if (m == NULL)
    rb_raise(rb_eRuntimeError, "NULL sparse matrix");
  return m;
}

static VALUE rb_sp_wrap(gsl_spmatrix *m)
{
  if (m == NULL)
    rb_raise(rb_eNoMemError, "failed to allocate GSL::SpMatrix");
  return TypedData_Wrap_Struct(cSpMatrix, &gsl_spmatrix_data_type, m);
}

static void rb_sp_check(int status, const char *what)
{
  if (status != GSL_SUCCESS)
    rb_raise(rb_eRuntimeError, "%s failed: %s", what, gsl_strerror(status));
}

static size_t rb_sp_dim(VALUE v, const char *name, int positive)
{
  long n = NUM2LONG(v);

  if (positive && n <= 0)
    rb_raise(rb_eArgError, "%s must be positive", name);
  if (!positive && n < 0)
    rb_raise(rb_eArgError, "%s must be non-negative", name);
  return (size_t)n;
}

static int rb_sp_storage(VALUE v)
{
  int storage = NUM2INT(v);

  if (storage == (int)GSL_SPMATRIX_TRIPLET || storage == (int)GSL_SPMATRIX_CCS)
    return storage;
#ifdef GSL_2_2_LATER
  if (storage == (int)GSL_SPMATRIX_CRS)
    return storage;
#endif
  rb_raise(rb_eArgError, "unknown sparse storage format %d", storage);
}

static gsl_spmatrix *rb_sp_alloc_nzmax(size_t n1, size_t n2, size_t nzmax, int storage)
{
  gsl_spmatrix *m;

#ifdef GSL_2_6_LATER
  m = gsl_spmatrix_alloc_nzmax(n1, n2, nzmax, storage);
#else
  m = gsl_spmatrix_alloc_nzmax(n1, n2, nzmax, (size_t)storage);
#endif
  if (m == NULL)
    rb_raise(rb_eNoMemError, "gsl_spmatrix_alloc_nzmax failed");
  return m;
}

static int rb_sp_is_coo(const gsl_spmatrix *m)
{
  return GSL_SPMATRIX_ISTRIPLET(m);
}

static int rb_sp_is_compressed(const gsl_spmatrix *m)
{
  if (GSL_SPMATRIX_ISCCS(m))
    return 1;
#ifdef GSL_2_2_LATER
  if (GSL_SPMATRIX_ISCRS(m))
    return 1;
#endif
  return 0;
}

static void rb_sp_require_coo(const gsl_spmatrix *m, const char *what)
{
  if (!rb_sp_is_coo(m))
    rb_raise(rb_eArgError, "%s requires COO storage", what);
}

static void rb_sp_same_shape(const gsl_spmatrix *a, const gsl_spmatrix *b, const char *what)
{
  if (a->size1 != b->size1 || a->size2 != b->size2)
    rb_raise(rb_eArgError, "%s matrices must have the same dimensions", what);
}

static void rb_sp_same_storage(const gsl_spmatrix *a, const gsl_spmatrix *b, const char *what)
{
  if ((int)a->sptype != (int)b->sptype)
    rb_raise(rb_eArgError, "%s matrices must use the same storage format", what);
}

static void rb_sp_distinct(const gsl_spmatrix *a, const gsl_spmatrix *b, const char *what)
{
  if (a == b)
    rb_raise(rb_eArgError, "%s source and destination must be different matrices", what);
}

static gsl_matrix *rb_sp_dense(VALUE obj)
{
  gsl_matrix *m = NULL;

  Data_Get_Matrix(obj, m);
  if (m == NULL)
    rb_raise(rb_eArgError, "matrix is NULL");
  return m;
}

static void rb_sp_match_dense(const gsl_spmatrix *s, const gsl_matrix *dense, const char *what)
{
  if (s->size1 != dense->size1 || s->size2 != dense->size2)
    rb_raise(rb_eArgError, "%s matrices must have the same dimensions", what);
}

static size_t rb_sp_row(const gsl_spmatrix *m, VALUE i)
{
  return rb_gsl_check_index(i, m->size1);
}

static size_t rb_sp_column(const gsl_spmatrix *m, VALUE j)
{
  return rb_gsl_check_index(j, m->size2);
}

static VALUE rb_sp_alloc(VALUE klass, VALUE rows, VALUE cols)
{
  size_t n1 = rb_sp_dim(rows, "rows", 1);
  size_t n2 = rb_sp_dim(cols, "columns", 1);
  gsl_spmatrix *m = gsl_spmatrix_alloc(n1, n2);

  (void)klass;
  if (m == NULL)
    rb_raise(rb_eNoMemError, "gsl_spmatrix_alloc failed");
  return rb_sp_wrap(m);
}

static VALUE rb_sp_alloc_nzmax_m(VALUE klass, VALUE rows, VALUE cols, VALUE nzmax, VALUE storage)
{
  size_t n1 = rb_sp_dim(rows, "rows", 1);
  size_t n2 = rb_sp_dim(cols, "columns", 1);
  size_t nz = rb_sp_dim(nzmax, "nzmax", 0);
  int kind = rb_sp_storage(storage);

  (void)klass;
  return rb_sp_wrap(rb_sp_alloc_nzmax(n1, n2, nz, kind));
}

static VALUE rb_sp_set(VALUE obj, VALUE vi, VALUE vj, VALUE vx)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);
  size_t i, j;
  double x;

  rb_sp_require_coo(m, "set");
  i = rb_sp_row(m, vi);
  j = rb_sp_column(m, vj);
  x = NUM2DBL(vx);
  rb_sp_check(gsl_spmatrix_set(m, i, j, x), "gsl_spmatrix_set");
  return obj;
}

static VALUE rb_sp_get(VALUE obj, VALUE vi, VALUE vj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);
  size_t i = rb_sp_row(m, vi);
  size_t j = rb_sp_column(m, vj);

  return rb_float_new(gsl_spmatrix_get(m, i, j));
}

static VALUE rb_sp_set_zero(VALUE obj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);

  rb_sp_check(gsl_spmatrix_set_zero(m), "gsl_spmatrix_set_zero");
  return obj;
}

static VALUE rb_sp_nnz(VALUE obj)
{
  return SIZET2NUM(gsl_spmatrix_nnz(rb_sp_matrix(obj)));
}

static VALUE rb_sp_size1(VALUE obj)
{
  return SIZET2NUM(rb_sp_matrix(obj)->size1);
}

static VALUE rb_sp_size2(VALUE obj)
{
  return SIZET2NUM(rb_sp_matrix(obj)->size2);
}

static VALUE rb_sp_size(VALUE obj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);

  return rb_ary_new3(2, SIZET2NUM(m->size1), SIZET2NUM(m->size2));
}

static VALUE rb_sp_type(VALUE obj)
{
  return INT2NUM((int)rb_sp_matrix(obj)->sptype);
}

static VALUE rb_sp_minmax(VALUE obj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);
  double min_value, max_value;

  if (gsl_spmatrix_nnz(m) == 0)
    rb_raise(rb_eArgError, "minmax needs a matrix with a stored element");
  rb_sp_check(gsl_spmatrix_minmax(m, &min_value, &max_value), "gsl_spmatrix_minmax");
  return rb_ary_new3(2, rb_float_new(min_value), rb_float_new(max_value));
}

static VALUE rb_sp_equal(VALUE obj, VALUE other)
{
  gsl_spmatrix *a = rb_sp_matrix(obj);
  gsl_spmatrix *b = rb_sp_matrix(other);

  rb_sp_same_shape(a, b, "comparison");
  rb_sp_same_storage(a, b, "comparison");
  return gsl_spmatrix_equal(a, b) ? Qtrue : Qfalse;
}

static VALUE rb_sp_memcpy(VALUE obj, VALUE srcv)
{
  gsl_spmatrix *dest = rb_sp_matrix(obj);
  gsl_spmatrix *src = rb_sp_matrix(srcv);

  rb_sp_distinct(dest, src, "memcpy");
  rb_sp_same_shape(dest, src, "memcpy");
  rb_sp_same_storage(dest, src, "memcpy");
  if (rb_sp_is_coo(dest))
    rb_sp_check(gsl_spmatrix_set_zero(dest), "gsl_spmatrix_set_zero");
  rb_sp_check(gsl_spmatrix_memcpy(dest, src), "gsl_spmatrix_memcpy");
  return obj;
}

static VALUE rb_sp_add(VALUE obj, VALUE va, VALUE vb)
{
  gsl_spmatrix *c = rb_sp_matrix(obj);
  gsl_spmatrix *a = rb_sp_matrix(va);
  gsl_spmatrix *b = rb_sp_matrix(vb);

  rb_sp_same_shape(c, a, "sum");
  rb_sp_same_shape(c, b, "sum");
  rb_sp_same_storage(a, b, "sum");
  rb_sp_same_storage(c, a, "sum");
  if (!rb_sp_is_compressed(a))
    rb_raise(rb_eArgError, "sum requires CSC or CSR storage");
  /* GSL 2.9 returns EINVAL when c aliases an input. Earlier releases wrote a wrong sum. */
  if (c == a || c == b)
    rb_raise(rb_eArgError, "output matrix must be distinct from both inputs");
  rb_sp_check(gsl_spmatrix_add(c, a, b), "gsl_spmatrix_add");
  return obj;
}

static VALUE rb_sp_scale(VALUE obj, VALUE factor)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);
  double x = NUM2DBL(factor);

  rb_sp_check(gsl_spmatrix_scale(m, x), "gsl_spmatrix_scale");
  return obj;
}

static VALUE rb_sp_d2sp(VALUE obj, VALUE densev)
{
  gsl_spmatrix *dest = rb_sp_matrix(obj);
  gsl_matrix *dense = rb_sp_dense(densev);

  rb_sp_require_coo(dest, "d2sp");
  rb_sp_match_dense(dest, dense, "d2sp");
  rb_sp_check(gsl_spmatrix_d2sp(dest, dense), "gsl_spmatrix_d2sp");
  RB_GC_GUARD(densev);
  return obj;
}

static VALUE rb_sp_sp2d(VALUE obj, VALUE densev)
{
  gsl_spmatrix *src = rb_sp_matrix(obj);
  gsl_matrix *dense = rb_sp_dense(densev);

  rb_sp_match_dense(src, dense, "sp2d");
  rb_sp_check(gsl_spmatrix_sp2d(dense, src), "gsl_spmatrix_sp2d");
  RB_GC_GUARD(densev);
  return densev;
}

static VALUE rb_sp_to_m(VALUE obj)
{
  gsl_spmatrix *src = rb_sp_matrix(obj);
  gsl_matrix *dense = gsl_matrix_alloc(src->size1, src->size2);
  VALUE wrapped;

  if (dense == NULL)
    rb_raise(rb_eNoMemError, "gsl_matrix_alloc failed");
  wrapped = TypedData_Wrap_Struct(cgsl_matrix, &gsl_matrix_data_type, dense);
  rb_sp_check(gsl_spmatrix_sp2d(dense, src), "gsl_spmatrix_sp2d");
  RB_GC_GUARD(wrapped);
  return wrapped;
}

static VALUE rb_sp_transpose_memcpy(VALUE obj, VALUE srcv)
{
  gsl_spmatrix *dest = rb_sp_matrix(obj);
  gsl_spmatrix *src = rb_sp_matrix(srcv);

  rb_sp_distinct(dest, src, "transpose_memcpy");
  rb_sp_same_storage(dest, src, "transpose_memcpy");
  if (dest->size1 != src->size2 || dest->size2 != src->size1)
    rb_raise(rb_eArgError, "transpose destination dimensions must be swapped");
  if (rb_sp_is_coo(dest))
    rb_sp_check(gsl_spmatrix_set_zero(dest), "gsl_spmatrix_set_zero");
  rb_sp_check(gsl_spmatrix_transpose_memcpy(dest, src), "gsl_spmatrix_transpose_memcpy");
  return obj;
}

#ifdef GSL_2_2_LATER

static VALUE rb_sp_ptr(VALUE obj, VALUE vi, VALUE vj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);
  size_t i = rb_sp_row(m, vi);
  size_t j = rb_sp_column(m, vj);
  double *element = gsl_spmatrix_ptr(m, i, j);

  if (element == NULL)
    return Qnil;
  return rb_float_new(*element);
}

#ifdef GSL_2_6_LATER
static VALUE rb_sp_converted(VALUE obj, int (*convert)(gsl_spmatrix *, const gsl_spmatrix *),
                             int storage, const char *what)
{
  gsl_spmatrix *src = rb_sp_matrix(obj);
  size_t nzmax = src->nz == 0 ? 1 : src->nz;
  gsl_spmatrix *dest;
  VALUE wrapped;

  rb_sp_require_coo(src, what);
  dest = rb_sp_alloc_nzmax(src->size1, src->size2, nzmax, storage);
  wrapped = rb_sp_wrap(dest);
  rb_sp_check(convert(dest, src), what);
  RB_GC_GUARD(wrapped);
  return wrapped;
}
#endif

static VALUE rb_sp_ccs(VALUE obj)
{
#ifdef GSL_2_6_LATER
  return rb_sp_converted(obj, gsl_spmatrix_csc, (int)GSL_SPMATRIX_CCS, "gsl_spmatrix_csc");
#else
  gsl_spmatrix *src = rb_sp_matrix(obj);

  rb_sp_require_coo(src, "ccs");
  return rb_sp_wrap(gsl_spmatrix_ccs(src));
#endif
}

static VALUE rb_sp_crs(VALUE obj)
{
#ifdef GSL_2_6_LATER
  return rb_sp_converted(obj, gsl_spmatrix_csr, (int)GSL_SPMATRIX_CRS, "gsl_spmatrix_csr");
#else
  gsl_spmatrix *src = rb_sp_matrix(obj);

  rb_sp_require_coo(src, "crs");
  return rb_sp_wrap(gsl_spmatrix_crs(src));
#endif
}

static VALUE rb_sp_transpose(VALUE obj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);

  rb_sp_check(gsl_spmatrix_transpose(m), "gsl_spmatrix_transpose");
  return obj;
}

static VALUE rb_sp_transpose2(VALUE obj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);

  rb_sp_check(gsl_spmatrix_transpose2(m), "gsl_spmatrix_transpose2");
  return obj;
}

static VALUE rb_sp_tree_rebuild(VALUE obj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);

  rb_sp_require_coo(m, "tree_rebuild");
  rb_sp_check(gsl_spmatrix_tree_rebuild(m), "gsl_spmatrix_tree_rebuild");
  return obj;
}

typedef struct {
  FILE *fp;
  FILE *spill;
  int owned;
  int status;
  int close_errno;
  gsl_spmatrix *matrix;
  const char *format;
  VALUE result;
} rb_sp_io;

static void rb_sp_check_format(const char *fmt)
{
  const char *p = fmt;
  int conversions = 0;

  if (fmt[0] == '\0')
    rb_raise(rb_eArgError, "format must print one floating-point value");

  while (*p != '\0') {
    if (*p != '%') {
      p++;
      continue;
    }
    p++;
    if (*p == '%') {
      p++;
      continue;
    }
    while (*p != '\0' && strchr("-+ #0", *p) != NULL)
      p++;
    if (*p == '*')
      rb_raise(rb_eArgError, "format must print one floating-point value");
    while (*p >= '0' && *p <= '9')
      p++;
    if (*p == '.') {
      p++;
      if (*p == '*')
        rb_raise(rb_eArgError, "format must print one floating-point value");
      while (*p >= '0' && *p <= '9')
        p++;
    }
    if (*p == 'h')
      p++;
    if (*p == 'l')
      p++;
    if (*p == 'l' || *p == 'L')
      p++;
    if (*p == '\0' || strchr("eEfFgGaA", *p) == NULL)
      rb_raise(rb_eArgError, "format must print one floating-point value");
    conversions++;
    p++;
  }
  if (conversions != 1)
    rb_raise(rb_eArgError, "format must print one floating-point value");
}

static FILE *rb_sp_fopen(VALUE io, const char *mode, int write, int *owned)
{
  FILE *fp;

  *owned = 0;
  if (!RB_TYPE_P(io, T_STRING))
    return write ? rb_gsl_open_writefile(io, owned)
                 : rb_gsl_open_readfile(io, owned);

  fp = fopen(StringValueCStr(io), mode);
  if (fp == NULL)
    rb_raise(rb_eIOError, "Cannot open file.");
  *owned = 1;
  return fp;
}

static VALUE rb_sp_io_close(VALUE arg)
{
  rb_sp_io *io = (rb_sp_io *)arg;

  if (io->spill != NULL) {
    fclose(io->spill);
    io->spill = NULL;
  }
  if (io->fp == NULL)
    return Qnil;
  if (io->owned)
    fclose(io->fp);
  io->fp = NULL;
  return Qnil;
}

static VALUE rb_sp_io_close_write(VALUE arg)
{
  rb_sp_io *io = (rb_sp_io *)arg;
  int failed = 0;
  int status;

  if (io->fp == NULL)
    return Qnil;
  status = io->owned ? fclose(io->fp) : fflush(io->fp);
  if (status != 0)
    failed = errno ? errno : EIO;
  io->fp = NULL;
  io->close_errno = failed;
  return Qnil;
}

static void rb_sp_finish_write(rb_sp_io *io, const char *what)
{
  if (io->close_errno)
    rb_syserr_fail(io->close_errno, "failed to write sparse matrix");
  rb_sp_check(io->status, what);
}

static VALUE rb_sp_fprintf_body(VALUE arg)
{
  rb_sp_io *io = (rb_sp_io *)arg;

  io->status = gsl_spmatrix_fprintf(io->fp, io->matrix, io->format);
  return Qnil;
}

static VALUE rb_sp_fwrite_body(VALUE arg)
{
  rb_sp_io *io = (rb_sp_io *)arg;

  io->status = gsl_spmatrix_fwrite(io->fp, io->matrix);
  return Qnil;
}

static VALUE rb_sp_fread_body(VALUE arg)
{
  rb_sp_io *io = (rb_sp_io *)arg;

  io->status = gsl_spmatrix_fread(io->fp, io->matrix);
  return Qnil;
}

/* gsl_spmatrix_fscanf reads 1024-byte fgets chunks, skips a chunk whose
   first character is '%', and takes the first other chunk where
   sscanf("%u %u %u") returns 3. A negative field wraps, and the wrapped
   nz is passed to gsl_spmatrix_alloc_nzmax. Scan those same chunks, then
   validate the chunk GSL would accept with signed bounds checks. */
static int rb_sp_parse_ll(const char **pp, long long *out)
{
  char *end = NULL;
  const char *p = *pp;

  errno = 0;
  *out = strtoll(p, &end, 10);
  if (end == p)
    return 0;
  if (errno == ERANGE)
    return -1;
  *pp = end;
  return 1;
}

/* A pipe or FIFO cannot rewind. Copy it to a temporary file so the header
   check and gsl_spmatrix_fscanf still see the same bytes. gsl_spmatrix_fscanf
   reads through EOF, so consuming the original stream matches the old path. */
static FILE *rb_sp_spill_stream(FILE *src)
{
  FILE *tmp = tmpfile();
  char buf[4096];
  size_t n;

  if (tmp == NULL)
    rb_raise(rb_eIOError, "Cannot buffer sparse matrix stream");

  clearerr(src);
  while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
    if (fwrite(buf, 1, n, tmp) != n) {
      fclose(tmp);
      rb_raise(rb_eIOError, "Cannot buffer sparse matrix stream");
    }
  }
  if (ferror(src)) {
    fclose(tmp);
    rb_raise(rb_eIOError, "Cannot read sparse matrix stream");
  }
  if (fseek(tmp, 0, SEEK_SET) != 0) {
    fclose(tmp);
    rb_raise(rb_eIOError, "Cannot buffer sparse matrix stream");
  }
  return tmp;
}

/* gsl_spmatrix_fscanf calls gsl_spmatrix_alloc_nzmax in COO storage
   before it reads any entry line. That allocates a work buffer of
   max(size1, size2) doubles plus, for nz entries, two int index arrays,
   a double data array and an AVL node pool. Estimate that memory and
   reject a header whose allocation would be unreasonable so a short
   header cannot make GSL ask malloc for gigabytes. 256 MiB leaves room
   for text sparse files with millions of entries. */
#define RB_SP_FSCANF_MAX_ALLOC ((unsigned long long)256 * 1024 * 1024)
#define RB_SP_FSCANF_NZ_BYTES 64ULL

static void rb_sp_fscanf_check_header(FILE *fp)
{
  char buf[1024];
  long start = ftell(fp);
  int found = 0;

  if (start < 0)
    rb_raise(rb_eIOError, "Cannot read sparse matrix header");

  /* Same loop as gsl_spmatrix_fscanf: 1024-byte fgets chunks, skip a
     chunk that starts with '%', and stop at the first chunk sscanf
     accepts as three unsigned fields. */
  while (fgets(buf, (int)sizeof(buf), fp) != NULL) {
    unsigned int size1_u, size2_u, nz_u;
    const char *p = buf;
    long long size1, size2, nz;
    unsigned long long cells;

    if (buf[0] == '%')
      continue;

    if (sscanf(buf, "%u %u %u", &size1_u, &size2_u, &nz_u) != 3)
      continue;

    if (rb_sp_parse_ll(&p, &size1) <= 0 ||
        rb_sp_parse_ll(&p, &size2) <= 0 ||
        rb_sp_parse_ll(&p, &nz) <= 0)
      rb_raise(rb_eArgError, "invalid sparse matrix header");

    if (size1 <= 0 || size2 <= 0 ||
        size1 > (long long)UINT_MAX || size2 > (long long)UINT_MAX)
      rb_raise(rb_eArgError, "invalid sparse matrix dimensions");

    if (nz < 0 || nz > (long long)UINT_MAX)
      rb_raise(rb_eArgError, "invalid sparse matrix nonzero count");

    if ((unsigned long long)size1 > ULLONG_MAX / (unsigned long long)size2)
      cells = ULLONG_MAX;
    else
      cells = (unsigned long long)size1 * (unsigned long long)size2;

    if ((unsigned long long)nz > cells)
      rb_raise(rb_eArgError, "sparse matrix nonzero count exceeds dimensions");

    {
      unsigned long long max_dim = (unsigned long long)(size1 > size2 ? size1 : size2);
      unsigned long long entries = nz > 0 ? (unsigned long long)nz : 1ULL;
      unsigned long long alloc = max_dim * sizeof(double) +
                                 entries * RB_SP_FSCANF_NZ_BYTES;

      if (alloc > RB_SP_FSCANF_MAX_ALLOC)
        rb_raise(rb_eArgError, "sparse matrix header requests too much memory");
    }

    found = 1;
    break;
  }

  if (!found)
    rb_raise(rb_eArgError, "invalid sparse matrix header");

  if (fseek(fp, start, SEEK_SET) != 0)
    rb_raise(rb_eIOError, "Cannot rewind sparse matrix stream");
}

static VALUE rb_sp_fscanf_body(VALUE arg)
{
  rb_sp_io *io = (rb_sp_io *)arg;
  FILE *scan = io->fp;
  gsl_spmatrix *created;

  if (ftell(io->fp) < 0) {
    io->spill = rb_sp_spill_stream(io->fp);
    scan = io->spill;
  }

  rb_sp_fscanf_check_header(scan);
  created = gsl_spmatrix_fscanf(scan);

  if (created == NULL)
    rb_raise(rb_eNoMemError, "gsl_spmatrix_fscanf failed");
  io->result = rb_sp_wrap(created);
  return Qnil;
}

static VALUE rb_sp_fprintf(VALUE obj, VALUE io, VALUE fmt)
{
  rb_sp_io ctx;
  VALUE format = StringValue(fmt);

  rb_sp_check_format(StringValueCStr(format));
  ctx.matrix = rb_sp_matrix(obj);
  ctx.format = StringValueCStr(format);
  ctx.fp = NULL;
  ctx.owned = 0;
  ctx.status = GSL_SUCCESS;
  ctx.close_errno = 0;
  ctx.result = Qnil;
  ctx.fp = rb_sp_fopen(io, "w", 1, &ctx.owned);
  rb_ensure(rb_sp_fprintf_body, (VALUE)&ctx, rb_sp_io_close_write, (VALUE)&ctx);
  RB_GC_GUARD(format);
  RB_GC_GUARD(io);
  rb_sp_finish_write(&ctx, "gsl_spmatrix_fprintf");
  return obj;
}

static VALUE rb_sp_fscanf(VALUE klass, VALUE io)
{
  rb_sp_io ctx;

  (void)klass;
  ctx.matrix = NULL;
  ctx.format = NULL;
  ctx.fp = NULL;
  ctx.spill = NULL;
  ctx.owned = 0;
  ctx.status = GSL_SUCCESS;
  ctx.result = Qnil;
  ctx.fp = rb_sp_fopen(io, "r", 0, &ctx.owned);
  rb_ensure(rb_sp_fscanf_body, (VALUE)&ctx, rb_sp_io_close, (VALUE)&ctx);
  RB_GC_GUARD(io);
  if (NIL_P(ctx.result))
    rb_raise(rb_eNoMemError, "gsl_spmatrix_fscanf failed");
  return ctx.result;
}

static VALUE rb_sp_fwrite(VALUE obj, VALUE io)
{
  rb_sp_io ctx;

  ctx.matrix = rb_sp_matrix(obj);
  ctx.format = NULL;
  ctx.fp = NULL;
  ctx.owned = 0;
  ctx.status = GSL_SUCCESS;
  ctx.close_errno = 0;
  ctx.result = Qnil;
  ctx.fp = rb_sp_fopen(io, "wb", 1, &ctx.owned);
  rb_ensure(rb_sp_fwrite_body, (VALUE)&ctx, rb_sp_io_close_write, (VALUE)&ctx);
  RB_GC_GUARD(io);
  rb_sp_finish_write(&ctx, "gsl_spmatrix_fwrite");
  return obj;
}

static VALUE rb_sp_fread(VALUE obj, VALUE io)
{
  rb_sp_io ctx;

  ctx.matrix = rb_sp_matrix(obj);
  ctx.format = NULL;
  ctx.fp = NULL;
  ctx.spill = NULL;
  ctx.owned = 0;
  ctx.status = GSL_SUCCESS;
  ctx.result = Qnil;
  ctx.fp = rb_sp_fopen(io, "rb", 0, &ctx.owned);
  rb_ensure(rb_sp_fread_body, (VALUE)&ctx, rb_sp_io_close, (VALUE)&ctx);
  RB_GC_GUARD(io);
  rb_sp_check(ctx.status, "gsl_spmatrix_fread");
  return obj;
}

#endif /* GSL_2_2_LATER */

#ifdef GSL_2_6_LATER

static VALUE rb_sp_compress(VALUE obj, VALUE storage)
{
  gsl_spmatrix *src = rb_sp_matrix(obj);
  int kind = rb_sp_storage(storage);
  gsl_spmatrix *dest;

  rb_sp_require_coo(src, "compress");
  if (kind == (int)GSL_SPMATRIX_TRIPLET)
    rb_raise(rb_eArgError, "compress storage must be CSC or CSR");
  dest = gsl_spmatrix_compress(src, kind);
  return rb_sp_wrap(dest);
}

static VALUE rb_sp_copy_compressed(VALUE obj, VALUE srcv, int compressed, const char *what,
                                   int (*convert)(gsl_spmatrix *, const gsl_spmatrix *))
{
  gsl_spmatrix *dest = rb_sp_matrix(obj);
  gsl_spmatrix *src = rb_sp_matrix(srcv);

  rb_sp_require_coo(src, what);
  if ((int)dest->sptype != compressed)
    rb_raise(rb_eArgError, "%s output storage does not match the destination", what);
  rb_sp_same_shape(dest, src, what);
  rb_sp_check(convert(dest, src), what);
  return obj;
}

static VALUE rb_sp_csc(VALUE obj, VALUE srcv)
{
  return rb_sp_copy_compressed(obj, srcv, (int)GSL_SPMATRIX_CSC, "csc", gsl_spmatrix_csc);
}

static VALUE rb_sp_csr(VALUE obj, VALUE srcv)
{
  return rb_sp_copy_compressed(obj, srcv, (int)GSL_SPMATRIX_CSR, "csr", gsl_spmatrix_csr);
}

static VALUE rb_sp_min_index(VALUE obj)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);
  size_t i, j;

  if (gsl_spmatrix_nnz(m) == 0)
    rb_raise(rb_eArgError, "min_index needs a matrix with a stored element");
  rb_sp_check(gsl_spmatrix_min_index(m, &i, &j), "gsl_spmatrix_min_index");
  return rb_ary_new3(2, SIZET2NUM(i), SIZET2NUM(j));
}

static gsl_vector *rb_sp_vector(VALUE obj)
{
  gsl_vector *v = NULL;

  Data_Get_Vector(obj, v);
  if (v == NULL)
    rb_raise(rb_eArgError, "vector is NULL");
  return v;
}

static VALUE rb_sp_scale_rows(VALUE obj, VALUE vector)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);
  gsl_vector *v = rb_sp_vector(vector);

  if (v->size != m->size1)
    rb_raise(rb_eArgError, "row scale vector length must equal size1");
  rb_sp_check(gsl_spmatrix_scale_rows(m, v), "gsl_spmatrix_scale_rows");
  RB_GC_GUARD(vector);
  return obj;
}

static VALUE rb_sp_scale_columns(VALUE obj, VALUE vector)
{
  gsl_spmatrix *m = rb_sp_matrix(obj);
  gsl_vector *v = rb_sp_vector(vector);

  if (v->size != m->size2)
    rb_raise(rb_eArgError, "column scale vector length must equal size2");
  rb_sp_check(gsl_spmatrix_scale_columns(m, v), "gsl_spmatrix_scale_columns");
  RB_GC_GUARD(vector);
  return obj;
}

static VALUE rb_sp_type_name(VALUE obj)
{
  const char *name = gsl_spmatrix_type(rb_sp_matrix(obj));

  if (name == NULL)
    rb_raise(rb_eRuntimeError, "gsl_spmatrix_type failed");
  return rb_str_new_cstr(name);
}

static VALUE rb_sp_dense_update(VALUE obj, VALUE densev, int subtract)
{
  gsl_spmatrix *sparse = rb_sp_matrix(obj);
  gsl_matrix *dense = rb_sp_dense(densev);

  rb_sp_match_dense(sparse, dense, subtract ? "dense_sub" : "dense_add");
#ifdef GSL_2_7_LATER
  if (subtract)
    rb_sp_check(gsl_spmatrix_dense_sub(dense, sparse), "gsl_spmatrix_dense_sub");
  else
    rb_sp_check(gsl_spmatrix_dense_add(dense, sparse), "gsl_spmatrix_dense_add");
#else
  if (subtract)
    rb_raise(rb_eNotImpError, "dense_sub requires GSL 2.7 or later");
  rb_sp_check(gsl_spmatrix_add_to_dense(dense, sparse), "gsl_spmatrix_add_to_dense");
#endif
  RB_GC_GUARD(densev);
  return densev;
}

static VALUE rb_sp_add_to_dense(VALUE obj, VALUE densev)
{
  return rb_sp_dense_update(obj, densev, 0);
}

#endif /* GSL_2_6_LATER */

#ifdef GSL_2_7_LATER

static VALUE rb_sp_dense_add(VALUE obj, VALUE densev)
{
  return rb_sp_dense_update(obj, densev, 0);
}

static VALUE rb_sp_dense_sub(VALUE obj, VALUE densev)
{
  return rb_sp_dense_update(obj, densev, 1);
}

static VALUE rb_sp_norm1(VALUE obj)
{
  return rb_float_new(gsl_spmatrix_norm1(rb_sp_matrix(obj)));
}

#endif /* GSL_2_7_LATER */

void Init_gsl_spmatrix(VALUE module)
{
  cSpMatrix = rb_define_class_under(module, "SpMatrix", cGSL_Object);

  rb_define_const(cSpMatrix, "COO", INT2FIX(GSL_SPMATRIX_TRIPLET));
  rb_define_const(cSpMatrix, "TRIPLET", INT2FIX(GSL_SPMATRIX_TRIPLET));
  rb_define_const(cSpMatrix, "CSC", INT2FIX(GSL_SPMATRIX_CCS));
  rb_define_const(cSpMatrix, "CCS", INT2FIX(GSL_SPMATRIX_CCS));
#ifdef GSL_2_2_LATER
  rb_define_const(cSpMatrix, "CSR", INT2FIX(GSL_SPMATRIX_CRS));
  rb_define_const(cSpMatrix, "CRS", INT2FIX(GSL_SPMATRIX_CRS));
#endif

  rb_define_singleton_method(cSpMatrix, "alloc", rb_sp_alloc, 2);
  rb_define_singleton_method(cSpMatrix, "alloc_nzmax", rb_sp_alloc_nzmax_m, 4);

  rb_define_method(cSpMatrix, "set", rb_sp_set, 3);
  rb_define_method(cSpMatrix, "get", rb_sp_get, 2);
  rb_define_method(cSpMatrix, "set_zero", rb_sp_set_zero, 0);
  rb_define_method(cSpMatrix, "nnz", rb_sp_nnz, 0);
  rb_define_method(cSpMatrix, "size1", rb_sp_size1, 0);
  rb_define_method(cSpMatrix, "size2", rb_sp_size2, 0);
  rb_define_method(cSpMatrix, "size", rb_sp_size, 0);
  rb_define_method(cSpMatrix, "type", rb_sp_type, 0);
  rb_define_method(cSpMatrix, "minmax", rb_sp_minmax, 0);
  rb_define_method(cSpMatrix, "equal", rb_sp_equal, 1);
  rb_define_method(cSpMatrix, "memcpy", rb_sp_memcpy, 1);
  rb_define_method(cSpMatrix, "add", rb_sp_add, 2);
  rb_define_method(cSpMatrix, "scale", rb_sp_scale, 1);
  rb_define_method(cSpMatrix, "d2sp", rb_sp_d2sp, 1);
  rb_define_method(cSpMatrix, "sp2d", rb_sp_sp2d, 1);
  rb_define_method(cSpMatrix, "to_m", rb_sp_to_m, 0);
  rb_define_method(cSpMatrix, "transpose_memcpy", rb_sp_transpose_memcpy, 1);

#ifdef GSL_2_2_LATER
  rb_define_method(cSpMatrix, "ptr", rb_sp_ptr, 2);
  rb_define_method(cSpMatrix, "ccs", rb_sp_ccs, 0);
  rb_define_method(cSpMatrix, "crs", rb_sp_crs, 0);
  rb_define_method(cSpMatrix, "transpose", rb_sp_transpose, 0);
  rb_define_method(cSpMatrix, "transpose2", rb_sp_transpose2, 0);
  rb_define_method(cSpMatrix, "tree_rebuild", rb_sp_tree_rebuild, 0);
  rb_define_method(cSpMatrix, "fprintf", rb_sp_fprintf, 2);
  rb_define_singleton_method(cSpMatrix, "fscanf", rb_sp_fscanf, 1);
  rb_define_method(cSpMatrix, "fwrite", rb_sp_fwrite, 1);
  rb_define_method(cSpMatrix, "fread", rb_sp_fread, 1);
#endif

#ifdef GSL_2_6_LATER
  rb_define_method(cSpMatrix, "compress", rb_sp_compress, 1);
  rb_define_method(cSpMatrix, "csc", rb_sp_csc, 1);
  rb_define_method(cSpMatrix, "csr", rb_sp_csr, 1);
  rb_define_method(cSpMatrix, "min_index", rb_sp_min_index, 0);
  rb_define_method(cSpMatrix, "scale_rows", rb_sp_scale_rows, 1);
  rb_define_method(cSpMatrix, "scale_columns", rb_sp_scale_columns, 1);
  rb_define_method(cSpMatrix, "type_name", rb_sp_type_name, 0);
  rb_define_method(cSpMatrix, "add_to_dense", rb_sp_add_to_dense, 1);
#endif

#ifdef GSL_2_7_LATER
  rb_define_method(cSpMatrix, "dense_add", rb_sp_dense_add, 1);
  rb_define_method(cSpMatrix, "dense_sub", rb_sp_dense_sub, 1);
  rb_define_method(cSpMatrix, "norm1", rb_sp_norm1, 0);
#endif
}

#endif /* GSL_2_1_LATER */
