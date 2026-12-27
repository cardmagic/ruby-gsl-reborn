#ifndef GSL_EMBED_H
#define GSL_EMBED_H

#include <ruby.h>
#include <stddef.h>
#include <stdint.h>

void Init_gsl_native(void);

int gsl_fuzz_ruby_ready(void);
void gsl_fuzz_ruby_init(int *argc, char ***argv);

VALUE gsl_fuzz_keep(VALUE obj);
void gsl_fuzz_reset(void);
void gsl_fuzz_close_temp_fds(void);

VALUE gsl_fuzz_call(VALUE recv, ID mid, int argc, const VALUE *argv);
VALUE gsl_fuzz_class(const char *path);

int gsl_fuzz_write_temp(const uint8_t *data, size_t size, char *path, size_t path_len);
void gsl_fuzz_unlink(const char *path);

uint8_t gsl_fuzz_u8(const uint8_t *data, size_t size, size_t *offset);
size_t gsl_fuzz_dim(const uint8_t *data, size_t size, size_t *offset, size_t max_dim);
long gsl_fuzz_index(const uint8_t *data, size_t size, size_t *offset);
double gsl_fuzz_double(const uint8_t *data, size_t size, size_t *offset);

#endif
