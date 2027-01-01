/*
 * Fuzz the linear algebra and combinatorial entry points that take
 * caller-provided sizes, indices, and values: LU, QR, SV, and Cholesky
 * decompositions and solves, plus permutation and combination operations.
 */

#include "gsl_embed.h"

#include <stdint.h>

enum { MAX_DIM = 8 };

static VALUE cVector;
static VALUE cMatrix;
static VALUE cComplex;
static VALUE cVectorComplex;
static VALUE cMatrixComplex;
static VALUE cPermutation;
static VALUE cCombination;
static VALUE cLinalgLU;
static VALUE cLinalgQR;
static VALUE cLinalgSV;
static VALUE cLinalgCholesky;
static VALUE cComplexLU;
static VALUE cComplexCholesky;

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  gsl_fuzz_ruby_init(argc, argv);
  cVector = gsl_fuzz_class("GSL::Vector");
  cMatrix = gsl_fuzz_class("GSL::Matrix");
  cComplex = gsl_fuzz_class("GSL::Complex");
  cVectorComplex = gsl_fuzz_class("GSL::Vector::Complex");
  cMatrixComplex = gsl_fuzz_class("GSL::Matrix::Complex");
  cPermutation = gsl_fuzz_class("GSL::Permutation");
  cCombination = gsl_fuzz_class("GSL::Combination");
  cLinalgLU = gsl_fuzz_class("GSL::Linalg::LU");
  cLinalgQR = gsl_fuzz_class("GSL::Linalg::QR");
  cLinalgSV = gsl_fuzz_class("GSL::Linalg::SV");
  cLinalgCholesky = gsl_fuzz_class("GSL::Linalg::Cholesky");
  cComplexLU = gsl_fuzz_class("GSL::Linalg::Complex::LU");
  cComplexCholesky = gsl_fuzz_class("GSL::Linalg::Complex::Cholesky");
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

static VALUE build_matrix(size_t rows, size_t cols, const uint8_t *data, size_t size, size_t *offset)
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

static VALUE make_complex(const uint8_t *data, size_t size, size_t *offset)
{
  VALUE argv[2];

  argv[0] = rb_float_new(gsl_fuzz_double(data, size, offset));
  argv[1] = rb_float_new(gsl_fuzz_double(data, size, offset));
  return gsl_fuzz_call(cComplex, rb_intern("alloc"), 2, argv);
}

static VALUE build_complex_vector(size_t n, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE vec;
  VALUE argv[1];
  size_t i;

  argv[0] = SIZET2NUM(n);
  vec = gsl_fuzz_call(cVectorComplex, rb_intern("alloc"), 1, argv);
  if (NIL_P(vec)) {
    return Qnil;
  }
  for (i = 0; i < n; i++) {
    VALUE z = make_complex(data, size, offset);
    VALUE set_argv[2];
    if (NIL_P(z)) {
      continue;
    }
    set_argv[0] = SIZET2NUM(i);
    set_argv[1] = z;
    (void)gsl_fuzz_call(vec, rb_intern("[]="), 2, set_argv);
  }
  return vec;
}

static VALUE build_complex_matrix(size_t rows, size_t cols, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE matrix;
  VALUE argv[2];
  size_t i;
  size_t j;

  argv[0] = SIZET2NUM(rows);
  argv[1] = SIZET2NUM(cols);
  matrix = gsl_fuzz_call(cMatrixComplex, rb_intern("alloc"), 2, argv);
  if (NIL_P(matrix)) {
    return Qnil;
  }
  for (i = 0; i < rows; i++) {
    for (j = 0; j < cols; j++) {
      VALUE z = make_complex(data, size, offset);
      VALUE set_argv[3];
      if (NIL_P(z)) {
        continue;
      }
      set_argv[0] = SIZET2NUM(i);
      set_argv[1] = SIZET2NUM(j);
      set_argv[2] = z;
      (void)gsl_fuzz_call(matrix, rb_intern("[]="), 3, set_argv);
    }
  }
  return matrix;
}

/* Build a real symmetric strictly diagonally dominant matrix from the
   input. The diagonal is at least 2 and each row's off-diagonal modulus
   sum is at most 7 * 0.1, so the matrix is positive definite and every
   LU, inverse, and Cholesky call on it runs a successful GSL path. */
static double spd_off(const uint8_t *data, size_t size, size_t *offset)
{
  return ((double)gsl_fuzz_u8(data, size, offset) - 127.5) / 1280.0;
}

static VALUE build_spd(size_t n, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE matrix;
  VALUE argv[2];
  size_t i;
  size_t j;

  argv[0] = SIZET2NUM(n);
  argv[1] = SIZET2NUM(n);
  matrix = gsl_fuzz_call(cMatrix, rb_intern("alloc"), 2, argv);
  if (NIL_P(matrix)) {
    return Qnil;
  }
  for (i = 0; i < n; i++) {
    for (j = i; j < n; j++) {
      VALUE value = rb_float_new(i == j
                                 ? 2.0 + (double)gsl_fuzz_u8(data, size, offset) / 256.0
                                 : spd_off(data, size, offset));
      VALUE set_argv[3];
      set_argv[0] = SIZET2NUM(i);
      set_argv[1] = SIZET2NUM(j);
      set_argv[2] = value;
      (void)gsl_fuzz_call(matrix, rb_intern("[]="), 3, set_argv);
      if (i != j) {
        set_argv[0] = SIZET2NUM(j);
        set_argv[1] = SIZET2NUM(i);
        (void)gsl_fuzz_call(matrix, rb_intern("[]="), 3, set_argv);
      }
    }
  }
  return matrix;
}

static VALUE make_complex_values(double re, double im)
{
  VALUE argv[2];

  argv[0] = rb_float_new(re);
  argv[1] = rb_float_new(im);
  return gsl_fuzz_call(cComplex, rb_intern("alloc"), 2, argv);
}

/* Hermitian positive-definite counterpart of build_spd. Conjugate mirror
   entries keep the matrix Hermitian, and the same Gershgorin bound puts
   every eigenvalue above zero. */
static VALUE build_complex_spd(size_t n, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE matrix;
  VALUE argv[2];
  size_t i;
  size_t j;

  argv[0] = SIZET2NUM(n);
  argv[1] = SIZET2NUM(n);
  matrix = gsl_fuzz_call(cMatrixComplex, rb_intern("alloc"), 2, argv);
  if (NIL_P(matrix)) {
    return Qnil;
  }
  for (i = 0; i < n; i++) {
    for (j = i; j < n; j++) {
      double re = i == j
        ? 2.0 + (double)gsl_fuzz_u8(data, size, offset) / 256.0
        : spd_off(data, size, offset);
      double im = i == j ? 0.0 : spd_off(data, size, offset);
      VALUE z = make_complex_values(re, im);
      VALUE set_argv[3];

      if (NIL_P(z)) {
        continue;
      }
      set_argv[0] = SIZET2NUM(i);
      set_argv[1] = SIZET2NUM(j);
      set_argv[2] = z;
      (void)gsl_fuzz_call(matrix, rb_intern("[]="), 3, set_argv);
      if (i != j) {
        VALUE mirror = make_complex_values(re, -im);
        if (NIL_P(mirror)) {
          continue;
        }
        set_argv[0] = SIZET2NUM(j);
        set_argv[1] = SIZET2NUM(i);
        set_argv[2] = mirror;
        (void)gsl_fuzz_call(matrix, rb_intern("[]="), 3, set_argv);
      }
    }
  }
  return matrix;
}

static void fuzz_permutation(size_t n, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE perm;
  VALUE other;
  VALUE gate;
  VALUE argv[3];

  argv[0] = SIZET2NUM(n);
  perm = gsl_fuzz_call(cPermutation, rb_intern("alloc"), 1, argv);
  if (NIL_P(perm)) {
    return;
  }
  (void)gsl_fuzz_call(perm, rb_intern("init"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("size"), 0, NULL);

  /* Index validation paths: in-range, negative, and past the end. */
  argv[0] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  (void)gsl_fuzz_call(perm, rb_intern("get"), 1, argv);

  /* The value is not range-checked by #set, so it can exceed #size. */
  argv[0] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  argv[1] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  (void)gsl_fuzz_call(perm, rb_intern("set"), 2, argv);

  argv[0] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  argv[1] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  (void)gsl_fuzz_call(perm, rb_intern("swap"), 2, argv);

  (void)gsl_fuzz_call(perm, rb_intern("to_a"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("to_v"), 0, NULL);

  /* These only compare and swap entries, so they are safe on any state. */
  (void)gsl_fuzz_call(perm, rb_intern("next"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("prev"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("reverse"), 0, NULL);

  /* The remaining operations index the permutation by value; an
     out-of-range value reads and writes past the ends of the vectors
     they permute, and a duplicate value loops forever. #valid checks
     the entries through GSL, whose error handler raises for both
     cases; gsl_fuzz_call turns that exception into nil. */
  gate = gsl_fuzz_call(perm, rb_intern("valid"), 0, NULL);
  if (NIL_P(gate) || !RB_INTEGER_TYPE_P(gate) || NUM2INT(gate) != 0) {
    return;
  }

  argv[0] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  (void)gsl_fuzz_call(perm, rb_intern("get"), 1, argv);

  other = build_vector(n, data, size, offset);
  if (!NIL_P(other)) {
    argv[0] = other;
    (void)gsl_fuzz_call(perm, rb_intern("permute_vector"), 1, argv);
    (void)gsl_fuzz_call(perm, rb_intern("permute_vector_inverse"), 1, argv);
    (void)gsl_fuzz_call(other, rb_intern("permute"), 1, &perm);
    (void)gsl_fuzz_call(other, rb_intern("permute_inverse"), 1, &perm);

    argv[0] = perm;
    argv[1] = other;
    (void)gsl_fuzz_call(cPermutation, rb_intern("permute_vector"), 2, argv);
    (void)gsl_fuzz_call(cPermutation, rb_intern("permute_vector_inverse"), 2, argv);
    (void)gsl_fuzz_call(cPermutation, rb_intern("permute"), 2, argv);
    (void)gsl_fuzz_call(cPermutation, rb_intern("permute_inverse"), 2, argv);
  }

  (void)gsl_fuzz_call(perm, rb_intern("inverse"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("linear_to_canonical"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("canonical_to_linear"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("inversions"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("linear_cycles"), 0, NULL);
  (void)gsl_fuzz_call(perm, rb_intern("canonical_cycles"), 0, NULL);

  argv[0] = perm;
  argv[1] = perm;
  (void)gsl_fuzz_call(cPermutation, rb_intern("mul"), 2, argv);
  (void)gsl_fuzz_call(perm, rb_intern("mul"), 2, argv);

  /* Size validation: the vector length must match the permutation. */
  other = build_vector((n + 1) % (MAX_DIM + 1), data, size, offset);
  if (!NIL_P(other)) {
    argv[0] = other;
    (void)gsl_fuzz_call(perm, rb_intern("permute_vector"), 1, argv);
  }
}

static void fuzz_combination(size_t n, size_t k, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE comb;
  VALUE dperm;
  VALUE gate;
  VALUE vec;
  VALUE argv[2];

  argv[0] = SIZET2NUM(n);
  argv[1] = SIZET2NUM(k);
  comb = gsl_fuzz_call(cCombination, rb_intern("alloc"), 2, argv);
  if (NIL_P(comb)) {
    return;
  }

  (void)gsl_fuzz_call(comb, rb_intern("init_first"), 0, NULL);
  (void)gsl_fuzz_call(comb, rb_intern("n"), 0, NULL);
  (void)gsl_fuzz_call(comb, rb_intern("k"), 0, NULL);

  /* #data exposes a k-sized permutation view of the chosen indices. Its
     entries are a valid k-permutation only while they all fall below k,
     as they do right after #init_first, so apply it there first. */
  dperm = gsl_fuzz_call(comb, rb_intern("data"), 0, NULL);
  if (!NIL_P(dperm)) {
    (void)gsl_fuzz_call(dperm, rb_intern("to_a"), 0, NULL);
    gate = gsl_fuzz_call(dperm, rb_intern("valid"), 0, NULL);
    if (!NIL_P(gate) && RB_INTEGER_TYPE_P(gate) && NUM2INT(gate) == 0) {
      vec = build_vector(k, data, size, offset);
      if (!NIL_P(vec)) {
        argv[0] = vec;
        (void)gsl_fuzz_call(dperm, rb_intern("permute_vector"), 1, argv);
        (void)gsl_fuzz_call(dperm, rb_intern("permute_vector_inverse"), 1, argv);
      }
    }
  }

  argv[0] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  (void)gsl_fuzz_call(comb, rb_intern("get"), 1, argv);

  argv[0] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  argv[1] = LONG2NUM(gsl_fuzz_index(data, size, offset));
  (void)gsl_fuzz_call(comb, rb_intern("set"), 2, argv);

  (void)gsl_fuzz_call(comb, rb_intern("valid"), 0, NULL);
  (void)gsl_fuzz_call(comb, rb_intern("valid?"), 0, NULL);
  (void)gsl_fuzz_call(comb, rb_intern("next"), 0, NULL);
  (void)gsl_fuzz_call(comb, rb_intern("prev"), 0, NULL);
  (void)gsl_fuzz_call(comb, rb_intern("clone"), 0, NULL);
  (void)gsl_fuzz_call(comb, rb_intern("equal?"), 1, &comb);
  (void)gsl_fuzz_call(comb, rb_intern("init_last"), 0, NULL);
}

static void fuzz_real_linalg(size_t n, size_t rows, size_t cols,
                             const uint8_t *data, size_t size, size_t *offset)
{
  VALUE sq;
  VALUE rect;
  VALUE b;
  VALUE other;
  VALUE work;
  VALUE work2;
  VALUE parts;
  VALUE lu;
  VALUE perm;
  VALUE sign;
  VALUE q;
  VALUE tau;
  VALUE u;
  VALUE v;
  VALUE s;
  VALUE chol;
  VALUE spd;
  VALUE argv[6];

  sq = build_matrix(n, n, data, size, offset);
  b = build_vector(n, data, size, offset);
  /* Keep the second vector the same length as b so the solve helpers
     take their success path instead of raising a size error. */
  other = build_vector(n, data, size, offset);
  rect = build_matrix(rows, cols, data, size, offset);
  spd = build_spd(n, data, size, offset);

  if (!NIL_P(sq) && !NIL_P(b) && !NIL_P(other) && !NIL_P(spd)) {
    if (n == 0) {
      /* Decompositions accept or reject a 0x0 matrix, but the solve
         routines reach BLAS with a zero leading dimension and abort the
         process, and SV.decomp_jacobi does not return, so stop here. */
      (void)gsl_fuzz_call(sq, rb_intern("LU_decomp"), 0, NULL);
      (void)gsl_fuzz_call(sq, rb_intern("QR_decomp"), 0, NULL);
      (void)gsl_fuzz_call(sq, rb_intern("SV_decomp"), 0, NULL);
      (void)gsl_fuzz_call(sq, rb_intern("SV_decomp_mod"), 0, NULL);
      (void)gsl_fuzz_call(sq, rb_intern("cholesky_decomp"), 0, NULL);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("decomp"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgQR, rb_intern("decomp"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgSV, rb_intern("decomp"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgSV, rb_intern("decomp_mod"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgCholesky, rb_intern("decomp"), 1, &sq);
    } else {
      /* LU decomposition, determinant, and norm paths. */
      parts = gsl_fuzz_call(sq, rb_intern("LU_decomp"), 0, NULL);
      if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 3) {
        lu = rb_ary_entry(parts, 0);
        perm = rb_ary_entry(parts, 1);
        sign = rb_ary_entry(parts, 2);

        /* Singular matrices make the solve and inverse helpers raise,
           and the C wrappers leak the arrays they allocate before the
           GSL call; those helpers run on spd below instead. */
        (void)gsl_fuzz_call(lu, rb_intern("det"), 0, NULL);
        (void)gsl_fuzz_call(lu, rb_intern("lndet"), 0, NULL);

        argv[0] = lu;
        argv[1] = sign;
        (void)gsl_fuzz_call(cLinalgLU, rb_intern("sgndet"), 2, argv);
      }

      /* Matrix-level LU helpers decompose an untagged matrix on the fly. */
      (void)gsl_fuzz_call(sq, rb_intern("LU_det"), 0, NULL);
      (void)gsl_fuzz_call(sq, rb_intern("LU_lndet"), 0, NULL);
      (void)gsl_fuzz_call(sq, rb_intern("LU_sgndet"), 0, NULL);

      (void)gsl_fuzz_call(cLinalgLU, rb_intern("decomp"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("det"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("lndet"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("sgndet"), 1, &sq);

      /* A bang decomposition tags the matrix, so the helper calls on it
         must pass the permutation and sign explicitly. */
      argv[0] = SIZET2NUM(n);
      perm = gsl_fuzz_call(cPermutation, rb_intern("alloc"), 1, argv);
      if (!NIL_P(perm)) {
        (void)gsl_fuzz_call(perm, rb_intern("init"), 0, NULL);
        argv[0] = perm;
        (void)gsl_fuzz_call(sq, rb_intern("LU_decomp"), 1, argv);
        work2 = gsl_fuzz_call(sq, rb_intern("clone"), 0, NULL);
        if (!NIL_P(work2)) {
          argv[0] = perm;
          sign = gsl_fuzz_call(work2, rb_intern("LU_decomp!"), 1, argv);
          if (!NIL_P(sign)) {
            argv[0] = sign;
            (void)gsl_fuzz_call(work2, rb_intern("LU_det"), 1, argv);
            (void)gsl_fuzz_call(work2, rb_intern("LU_lndet"), 0, NULL);
            argv[0] = sign;
            (void)gsl_fuzz_call(work2, rb_intern("LU_sgndet"), 1, argv);
          }
        }
        /* The zero-argument bang form allocates its own permutation and
           returns it alongside the sign. */
        work2 = gsl_fuzz_call(sq, rb_intern("clone"), 0, NULL);
        if (!NIL_P(work2)) {
          parts = gsl_fuzz_call(work2, rb_intern("LU_decomp!"), 0, NULL);
          if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 2) {
            argv[0] = rb_ary_entry(parts, 1);
            (void)gsl_fuzz_call(work2, rb_intern("LU_sgndet"), 1, argv);
          }
        }
      }

      /* QR decomposition, unpack, and the Q^T Q vector products. */
      parts = gsl_fuzz_call(sq, rb_intern("QR_decomp"), 0, NULL);
      if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 2) {
        q = rb_ary_entry(parts, 0);
        tau = rb_ary_entry(parts, 1);

        argv[0] = tau;
        argv[1] = b;
        (void)gsl_fuzz_call(q, rb_intern("solve"), 2, argv);
        argv[0] = tau;
        argv[1] = other;
        (void)gsl_fuzz_call(q, rb_intern("solve"), 2, argv);

        work = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
        if (!NIL_P(work)) {
          argv[0] = tau;
          argv[1] = work;
          (void)gsl_fuzz_call(q, rb_intern("svx"), 2, argv);
        }
        argv[0] = tau;
        argv[1] = b;
        (void)gsl_fuzz_call(q, rb_intern("lssolve"), 2, argv);

        argv[0] = tau;
        (void)gsl_fuzz_call(q, rb_intern("unpack"), 1, argv);

        argv[0] = q;
        argv[1] = tau;
        argv[2] = b;
        (void)gsl_fuzz_call(cLinalgQR, rb_intern("Qvec"), 3, argv);
        argv[2] = other;
        (void)gsl_fuzz_call(cLinalgQR, rb_intern("QTvec"), 3, argv);

        argv[0] = q;
        argv[1] = b;
        (void)gsl_fuzz_call(cLinalgQR, rb_intern("Rsolve"), 2, argv);
        argv[0] = q;
        argv[1] = other;
        (void)gsl_fuzz_call(cLinalgQR, rb_intern("Rsolve"), 2, argv);
      }

      /* QR helpers on an untagged matrix decompose it on the fly. */
      (void)gsl_fuzz_call(sq, rb_intern("QR_solve"), 1, &b);
      (void)gsl_fuzz_call(sq, rb_intern("QR_solve"), 1, &other);
      work = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
      if (!NIL_P(work)) {
        (void)gsl_fuzz_call(sq, rb_intern("QR_svx"), 1, &work);
      }
      (void)gsl_fuzz_call(sq, rb_intern("QR_lssolve"), 1, &b);
      (void)gsl_fuzz_call(sq, rb_intern("QR_Rsolve"), 1, &b);

      /* A bang QR decomposition tags the matrix and returns the tau
         vector that the helper calls on it need as the first argument. */
      work = gsl_fuzz_call(sq, rb_intern("clone"), 0, NULL);
      if (!NIL_P(work)) {
        tau = gsl_fuzz_call(cLinalgQR, rb_intern("decomp!"), 1, &work);
        if (!NIL_P(tau)) {
          argv[0] = tau;
          argv[1] = b;
          (void)gsl_fuzz_call(work, rb_intern("solve"), 2, argv);
          argv[0] = tau;
          argv[1] = other;
          (void)gsl_fuzz_call(work, rb_intern("solve"), 2, argv);
          work2 = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
          if (!NIL_P(work2)) {
            argv[0] = tau;
            argv[1] = work2;
            (void)gsl_fuzz_call(work, rb_intern("svx"), 2, argv);
          }
          argv[0] = tau;
          argv[1] = b;
          (void)gsl_fuzz_call(work, rb_intern("lssolve"), 2, argv);
          argv[0] = b;
          (void)gsl_fuzz_call(work, rb_intern("Rsolve"), 1, argv);
          argv[0] = work;
          argv[1] = tau;
          (void)gsl_fuzz_call(cLinalgQR, rb_intern("unpack"), 2, argv);
          argv[0] = work;
          argv[1] = b;
          (void)gsl_fuzz_call(cLinalgQR, rb_intern("Rsolve"), 2, argv);
          argv[0] = work;
          argv[1] = tau;
          argv[2] = b;
          (void)gsl_fuzz_call(cLinalgQR, rb_intern("Qvec"), 3, argv);
          argv[2] = other;
          (void)gsl_fuzz_call(cLinalgQR, rb_intern("QTvec"), 3, argv);
        }
      }

      /* Singular value decompositions and the least-squares solve. */
      parts = gsl_fuzz_call(sq, rb_intern("SV_decomp"), 0, NULL);
      if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 3) {
        u = rb_ary_entry(parts, 0);
        v = rb_ary_entry(parts, 1);
        s = rb_ary_entry(parts, 2);
        argv[0] = u;
        argv[1] = v;
        argv[2] = s;
        argv[3] = b;
        (void)gsl_fuzz_call(cLinalgSV, rb_intern("solve"), 4, argv);
        argv[3] = other;
        (void)gsl_fuzz_call(cLinalgSV, rb_intern("solve"), 4, argv);
      }
      (void)gsl_fuzz_call(sq, rb_intern("SV_solve"), 1, &b);
      (void)gsl_fuzz_call(sq, rb_intern("SV_solve"), 1, &other);

      parts = gsl_fuzz_call(sq, rb_intern("SV_decomp_jacobi"), 0, NULL);
      if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 3) {
        argv[0] = rb_ary_entry(parts, 0);
        argv[1] = rb_ary_entry(parts, 1);
        argv[2] = rb_ary_entry(parts, 2);
        argv[3] = b;
        (void)gsl_fuzz_call(cLinalgSV, rb_intern("solve"), 4, argv);
      }
      parts = gsl_fuzz_call(sq, rb_intern("SV_decomp_mod"), 0, NULL);
      if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 3) {
        argv[0] = rb_ary_entry(parts, 0);
        argv[1] = rb_ary_entry(parts, 1);
        argv[2] = rb_ary_entry(parts, 2);
        argv[3] = b;
        (void)gsl_fuzz_call(cLinalgSV, rb_intern("solve"), 4, argv);
      }
      (void)gsl_fuzz_call(cLinalgSV, rb_intern("decomp"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgSV, rb_intern("decomp_jacobi"), 1, &sq);
      (void)gsl_fuzz_call(cLinalgSV, rb_intern("decomp_mod"), 1, &sq);

      /* The solve, svx, and invert helpers raise on singular matrices and
         the wrappers leak what they allocated before the GSL call, so
         they exercise the success path on spd, which is nonsingular. */
      parts = gsl_fuzz_call(spd, rb_intern("LU_decomp"), 0, NULL);
      if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 3) {
        lu = rb_ary_entry(parts, 0);
        perm = rb_ary_entry(parts, 1);
        sign = rb_ary_entry(parts, 2);

        argv[0] = perm;
        argv[1] = b;
        (void)gsl_fuzz_call(lu, rb_intern("solve"), 2, argv);
        argv[0] = perm;
        argv[1] = other;
        (void)gsl_fuzz_call(lu, rb_intern("solve"), 2, argv);
        work = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
        if (!NIL_P(work)) {
          argv[0] = perm;
          argv[1] = work;
          (void)gsl_fuzz_call(lu, rb_intern("svx"), 2, argv);
        }
        argv[0] = perm;
        (void)gsl_fuzz_call(lu, rb_intern("invert"), 1, argv);
        argv[0] = lu;
        argv[1] = sign;
        (void)gsl_fuzz_call(cLinalgLU, rb_intern("sgndet"), 2, argv);
      }
      (void)gsl_fuzz_call(spd, rb_intern("LU_solve"), 1, &b);
      (void)gsl_fuzz_call(spd, rb_intern("LU_solve"), 1, &other);
      work = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
      if (!NIL_P(work)) {
        (void)gsl_fuzz_call(spd, rb_intern("LU_svx"), 1, &work);
      }
      (void)gsl_fuzz_call(spd, rb_intern("LU_invert"), 0, NULL);
      (void)gsl_fuzz_call(spd, rb_intern("LU_det"), 0, NULL);
      (void)gsl_fuzz_call(spd, rb_intern("LU_lndet"), 0, NULL);
      (void)gsl_fuzz_call(spd, rb_intern("LU_sgndet"), 0, NULL);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("decomp"), 1, &spd);
      argv[0] = spd;
      argv[1] = b;
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("solve"), 2, argv);
      argv[1] = other;
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("solve"), 2, argv);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("det"), 1, &spd);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("lndet"), 1, &spd);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("sgndet"), 1, &spd);
      (void)gsl_fuzz_call(cLinalgLU, rb_intern("invert"), 1, &spd);

      argv[0] = SIZET2NUM(n);
      perm = gsl_fuzz_call(cPermutation, rb_intern("alloc"), 1, argv);
      if (!NIL_P(perm)) {
        (void)gsl_fuzz_call(perm, rb_intern("init"), 0, NULL);
        work = gsl_fuzz_call(spd, rb_intern("clone"), 0, NULL);
        if (!NIL_P(work)) {
          argv[0] = perm;
          sign = gsl_fuzz_call(work, rb_intern("LU_decomp!"), 1, argv);
          if (!NIL_P(sign)) {
            argv[0] = perm;
            argv[1] = b;
            (void)gsl_fuzz_call(work, rb_intern("LU_solve"), 2, argv);
            argv[0] = perm;
            argv[1] = other;
            (void)gsl_fuzz_call(work, rb_intern("LU_solve"), 2, argv);
            work2 = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
            if (!NIL_P(work2)) {
              argv[0] = perm;
              argv[1] = work2;
              (void)gsl_fuzz_call(work, rb_intern("LU_svx"), 2, argv);
            }
            argv[0] = perm;
            (void)gsl_fuzz_call(work, rb_intern("LU_invert"), 1, argv);
            argv[0] = sign;
            (void)gsl_fuzz_call(work, rb_intern("LU_det"), 1, argv);
            (void)gsl_fuzz_call(work, rb_intern("LU_lndet"), 0, NULL);
            argv[0] = sign;
            (void)gsl_fuzz_call(work, rb_intern("LU_sgndet"), 1, argv);
          }
        }
      }
      work = gsl_fuzz_call(spd, rb_intern("clone"), 0, NULL);
      if (!NIL_P(work)) {
        parts = gsl_fuzz_call(work, rb_intern("LU_decomp!"), 0, NULL);
        if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 2) {
          perm = rb_ary_entry(parts, 0);
          sign = rb_ary_entry(parts, 1);
          argv[0] = perm;
          argv[1] = b;
          (void)gsl_fuzz_call(work, rb_intern("LU_solve"), 2, argv);
          work2 = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
          if (!NIL_P(work2)) {
            argv[0] = perm;
            argv[1] = work2;
            (void)gsl_fuzz_call(work, rb_intern("LU_svx"), 2, argv);
          }
          argv[0] = perm;
          (void)gsl_fuzz_call(work, rb_intern("LU_invert"), 1, argv);
          argv[0] = sign;
          (void)gsl_fuzz_call(work, rb_intern("LU_det"), 1, argv);
        }
      }

      /* Cholesky decomposition and its solve/invert helpers. */
      chol = gsl_fuzz_call(spd, rb_intern("cholesky_decomp"), 0, NULL);
      if (!NIL_P(chol)) {
        (void)gsl_fuzz_call(chol, rb_intern("cholesky_solve"), 1, &b);
        (void)gsl_fuzz_call(chol, rb_intern("cholesky_solve"), 1, &other);
        (void)gsl_fuzz_call(chol, rb_intern("solve"), 1, &b);
        work = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
        if (!NIL_P(work)) {
          (void)gsl_fuzz_call(chol, rb_intern("cholesky_svx"), 1, &work);
        }
        argv[0] = chol;
        argv[1] = b;
        (void)gsl_fuzz_call(cLinalgCholesky, rb_intern("svx"), 2, argv);
      }
      argv[0] = spd;
      argv[1] = b;
      (void)gsl_fuzz_call(cLinalgCholesky, rb_intern("solve"), 2, argv);
      argv[0] = spd;
      argv[1] = other;
      (void)gsl_fuzz_call(cLinalgCholesky, rb_intern("solve"), 2, argv);
      (void)gsl_fuzz_call(cLinalgCholesky, rb_intern("decomp"), 1, &spd);
      (void)gsl_fuzz_call(spd, rb_intern("cholesky_solve"), 1, &b);
      (void)gsl_fuzz_call(spd, rb_intern("cholesky_solve"), 1, &other);
      work2 = gsl_fuzz_call(b, rb_intern("clone"), 0, NULL);
      if (!NIL_P(work2)) {
        (void)gsl_fuzz_call(spd, rb_intern("cholesky_svx"), 1, &work2);
      }
    }
  }

  /* Rectangular decompositions mostly reach shape errors; a selector
     residue keeps them in the corpus without doing that every input. */
  if (!NIL_P(rect) && rows > 0 && cols > 0 && rows != cols
      && ((n + rows + cols) % 7) == 0) {
    (void)gsl_fuzz_call(rect, rb_intern("LU_decomp"), 0, NULL);
    (void)gsl_fuzz_call(rect, rb_intern("QR_decomp"), 0, NULL);
    (void)gsl_fuzz_call(rect, rb_intern("SV_decomp"), 0, NULL);
    (void)gsl_fuzz_call(rect, rb_intern("cholesky_decomp"), 0, NULL);
    (void)gsl_fuzz_call(cLinalgLU, rb_intern("decomp"), 1, &rect);
    (void)gsl_fuzz_call(cLinalgQR, rb_intern("decomp"), 1, &rect);
    (void)gsl_fuzz_call(cLinalgSV, rb_intern("decomp"), 1, &rect);
    (void)gsl_fuzz_call(cLinalgCholesky, rb_intern("decomp"), 1, &rect);
  }
}

static void fuzz_complex_linalg(size_t n, const uint8_t *data, size_t size, size_t *offset)
{
  VALUE cm;
  VALUE cb;
  VALUE work;
  VALUE work2;
  VALUE parts;
  VALUE clu;
  VALUE cperm;
  VALUE csign;
  VALUE chol;
  VALUE cspd;
  VALUE argv[4];

  cm = build_complex_matrix(n, n, data, size, offset);
  cb = build_complex_vector(n, data, size, offset);
  if (NIL_P(cm) || NIL_P(cb)) {
    return;
  }

  if (n == 0) {
    /* See fuzz_real_linalg: decomp-only at 0x0. */
    (void)gsl_fuzz_call(cm, rb_intern("LU_decomp"), 0, NULL);
    (void)gsl_fuzz_call(cm, rb_intern("LU_decomp!"), 0, NULL);
    (void)gsl_fuzz_call(cm, rb_intern("cholesky_decomp"), 0, NULL);
    (void)gsl_fuzz_call(cComplexLU, rb_intern("decomp"), 1, &cm);
    (void)gsl_fuzz_call(cComplexLU, rb_intern("decomp!"), 1, &cm);
    (void)gsl_fuzz_call(cComplexCholesky, rb_intern("decomp"), 1, &cm);
    return;
  }

  cspd = build_complex_spd(n, data, size, offset);
  if (NIL_P(cspd)) {
    return;
  }

  parts = gsl_fuzz_call(cm, rb_intern("LU_decomp"), 0, NULL);
  if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 3) {
    clu = rb_ary_entry(parts, 0);
    cperm = rb_ary_entry(parts, 1);
    csign = rb_ary_entry(parts, 2);

    /* Singular matrices make the solve and inverse helpers raise,
       and the C wrappers leak the arrays they allocate before the GSL
       call; those helpers run on cspd below instead. */
    argv[0] = csign;
    (void)gsl_fuzz_call(clu, rb_intern("det"), 1, argv);
    (void)gsl_fuzz_call(clu, rb_intern("lndet"), 0, NULL);

    argv[0] = clu;
    argv[1] = csign;
    (void)gsl_fuzz_call(cComplexLU, rb_intern("sgndet"), 2, argv);

    (void)gsl_fuzz_call(cm, rb_intern("LU_det"), 0, NULL);
    (void)gsl_fuzz_call(cm, rb_intern("LU_lndet"), 0, NULL);
    (void)gsl_fuzz_call(cm, rb_intern("LU_sgndet"), 0, NULL);
    (void)gsl_fuzz_call(cComplexLU, rb_intern("det"), 1, &cm);
    (void)gsl_fuzz_call(cComplexLU, rb_intern("lndet"), 1, &cm);
    (void)gsl_fuzz_call(cComplexLU, rb_intern("sgndet"), 1, &cm);
  }

  /* A bang decomposition tags the matrix and returns [perm, sign]. */
  work = gsl_fuzz_call(cm, rb_intern("clone"), 0, NULL);
  if (!NIL_P(work)) {
    parts = gsl_fuzz_call(work, rb_intern("LU_decomp!"), 0, NULL);
    if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 2) {
      cperm = rb_ary_entry(parts, 0);
      csign = rb_ary_entry(parts, 1);
      argv[0] = csign;
      (void)gsl_fuzz_call(work, rb_intern("LU_det"), 1, argv);
      (void)gsl_fuzz_call(work, rb_intern("LU_lndet"), 0, NULL);
      argv[0] = csign;
      (void)gsl_fuzz_call(work, rb_intern("LU_sgndet"), 1, argv);
    }
  }

  /* Solve, svx, and invert helpers for the input-derived Hermitian
     positive-definite matrix, whose LU decomposition is nonsingular. */
  parts = gsl_fuzz_call(cspd, rb_intern("LU_decomp"), 0, NULL);
  if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 3) {
    clu = rb_ary_entry(parts, 0);
    cperm = rb_ary_entry(parts, 1);
    csign = rb_ary_entry(parts, 2);

    argv[0] = cperm;
    argv[1] = cb;
    (void)gsl_fuzz_call(clu, rb_intern("solve"), 2, argv);
    work = gsl_fuzz_call(cb, rb_intern("clone"), 0, NULL);
    if (!NIL_P(work)) {
      argv[0] = cperm;
      argv[1] = work;
      (void)gsl_fuzz_call(clu, rb_intern("svx"), 2, argv);
    }
    argv[0] = cperm;
    (void)gsl_fuzz_call(clu, rb_intern("invert"), 1, argv);
    argv[0] = clu;
    argv[1] = csign;
    (void)gsl_fuzz_call(cComplexLU, rb_intern("sgndet"), 2, argv);
  }
  (void)gsl_fuzz_call(cspd, rb_intern("LU_solve"), 1, &cb);
  (void)gsl_fuzz_call(cspd, rb_intern("LU_invert"), 0, NULL);
  (void)gsl_fuzz_call(cspd, rb_intern("LU_det"), 0, NULL);
  (void)gsl_fuzz_call(cspd, rb_intern("LU_lndet"), 0, NULL);
  (void)gsl_fuzz_call(cspd, rb_intern("LU_sgndet"), 0, NULL);
  (void)gsl_fuzz_call(cComplexLU, rb_intern("decomp"), 1, &cspd);
  (void)gsl_fuzz_call(cComplexLU, rb_intern("det"), 1, &cspd);
  (void)gsl_fuzz_call(cComplexLU, rb_intern("lndet"), 1, &cspd);
  (void)gsl_fuzz_call(cComplexLU, rb_intern("sgndet"), 1, &cspd);
  (void)gsl_fuzz_call(cComplexLU, rb_intern("invert"), 1, &cspd);

  argv[0] = SIZET2NUM(n);
  cperm = gsl_fuzz_call(cPermutation, rb_intern("alloc"), 1, argv);
  if (!NIL_P(cperm)) {
    (void)gsl_fuzz_call(cperm, rb_intern("init"), 0, NULL);
    work = gsl_fuzz_call(cspd, rb_intern("clone"), 0, NULL);
    if (!NIL_P(work)) {
      argv[0] = cperm;
      csign = gsl_fuzz_call(work, rb_intern("LU_decomp!"), 1, argv);
      if (!NIL_P(csign)) {
        argv[0] = cperm;
        argv[1] = cb;
        (void)gsl_fuzz_call(work, rb_intern("LU_solve"), 2, argv);
        work2 = gsl_fuzz_call(cb, rb_intern("clone"), 0, NULL);
        if (!NIL_P(work2)) {
          argv[0] = cperm;
          argv[1] = work2;
          (void)gsl_fuzz_call(work, rb_intern("LU_svx"), 2, argv);
        }
        argv[0] = cperm;
        (void)gsl_fuzz_call(work, rb_intern("LU_invert"), 1, argv);
        argv[0] = csign;
        (void)gsl_fuzz_call(work, rb_intern("LU_det"), 1, argv);
      }
    }
  }
  work = gsl_fuzz_call(cspd, rb_intern("clone"), 0, NULL);
  if (!NIL_P(work)) {
    parts = gsl_fuzz_call(work, rb_intern("LU_decomp!"), 0, NULL);
    if (!NIL_P(parts) && RB_TYPE_P(parts, T_ARRAY) && RARRAY_LEN(parts) == 2) {
      cperm = rb_ary_entry(parts, 0);
      csign = rb_ary_entry(parts, 1);
      argv[0] = cperm;
      argv[1] = cb;
      (void)gsl_fuzz_call(work, rb_intern("LU_solve"), 2, argv);
      work2 = gsl_fuzz_call(cb, rb_intern("clone"), 0, NULL);
      if (!NIL_P(work2)) {
        argv[0] = cperm;
        argv[1] = work2;
        (void)gsl_fuzz_call(work, rb_intern("LU_svx"), 2, argv);
      }
      argv[0] = cperm;
      (void)gsl_fuzz_call(work, rb_intern("LU_invert"), 1, argv);
      argv[0] = csign;
      (void)gsl_fuzz_call(work, rb_intern("LU_det"), 1, argv);
    }
  }

  /* Complex Cholesky on the Hermitian positive-definite matrix. */
  parts = gsl_fuzz_call(cspd, rb_intern("cholesky_decomp"), 0, NULL);
  if (!NIL_P(parts)) {
    chol = parts;
    (void)gsl_fuzz_call(chol, rb_intern("cholesky_solve"), 1, &cb);
    work = gsl_fuzz_call(cb, rb_intern("clone"), 0, NULL);
    if (!NIL_P(work)) {
      (void)gsl_fuzz_call(chol, rb_intern("cholesky_svx"), 1, &work);
      argv[0] = chol;
      argv[1] = work;
      (void)gsl_fuzz_call(cComplexCholesky, rb_intern("svx"), 2, argv);
    }
  }
  argv[0] = cspd;
  argv[1] = cb;
  (void)gsl_fuzz_call(cComplexCholesky, rb_intern("solve"), 2, argv);
  (void)gsl_fuzz_call(cComplexCholesky, rb_intern("decomp"), 1, &cspd);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  size_t offset = 0;
  size_t n;
  size_t rows;
  size_t cols;
  size_t pn;
  size_t cn;
  size_t ck;

  if (!gsl_fuzz_ruby_ready() || size < 1) {
    return 0;
  }

  n = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  rows = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  cols = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  pn = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  cn = gsl_fuzz_dim(data, size, &offset, MAX_DIM);
  ck = gsl_fuzz_dim(data, size, &offset, MAX_DIM);

  fuzz_permutation(pn, data, size, &offset);
  fuzz_combination(cn, ck, data, size, &offset);
  fuzz_real_linalg(n, rows, cols, data, size, &offset);
  fuzz_complex_linalg(n, data, size, &offset);

  gsl_fuzz_reset();
  return 0;
}