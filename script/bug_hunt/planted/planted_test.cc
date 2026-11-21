// The test program planted_test: the planted bug of planted.h for
// memcheck (cxx_suites.sh valgrind). Built by build.sh only.
#define BOOST_TEST_MODULE "Planted bugs"
#include <boost/test/included/unit_test.hpp>
#include "planted.h"
#include <boost/archive/xml_oarchive.hpp>
#include <sstream>

BOOST_AUTO_TEST_SUITE(planted)

BOOST_AUTO_TEST_CASE(uninit_member_in_archive)
{
  std::ostringstream os;
  {
    boost::archive::xml_oarchive oa(os);
    BugHunt::Uninit u;
    oa << boost::serialization::make_nvp("u", u);
  }
  BOOST_CHECK(!os.str().empty());
}

BOOST_AUTO_TEST_SUITE_END()
