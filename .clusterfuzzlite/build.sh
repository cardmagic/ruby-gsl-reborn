#!/bin/bash -eu
set -eu

# Build ClusterFuzzLite targets for the gsl_native C extension.
# The parse and numeric entry points go through the Ruby C API, so each
# target embeds Ruby, links the extension objects, and ships the shared
# libraries the ClusterFuzzLite run image does not provide.

cd "$SRC/ruby-gsl-reborn"

EXT="$SRC/ruby-gsl-reborn/ext/gsl_native"
FUZZ="$SRC/ruby-gsl-reborn/fuzz"

# Feature detection writes gsl_config.h. Compile the objects ourselves so
# ClusterFuzzLite's clang, CFLAGS, and sanitizer flags are used.
(
  cd "$EXT"
  ruby extconf.rb
)

RUBY_HDR="$(ruby -rrbconfig -e 'print RbConfig::CONFIG["rubyhdrdir"]')"
RUBY_ARCHHDR="$(ruby -rrbconfig -e 'print RbConfig::CONFIG["rubyarchhdrdir"]')"
RUBY_LIB="$(ruby -rrbconfig -e 'print RbConfig::CONFIG["libdir"]')"
GSL_CFLAGS="$(pkg-config --cflags gsl 2>/dev/null || true)"
# mkmf puts feature macros on the compile line. Several sources, including
# interp2d.c, test GSL_2_0_LATER before they include gsl_config.h.
GSL_DEFS="$(sed -n 's/^#define \([A-Za-z0-9_][A-Za-z0-9_]*\) 1$/-D\1/p' "$EXT/gsl_config.h" | tr '\n' ' ')"

# OSS-Fuzz supplies whitespace-delimited compiler commands and flags.
# Split those arguments once without expanding filesystem glob patterns.
read -r -a cc <<< "${CC//$'\n'/ }"
read -r -a cxx <<< "${CXX//$'\n'/ }"
# CFLAGS may be empty, but it is provided by the builder, not CXXFLAGS.
: "${CFLAGS?}"
read -r -a c_compile_flags <<< "${CFLAGS//$'\n'/ }"
read -r -a cxx_compile_flags <<< "${CXXFLAGS//$'\n'/ }"
read -r -a gsl_compile_flags <<< "${GSL_CFLAGS//$'\n'/ }"
read -r -a gsl_feature_defs <<< "${GSL_DEFS//$'\n'/ }"
read -r -a fuzzing_engine <<< "${LIB_FUZZING_ENGINE//$'\n'/ }"

OBJS=()
for src in "$EXT"/*.c; do
  obj="$WORK/$(basename "$src" .c).o"
  "${cc[@]}" "${c_compile_flags[@]}" -fPIC -I"$EXT" -I"$EXT/include" -I"$RUBY_HDR" -I"$RUBY_ARCHHDR" \
    "${gsl_compile_flags[@]}" "${gsl_feature_defs[@]}" -c "$src" -o "$obj"
  OBJS+=("$obj")
done

"${cc[@]}" "${c_compile_flags[@]}" -fPIC -I"$FUZZ" -I"$RUBY_HDR" -I"$RUBY_ARCHHDR" \
  -c "$FUZZ/gsl_embed.c" -o "$WORK/gsl_embed.o"
"${cc[@]}" "${c_compile_flags[@]}" -fPIC -I"$FUZZ" -I"$RUBY_HDR" -I"$RUBY_ARCHHDR" \
  -c "$FUZZ/io_fuzzer.c" -o "$WORK/io_fuzzer.o"
"${cc[@]}" "${c_compile_flags[@]}" -fPIC -I"$FUZZ" -I"$RUBY_HDR" -I"$RUBY_ARCHHDR" \
  -c "$FUZZ/numeric_fuzzer.c" -o "$WORK/numeric_fuzzer.o"
"${cc[@]}" "${c_compile_flags[@]}" -fPIC -I"$FUZZ" -I"$RUBY_HDR" -I"$RUBY_ARCHHDR" \
  -c "$FUZZ/typed_io_fuzzer.c" -o "$WORK/typed_io_fuzzer.o"
"${cc[@]}" "${c_compile_flags[@]}" -fPIC -I"$FUZZ" -I"$RUBY_HDR" -I"$RUBY_ARCHHDR" \
  -c "$FUZZ/linalg_fuzzer.c" -o "$WORK/linalg_fuzzer.o"
"${cc[@]}" "${c_compile_flags[@]}" -fPIC -I"$FUZZ" -I"$RUBY_HDR" -I"$RUBY_ARCHHDR" \
  -c "$FUZZ/fft_interp_fuzzer.c" -o "$WORK/fft_interp_fuzzer.o"

RUBY_LINK=(-lm)
RUBY_LIB_FILE=""
for dir in \
  "$RUBY_LIB" \
  "$(ruby -rrbconfig -e 'print RbConfig::CONFIG["archlibdir"]')" \
  /usr/lib /usr/lib64 /usr/lib/x86_64-linux-gnu /lib/x86_64-linux-gnu; do
  [ -n "$dir" ] || continue
  for candidate in "$dir"/libruby.so "$dir"/libruby.so.* "$dir"/libruby-*.so "$dir"/libruby-*.so.*; do
    if [ -e "$candidate" ]; then
      RUBY_LIB_FILE="$candidate"
      break 2
    fi
  done
done

if [ -n "$RUBY_LIB_FILE" ]; then
  RUBY_LINK+=("$RUBY_LIB_FILE" "-Wl,-rpath,\$ORIGIN")
elif [ -f "$RUBY_LIB/libruby-static.a" ]; then
  RUBY_LINK+=("$RUBY_LIB/libruby-static.a" -lz -lrt -lgmp -ldl -lcrypt -lpthread)
else
  echo "Could not find a Ruby library to link the fuzz targets" >&2
  ruby -rrbconfig -e 'pp RbConfig::CONFIG.slice("libdir","archlibdir","LIBRUBY_SO","LIBRUBYARG_SHARED")' >&2 || true
  exit 1
fi

GSL_LIBS=(-lgsl -lgslcblas)
if pkg-config --exists gsl; then
  gsl_link_flags="$(pkg-config --libs gsl)"
  read -r -a GSL_LIBS <<< "${gsl_link_flags//$'\n'/ }"
fi

# Some clang installs do not search the GCC directory that holds the
# unversioned libstdc++.so symlink. Add it when the driver cannot find it.
if ! "${cxx[@]}" -print-file-name=libstdc++.so | grep -q /; then
  for d in /usr/lib/gcc/x86_64-linux-gnu/* /usr/lib/gcc/aarch64-linux-gnu/*; do
    if [ -e "$d/libstdc++.so" ]; then
      CXXFLAGS="$CXXFLAGS -L$d"
      cxx_compile_flags+=("-L$d")
      break
    fi
  done
fi

link_target() {
  local harness_obj="$1"
  local output="$2"
  "${cxx[@]}" "${cxx_compile_flags[@]}" "$harness_obj" "$WORK/gsl_embed.o" "${OBJS[@]}" \
    "${GSL_LIBS[@]}" "${RUBY_LINK[@]}" -o "$output" "${fuzzing_engine[@]}"
}

link_target "$WORK/io_fuzzer.o" "$OUT/io_fuzzer"
link_target "$WORK/numeric_fuzzer.o" "$OUT/numeric_fuzzer"
link_target "$WORK/typed_io_fuzzer.o" "$OUT/typed_io_fuzzer"
link_target "$WORK/linalg_fuzzer.o" "$OUT/linalg_fuzzer"
link_target "$WORK/fft_interp_fuzzer.o" "$OUT/fft_interp_fuzzer"

# Copy shared libraries the run image will not have, except the C library.
copy_libs() {
  local binary="$1"
  ldd "$binary" | awk '/=> \// { print $3 }' | while read -r lib; do
    case "$lib" in
      */libc.so*|*/libm.so*|*/libdl.so*|*/libpthread.so*|*/librt.so*|*/ld-linux*.so*|*/libgcc_s.so*|*/libstdc++.so*)
        ;;
      *)
        dest="$OUT/$(basename "$lib")"
        if [ "$lib" != "$dest" ] && [ ! -e "$dest" ]; then
          cp -L "$lib" "$dest"
        fi
        ;;
    esac
  done
}

copy_libs "$OUT/io_fuzzer"
copy_libs "$OUT/numeric_fuzzer"
copy_libs "$OUT/typed_io_fuzzer"
copy_libs "$OUT/linalg_fuzzer"
copy_libs "$OUT/fft_interp_fuzzer"
for lib in "$OUT"/*.so*; do
  [ -e "$lib" ] || continue
  patchelf --set-rpath "\$ORIGIN" "$lib" || true
  copy_libs "$lib"
done

# Ruby keeps VM allocations until process shutdown. Disable leak reports
# and the stack-use-after-return checks that conflict with Ruby's setjmp.
for target in io_fuzzer numeric_fuzzer typed_io_fuzzer linalg_fuzzer fft_interp_fuzzer; do
  cat > "$OUT/${target}.options" <<'EOF'
[asan]
detect_leaks=0
detect_stack_use_after_return=0
use_sigaltstack=0
EOF
done

# Seed corpus with valid sparse text and binary files plus typed dense binaries.
zip -q -j "$OUT/typed_io_fuzzer_seed_corpus.zip" "$FUZZ/typed_io_seed_corpus"/*

# Seed corpus with shapes that hit square, rectangular, 1x1, and 0x0 cases.
zip -q -j "$OUT/linalg_fuzzer_seed_corpus.zip" "$FUZZ/linalg_seed_corpus"/*

# Seed corpus with power-of-two and odd FFT lengths plus 1-D and 2-D grids.
zip -q -j "$OUT/fft_interp_fuzzer_seed_corpus.zip" "$FUZZ/fft_interp_seed_corpus"/*
