#ifndef RB_GSL_MULTIFIT_H
#define RB_GSL_MULTIFIT_H

#include <gsl/gsl_multifit_nlin.h>

static inline int
rb_gsl_multifit_fdfsolver_jac(gsl_multifit_fdfsolver *s, gsl_matrix *J)
{
  if (s->f->size != J->size1 || s->x->size != J->size2)
    GSL_ERROR("Jacobian dimensions do not match solver", GSL_EBADLEN);
  return (s->type->jac)(s->state, J);
}

#endif
