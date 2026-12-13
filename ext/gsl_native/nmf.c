/**
 * NMF: Non-Negative Matrix Factorization
 *
 * Written by Roman Shterenzon
 * (Slightly modified by Y.Tsunesada: just added "const" qualifiers etc.)
 */

#include <math.h>
#include <gsl/gsl_matrix.h>
#include <gsl/gsl_blas.h> /* for multiplication */
#include <gsl/gsl_errno.h>
#include <gsl/gsl_rng.h>

#define THRESH 0.000001
#define MAXITER 1000
#define NMF_SEED 0

#undef DEBUG

#define mm(a, b) gsl_matrix_mult(a, b)
//gsl_matrix * gsl_matrix_mult(gsl_matrix *a, gsl_matrix *b)
gsl_matrix * gsl_matrix_mult(const gsl_matrix *a, const gsl_matrix *b)
{
  gsl_matrix *c;
  c = gsl_matrix_alloc(a->size1, b->size2);

  gsl_blas_dgemm(CblasNoTrans, CblasNoTrans, 1.0, a, b, 0.0, c);
  return c;
}

// pretty print
//void pp(gsl_matrix *m)
void pp(const gsl_matrix *m)
{
  int r, c;

  for(r = 0; r < (int) m->size1; r++) {
    for(c = 0; c < (int) m->size2; c++) {
      printf(" %.2f", gsl_matrix_get(m, r, c));
    }
    printf("\n");
  }
}

/* Returns a distance cost */
//double difcost(gsl_matrix *a, gsl_matrix *b)
double difcost(const gsl_matrix *a, const gsl_matrix *b)
{
  int i, j;
  double dif = 0, d;

  for (i = 0; i < (int) a->size1; i++)
  {
    for (j = 0; j < (int) a->size2; j++)
    {
      d = gsl_matrix_get(a, i, j) - gsl_matrix_get(b, i, j);
      dif += d*d;
      //      dif += pow(gsl_matrix_get(a, i, j) - gsl_matrix_get(b, i, j), 2);
    }
  }
  return dif;
}

/*
 * Fills m with values drawn uniformly from (min, min + range). The values are
 * continuous and never zero: an entry that starts at zero stays zero under
 * the multiplicative updates, and integer or repeated starting values can
 * make two columns of W (and the matching rows of H) equal, which the
 * updates never separate again, so the factorization gets stuck at a
 * lower rank.
 */
static void initmatrix(gsl_matrix *m, double min, double range, gsl_rng *r)
{
  size_t i, j;

  for (i = 0; i < m->size1; i++)
  {
    for (j = 0; j < m->size2; j++)
    {
      gsl_matrix_set(m, i, j, min + range * gsl_rng_uniform_pos(r));
    }
  }
}

/*
 * x = x .* num ./ den, leaving x unchanged where den is zero. For these
 * updates a zero den means x is already zero or has no effect on W*H, so
 * skipping it only avoids the NaN that 0/0 or 0*inf would give.
 */
static void mul_div_elements(gsl_matrix *x, const gsl_matrix *num, const gsl_matrix *den)
{
  size_t i, j;
  double d;

  for (i = 0; i < x->size1; i++)
  {
    for (j = 0; j < x->size2; j++)
    {
      d = gsl_matrix_get(den, i, j);
      if (d > 0)
      {
        gsl_matrix_set(x, i, j, gsl_matrix_get(x, i, j) * gsl_matrix_get(num, i, j) / d);
      }
    }
  }
}

static double update(const gsl_matrix *v, gsl_matrix *w, gsl_matrix *h)
{
  double dist = 0;
  gsl_matrix *wt = NULL, *ht = NULL, *wh = NULL;
  gsl_matrix *w_h = NULL, *wt_w = NULL;
  gsl_matrix *wt_v = NULL;
  gsl_matrix *v_ht = NULL, *wt_w_h = NULL, *w_h_ht = NULL;

  wt = gsl_matrix_alloc(w->size2, w->size1);
  gsl_matrix_transpose_memcpy(wt, w);
  ht = gsl_matrix_alloc(h->size2, h->size1);
  gsl_matrix_transpose_memcpy(ht, h);

  // wt * v
  wt_v = mm(wt, v);

  // wt * w * h
  wt_w = mm(wt, w);
  wt_w_h = mm(wt_w, h);
  gsl_matrix_free(wt_w);

  // h = h.mul_elements(wt * v).div_elements(wt * w * h)
  mul_div_elements(h, wt_v, wt_w_h);
  gsl_matrix_free(wt_v);
  gsl_matrix_free(wt_w_h);

  // v * ht
  v_ht = mm(v, ht);

  // w * h * ht
  w_h = mm(w, h);
  w_h_ht = mm(w_h, ht);
  gsl_matrix_free(w_h);

  // w = w.mul_elements(v * ht).div_elements(w * h * ht)
  mul_div_elements(w, v_ht, w_h_ht);
  gsl_matrix_free(v_ht);
  gsl_matrix_free(w_h_ht);

  gsl_matrix_free(wt);
  gsl_matrix_free(ht);

  wh = mm(w, h);
  dist = difcost(v, wh);
  gsl_matrix_free(wh);

  // w and h were modified in place
  return dist;
}

/*
 * Runs the multiplicative updates from a start drawn with the given seed.
 * V must be non-negative.
 */
static int nmf_from_seed(const gsl_matrix *v, int cols, gsl_matrix **w, gsl_matrix **h,
                         unsigned long seed, int maxiter)
{
  double dist = 1;
  int iter = 1;
  double min, max;
  gsl_rng *r;

  *w = NULL;
  *h = NULL;

  gsl_matrix_minmax(v, &min, &max);
  if (min < 0) return GSL_EDOM;
  if (max <= 0) max = 1; /* V is all zeros: any positive start converges to 0 */

  r = gsl_rng_alloc(gsl_rng_mt19937);
  gsl_rng_set(r, seed);

  *w = gsl_matrix_alloc(v->size1, cols);
  initmatrix(*w, min, max/2, r); // the multiplicative rules tend to increase w

  *h = gsl_matrix_alloc(cols, v->size2);
  initmatrix(*h, min, max, r);

  gsl_rng_free(r);

  while(dist >= THRESH && iter < maxiter)
  {
    dist = update(v, *w, *h);
#ifdef DEBUG
    printf("Iteration: %d, distance: %f\n", iter, dist);
    printf("\nw:\n");
    pp(*w);
    printf("\nh:\n");
    pp(*h);
    printf("\n");
#endif
    iter++;
  }
  return GSL_SUCCESS;
}

/*
 * The main thing - compute the nmf. The start is drawn from a fixed seed,
 * so the same V and cols always give the same W and H. Returns GSL_EDOM,
 * with *w and *h set to NULL, when V has a negative entry.
 */
int gsl_matrix_nmf(const gsl_matrix *v, int cols, gsl_matrix **w, gsl_matrix **h)
{
  return nmf_from_seed(v, cols, w, h, NMF_SEED, MAXITER);
}
