/* Turns on floating point traps for a whole process, with no change to
   the program: LD_PRELOAD=fptrap.so program. An invalid operation (a NaN
   made from numbers), a division by zero or an overflow then raises
   SIGFPE where it happens, instead of going on with NaN or infinity.
   Built by cxx_suites.sh (from geocal's Phase 10 kit). BH_FPTRAP chooses the traps: letters from
   "izo" (invalid, zero divide, overflow), default all three.

   Boost.Test turns the traps off before each test case unless run with
   --detect_fp_exceptions (which turns on only "invalid" here), so the
   two libc functions it uses are replaced: traps can't be turned off,
   and turning some on keeps ours. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fenv.h>
#include <stdlib.h>
#include <string.h>

static int fptrap_mask;

int feenableexcept(int e)
{
  int (*real)(int) = (int (*)(int)) dlsym(RTLD_NEXT, "feenableexcept");
  return real(e | fptrap_mask);
}

int fedisableexcept(int e)
{
  int (*real)(int) = (int (*)(int)) dlsym(RTLD_NEXT, "fedisableexcept");
  return real(e & ~fptrap_mask);
}

__attribute__((constructor)) static void fptrap_on(void)
{
  const char* s = getenv("BH_FPTRAP");
  int e = 0;
  if(!s || !*s)
    s = "izo";
  if(strchr(s, 'i'))
    e |= FE_INVALID;
  if(strchr(s, 'z'))
    e |= FE_DIVBYZERO;
  if(strchr(s, 'o'))
    e |= FE_OVERFLOW;
  fptrap_mask = e;
  feenableexcept(0);
}
