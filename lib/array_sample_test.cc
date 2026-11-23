#include "unit_test_support.h"
#include "array_sample.h"
#include "serialize_function.h"
#include "skeleton_serialize_support.h"
#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
#include <boost/archive/polymorphic_xml_iarchive.hpp>
#include <boost/archive/polymorphic_xml_oarchive.hpp>
#endif
#include <sstream>

using namespace Skeleton;

BOOST_FIXTURE_TEST_SUITE(column_major_sample, GlobalFixture)

BOOST_AUTO_TEST_CASE(layout)
{
  ColumnMajorSample s(2, 4);
  BOOST_CHECK_EQUAL(ColumnMajorSample::layout(s.data()), "column_major");
  BOOST_CHECK_EQUAL(s.data()(1, 3), 13);
  BOOST_CHECK_EQUAL(s.data().data()[1], 10);
  blitz::Array<double, 2> v = s.strided_view();
  BOOST_CHECK_EQUAL(ColumnMajorSample::layout(v), "strided");
  BOOST_CHECK_EQUAL(v.cols(), 2);
  BOOST_CHECK_EQUAL(v(1, 1), 12);
  BOOST_CHECK(v.data() == s.data().data());
  blitz::Array<double, 2> r(2, 3);
  r = 1, 2, 3, 4, 5, 6;
  BOOST_CHECK_EQUAL(ColumnMajorSample::layout(r), "row_major");
  s.data(r);
  BOOST_CHECK_EQUAL(ColumnMajorSample::layout(s.data()), "column_major");
  BOOST_CHECK_EQUAL(s.data()(1, 2), 6);
  BOOST_CHECK_EQUAL(ColumnMajorSample::sum(s.data()), 21);
  ColumnMajorSample::scale_in_place(r, 2);
  BOOST_CHECK_EQUAL(r(1, 2), 12);
}

namespace {
// Element (I, J) of a Rows x ? array given as Fortran code gets it: a
// pointer to the first element, column-major.
extern "C" double fortran_element(const double* A, int Rows, int I, int J)
{
  return A[I + Rows * J];
}

// Every element as Fortran code given A.dataFirst() would see it.
bool fortran_sees(const blitz::Array<double, 2>& A)
{
  for(int i = 0; i < A.rows(); ++i)
    for(int j = 0; j < A.cols(); ++j)
      if(fortran_element(A.dataFirst(), A.rows(), i, j) != A(i, j))
        return false;
  return true;
}
}

// The column-major member comes back column-major (load() converts the
// row-major array the Blitz serialization gives it), with the same
// values, and Fortran code reading dataFirst() gets them in order.
BOOST_AUTO_TEST_CASE(serialize)
{
  if(!have_serialize_supported())
    return;
  auto s = std::make_shared<ColumnMajorSample>(3, 4);
  for(bool binary : {false, true}) {
    auto r = binary ? serialize_read_binary_string<ColumnMajorSample>(
                          serialize_write_binary_string(s))
                    : serialize_read_string<ColumnMajorSample>(
                          serialize_write_string(s));
    BOOST_REQUIRE(r);
    BOOST_CHECK_EQUAL(ColumnMajorSample::layout(r->data()), "column_major");
    BOOST_CHECK_EQUAL(r->data().rows(), 3);
    BOOST_CHECK_EQUAL(r->data().cols(), 4);
    BOOST_CHECK(blitz::all(r->data() == s->data()));
    BOOST_CHECK(fortran_sees(r->data()));
  }
#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
  // Loading into an object that already holds a column-major array (of
  // another shape; an object held by value is loaded in place) replaces
  // it, and it stays column-major. framework's old Blitz load scrambled
  // this case (it kept the target's storage order).
  std::stringstream ss;
  {
    boost::archive::polymorphic_xml_oarchive oa(ss);
    oa << SKELETON_NVP2("s", *s);
  }
  ColumnMajorSample t(2, 2);
  {
    boost::archive::polymorphic_xml_iarchive ia(ss);
    ia >> SKELETON_NVP2("s", t);
  }
  BOOST_CHECK_EQUAL(ColumnMajorSample::layout(t.data()), "column_major");
  BOOST_CHECK(blitz::all(t.data() == s->data()));
  BOOST_CHECK(fortran_sees(t.data()));
#endif
}

// What forgetting the conversion looks like: a column-major array saved
// and loaded comes back row-major. The values through operator() are
// right, Fortran code given dataFirst() reads them in the wrong order.
BOOST_AUTO_TEST_CASE(forgotten_conversion)
{
  if(!have_serialize_supported())
    return;
#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
  ColumnMajorSample s(2, 3);
  const blitz::Array<double, 2>& a = s.data();
  BOOST_CHECK(fortran_sees(a));
  std::stringstream ss;
  {
    boost::archive::polymorphic_xml_oarchive oa(ss);
    oa << SKELETON_NVP2("a", a);
  }
  blitz::Array<double, 2> r;
  {
    boost::archive::polymorphic_xml_iarchive ia(ss);
    ia >> SKELETON_NVP2("a", r);
  }
  BOOST_CHECK(blitz::all(r == a));
  BOOST_CHECK_EQUAL(ColumnMajorSample::layout(r), "row_major");
  BOOST_CHECK(!fortran_sees(r));
  // Element (1, 0) is 10; Fortran's (1, 0) is the second value in memory,
  // which row-major order makes (0, 1).
  BOOST_CHECK_EQUAL(fortran_element(r.dataFirst(), r.rows(), 1, 0), 1);
#endif
}

BOOST_AUTO_TEST_SUITE_END()
