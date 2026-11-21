#!/bin/bash
# Build the planted bugs (planted.h) against a build directory: the test
# module _bh_planted and the test program planted_test, in
# $BH_WORK/planted/<build directory name>. Nothing goes into the build
# directory or the library.
#
#   planted/build.sh [plain|asan]     (default plain: $BH_BUILD; asan: $BH_ASAN_BUILD)
#
# The compiler and flags are the build's own (its Makefile's variables), so
# the asan one has the sanitizer flags.
. "$(dirname "${BASH_SOURCE[0]}")/../env.sh"
which=${1:-plain}
if [ "$which" = asan ]; then B=$BH_ASAN_BUILD; E=$BH_ASAN_ENV; else B=$BH_BUILD; E=$BH_BUILD_ENV; fi
out=$BH_WORK/planted/$(basename "$B")
mkdir -p "$out"
P=$BH_DIR/planted
cat > "$out/build_inner.sh" <<EOS
#!/bin/bash
set -e
cd $B
# The value of make variables, as the build's Makefile has them.
mkvar() { make -s --no-print-directory -f Makefile -f - bh_show <<< "bh_show: ; @echo \$1"; }
cxx=\$(mkvar '\$(CXX)')
flags=\$(mkvar '\$(DEFS) \$(DEFAULT_INCLUDES) \$(_bindings_la_CPPFLAGS) \$(CPPFLAGS) \$(_bindings_la_CXXFLAGS) \$(CXXFLAGS)')
ldflags=\$(mkvar '\$(LDFLAGS) \$(BOOST_SERIALIZATION_LIB)')
# From the build directory: the include paths are relative to it.
\$cxx \$flags -I$P -fPIC -c $P/planted_nb.cc -o $out/planted_nb.o
\$cxx \$flags -shared -o $out/_bh_planted.so $out/planted_nb.o .libs/libnanobind_core.a \\
  -L.libs -lskeleton -Wl,-rpath,$B/.libs \$ldflags
\$cxx \$flags -I$P -o $out/planted_test $P/planted_test.cc \$ldflags
EOS
chmod +x "$out/build_inner.sh"
cd "$B" || exit 1
bh_clean pixi run --manifest-path "$E" "$out/build_inner.sh" && echo "built in $out"
