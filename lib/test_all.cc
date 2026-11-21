// This creates the "main()" needed to run all the tests. This
// automatically done by boost, we just provide one file to do it with.

#define BOOST_TEST_MODULE "Skeleton Unit Tests"
#include <boost/test/included/unit_test.hpp>
#include <clocale>
#include <cstdlib>
#include <iostream>
#include <locale>

//-----------------------------------------------------------------------
/// SKELETON_TEST_LOCALE=de_DE.UTF-8 runs every test in that locale, set
/// the way an application using the library might set it (C's setlocale
/// and the C++ global locale), to find code that depends on the "C"
/// locale, such as a decimal comma in a number written or read (the
/// locale configuration of script/ci_local.sh).
//-----------------------------------------------------------------------

struct TestLocale {
  TestLocale()
  {
    const char* l = std::getenv("SKELETON_TEST_LOCALE");
    if(l == nullptr || *l == '\0')
      return;
    if(std::setlocale(LC_ALL, l) == nullptr) {
      std::cerr << "SKELETON_TEST_LOCALE: can't set the locale " << l
                << " (set LOCPATH to where localedef made it)\n";
      std::exit(2);
    }
    std::locale::global(std::locale(l));
  }
};

BOOST_TEST_GLOBAL_FIXTURE(TestLocale);
