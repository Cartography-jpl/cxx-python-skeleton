#pragma once
#include "printable.h"
#include "skeleton_exception.h"
#include <blitz/array.h>
#include <vector>

namespace Skeleton {
/****************************************************************/ /**
  Simple class to test blitz::Array <-> numpy in the python bindings
  (cxx_python_rules/nanobind/blitz_array.h). See
  array_typemap_sample_test.py.

  The "echo" functions return what they were given, so python can
  check the values, shape and element type survive the round
  trip. sum_*, shares_memory and set_value let the test check
  whether the C++ side sees the numpy data directly or a copy.

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/
class ArrayTypemapSample : public Printable<ArrayTypemapSample> {
public:
  ArrayTypemapSample() : stored_(2, 3) { stored_ = 1, 2, 3, 4, 5, 6; }

  //-----------------------------------------------------------------------
  /// Echo back an array, one function for each element type and a few
  /// ranks.
  //-----------------------------------------------------------------------

  blitz::Array<double, 1> echo_double_1(const blitz::Array<double, 1>& A) const
  {
    return A.copy();
  }
  blitz::Array<double, 2> echo_double_2(const blitz::Array<double, 2>& A) const
  {
    return A.copy();
  }
  blitz::Array<double, 3> echo_double_3(const blitz::Array<double, 3>& A) const
  {
    return A.copy();
  }
  blitz::Array<float, 2> echo_float_2(const blitz::Array<float, 2>& A) const
  {
    return A.copy();
  }
  blitz::Array<int, 1> echo_int_1(const blitz::Array<int, 1>& A) const
  {
    return A.copy();
  }
  blitz::Array<int, 2> echo_int_2(const blitz::Array<int, 2>& A) const
  {
    return A.copy();
  }
  blitz::Array<int, 3> echo_int_3(const blitz::Array<int, 3>& A) const
  {
    return A.copy();
  }
  blitz::Array<unsigned int, 2>
  echo_uint_2(const blitz::Array<unsigned int, 2>& A) const
  {
    return A.copy();
  }
  blitz::Array<bool, 1> echo_bool_1(const blitz::Array<bool, 1>& A) const
  {
    return A.copy();
  }
  blitz::Array<bool, 2> echo_bool_2(const blitz::Array<bool, 2>& A) const
  {
    return A.copy();
  }
  blitz::Array<short int, 2>
  echo_short_2(const blitz::Array<short int, 2>& A) const
  {
    return A.copy();
  }
  blitz::Array<unsigned short int, 2>
  echo_ushort_2(const blitz::Array<unsigned short int, 2>& A) const
  {
    return A.copy();
  }
  blitz::Array<char, 2> echo_char_2(const blitz::Array<char, 2>& A) const
  {
    return A.copy();
  }
  blitz::Array<unsigned char, 2>
  echo_uchar_2(const blitz::Array<unsigned char, 2>& A) const
  {
    return A.copy();
  }

  //-----------------------------------------------------------------------
  /// Pass by value (converted differently than a const reference).
  //-----------------------------------------------------------------------

  // By value on purpose (the bindings convert it differently).
  // NOLINTNEXTLINE(performance-unnecessary-value-param)
  double sum_by_value(blitz::Array<double, 2> A) const { return blitz::sum(A); }

  //-----------------------------------------------------------------------
  /// Sum of an array passed by const reference. Used with
  /// non-contiguous and Fortran ordered input.
  //-----------------------------------------------------------------------

  double sum_double_2(const blitz::Array<double, 2>& A) const
  {
    return blitz::sum(A);
  }

  //-----------------------------------------------------------------------
  /// Return element (I, J), to check indexing of strided input.
  //-----------------------------------------------------------------------

  double element(const blitz::Array<double, 2>& A, int I, int J) const
  {
    range_check(I, A.lbound(0), A.ubound(0) + 1);
    range_check(J, A.lbound(1), A.ubound(1) + 1);
    return A(I, J);
  }

  //-----------------------------------------------------------------------
  /// Write V into A(0,0). Shows whether C++ sees the python data
  /// directly (no copy) or a copy (FORCE_COPY).
  //-----------------------------------------------------------------------

  // The const_cast is the point of these: a const reference parameter
  // that C++ writes through anyway shows whether it got python's memory.
  void set_value(const blitz::Array<double, 2>& A, double V) const
  {
    check_not_empty(A);
    const_cast<blitz::Array<double, 2>&>(A)(0, 0) = V;
  }
  void set_value_copy(const blitz::Array<double, 2>& A, double V) const
  {
    check_not_empty(A);
    const_cast<blitz::Array<double, 2>&>(A)(0, 0) = V;
  }

  //-----------------------------------------------------------------------
  /// Several results returned through non-const reference arguments.
  /// New code would return a struct; these are kept to show how to bind
  /// geocal's functions of this form (the binding returns a tuple, see
  /// array_typemap_sample_nb.cc).
  //-----------------------------------------------------------------------

  void split(const blitz::Array<double, 2>& A, blitz::Array<double, 1>& Row0,
             blitz::Array<double, 1>& Col0) const
  {
    check_not_empty(A);
    Row0.resize(A.cols());
    Row0 = A(0, blitz::Range::all());
    Col0.resize(A.rows());
    Col0 = A(blitz::Range::all(), 0);
  }
  void scaled(const blitz::Array<double, 2>& A, double S,
              blitz::Array<double, 2>& Res, double& Total) const
  {
    Res.resize(A.shape());
    Res = A * S;
    Total = blitz::sum(Res);
  }

  //-----------------------------------------------------------------------
  /// std::vector of arrays, in and out.
  //-----------------------------------------------------------------------

  std::vector<blitz::Array<double, 1>>
  echo_vector(const std::vector<blitz::Array<double, 1>>& V) const
  {
    std::vector<blitz::Array<double, 1>> res;
    res.reserve(V.size());
    for(const auto& a : V)
      res.push_back(a.copy());
    return res;
  }
  // By value on purpose, like sum_by_value.
  // NOLINTNEXTLINE(performance-unnecessary-value-param)
  int vector_size(std::vector<blitz::Array<int, 2>> V) const
  {
    return static_cast<int>(V.size());
  }

  //-----------------------------------------------------------------------
  /// A stored array returned by const reference (shares memory with
  /// this object, the returned numpy keeps it alive) and by non-const
  /// reference (writable, changes the stored array).
  //-----------------------------------------------------------------------

  const blitz::Array<double, 2>& stored() const { return stored_; }
  blitz::Array<double, 2>& stored_ref() { return stored_; }
  double stored_value(int I, int J) const
  {
    range_check(I, 0, stored_.rows());
    range_check(J, 0, stored_.cols());
    return stored_(I, J);
  }

  //-----------------------------------------------------------------------
  /// Virtual function a python subclass can override, taking and
  /// returning a blitz::Array (converted in the trampoline).
  //-----------------------------------------------------------------------

  virtual blitz::Array<double, 1>
  transform(const blitz::Array<double, 1>& A) const
  {
    blitz::Array<double, 1> res(A.shape());
    res = A * 2;
    return res;
  }
  blitz::Array<double, 1>
  apply_transform(const blitz::Array<double, 1>& A) const
  {
    return transform(A);
  }

  virtual void print(std::ostream& Os) const { Os << "ArrayTypemapSample"; }
private:
  blitz::Array<double, 2> stored_;
  // A(0, 0) of an empty array: blitz checks bounds only in a BZ_DEBUG
  // build (an abort there, a bad read or write otherwise). Found by
  // script/bug_hunt.
  static void check_not_empty(const blitz::Array<double, 2>& A)
  {
    if(A.rows() < 1 || A.cols() < 1)
      throw Exception("the array is empty ({} x {})", A.rows(), A.cols());
  }
};
}
