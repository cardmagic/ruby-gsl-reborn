/*
 * Shared helpers for libFuzzer targets that embed Ruby and call into
 * the gsl_native C extension.
 */

#include "gsl_embed.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int ruby_ready = 0;
static VALUE fuzz_keep = Qnil;

static VALUE protect_funcall(VALUE args)
{
  VALUE recv = rb_ary_entry(args, 0);
  VALUE mid = rb_ary_entry(args, 1);
  VALUE argv = rb_ary_entry(args, 2);
  long argc = RARRAY_LEN(argv);
  VALUE *ptr = argc > 0 ? RARRAY_PTR(argv) : NULL;
  return rb_funcallv(recv, SYM2ID(mid), (int)argc, ptr);
}

int gsl_fuzz_ruby_ready(void)
{
  return ruby_ready;
}

void gsl_fuzz_ruby_init(int *argc, char ***argv)
{
  ruby_sysinit(argc, argv);
  {
    RUBY_INIT_STACK;
    ruby_init();
  }
  ruby_init_loadpath();
  ruby_script("gsl_native_fuzzer");
  Init_gsl_native();
  fuzz_keep = rb_ary_new();
  rb_gc_register_address(&fuzz_keep);
  ruby_ready = 1;
}

VALUE gsl_fuzz_keep(VALUE obj)
{
  if (!NIL_P(obj) && !NIL_P(fuzz_keep)) {
    rb_ary_push(fuzz_keep, obj);
  }
  return obj;
}

void gsl_fuzz_close_temp_fds(void)
{
  DIR *dir;
  struct dirent *ent;
  int dir_fd;

  /* Vector/matrix/histogram fscanf and fread open a path with fopen and
     skip fclose when the GSL error handler raises. Close those leftover
     descriptors so a long fuzz session does not exhaust the process. */
  dir = opendir("/proc/self/fd");
  if (!dir) {
    return;
  }
  dir_fd = dirfd(dir);
  while ((ent = readdir(dir)) != NULL) {
    char linkpath[64];
    char target[256];
    ssize_t n;
    int fd;

    if (ent->d_name[0] < '0' || ent->d_name[0] > '9') {
      continue;
    }
    fd = atoi(ent->d_name);
    if (fd == dir_fd) {
      continue;
    }
    snprintf(linkpath, sizeof(linkpath), "/proc/self/fd/%d", fd);
    n = readlink(linkpath, target, sizeof(target) - 1);
    if (n < 0) {
      continue;
    }
    target[n] = '\0';
    if (strstr(target, "/tmp/gsl_fuzz_") != NULL) {
      close(fd);
    }
  }
  closedir(dir);
}

void gsl_fuzz_reset(void)
{
  gsl_fuzz_close_temp_fds();
  if (!NIL_P(fuzz_keep)) {
    rb_ary_clear(fuzz_keep);
  }
  rb_gc();
}

VALUE gsl_fuzz_call(VALUE recv, ID mid, int argc, const VALUE *argv)
{
  VALUE args = rb_ary_new_from_args(3, recv, ID2SYM(mid),
                                    rb_ary_new_from_values(argc, argv));
  int state = 0;
  VALUE result = rb_protect(protect_funcall, args, &state);
  if (state) {
    rb_set_errinfo(Qnil);
    return Qnil;
  }
  return gsl_fuzz_keep(result);
}

static VALUE path2class_wrap(VALUE path)
{
  return rb_path2class((const char *)path);
}

VALUE gsl_fuzz_class(const char *path)
{
  int state = 0;
  VALUE klass = rb_protect(path2class_wrap, (VALUE)path, &state);
  if (state) {
    rb_set_errinfo(Qnil);
    return Qnil;
  }
  return klass;
}

int gsl_fuzz_write_temp(const uint8_t *data, size_t size, char *path, size_t path_len)
{
  int fd;
  ssize_t written;
  size_t offset = 0;

  if (path_len < 20) {
    return -1;
  }
  snprintf(path, path_len, "/tmp/gsl_fuzz_XXXXXX");
  fd = mkstemp(path);
  if (fd < 0) {
    return -1;
  }
  while (offset < size) {
    written = write(fd, data + offset, size - offset);
    if (written <= 0) {
      close(fd);
      unlink(path);
      return -1;
    }
    offset += (size_t)written;
  }
  close(fd);
  return 0;
}

void gsl_fuzz_unlink(const char *path)
{
  if (path && path[0]) {
    unlink(path);
  }
}

uint8_t gsl_fuzz_u8(const uint8_t *data, size_t size, size_t *offset)
{
  if (*offset >= size) {
    return 0;
  }
  return data[(*offset)++];
}

size_t gsl_fuzz_dim(const uint8_t *data, size_t size, size_t *offset, size_t max_dim)
{
  uint8_t raw = gsl_fuzz_u8(data, size, offset);
  if (max_dim == 0) {
    return 0;
  }
  return (size_t)(raw % (max_dim + 1));
}

long gsl_fuzz_index(const uint8_t *data, size_t size, size_t *offset)
{
  uint8_t raw = gsl_fuzz_u8(data, size, offset);
  /* Mix in-range, negative, and oversized indices so bounds checks run. */
  if (raw < 200) {
    return (long)(raw % 16);
  }
  if (raw < 228) {
    return -(long)((raw % 8) + 1);
  }
  return (long)raw + 64;
}

double gsl_fuzz_double(const uint8_t *data, size_t size, size_t *offset)
{
  unsigned char bytes[8] = {0};
  size_t i;
  double value;

  for (i = 0; i < 8 && *offset < size; i++, (*offset)++) {
    bytes[i] = data[*offset];
  }
  memcpy(&value, bytes, sizeof(value));
  if (value != value || value > 1.0e6 || value < -1.0e6) {
    value = (double)((int)bytes[0] - 128) / 16.0;
  }
  return value;
}
