#pragma once
// Bugs planted on purpose, one for each tool of the kit to find (geocal's
// rule: a probe that hasn't found the bug it was written for proves
// nothing; its first orphan probe "passed" because it couldn't detect one).
// Built only by build.sh into the test module _bh_planted and the test
// program planted_test, never into the library. Don't copy any of this.
#include "generic_object.h"
#include <boost/serialization/nvp.hpp>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace BugHunt {
using CXX_PYTHON_RULES_NAMESPACE::GenericObject;

//-----------------------------------------------------------------------
/// For the run with the owner dropped (BH_DROP_ROOT=1, under ASan): a
/// holder of a C++ reference to its owner, which nothing keeps alive.
/// Owner::holder() makes one; once python drops the owner, the holder's
/// value() reads freed memory (geocal findings 1 and 2).
//-----------------------------------------------------------------------

class Owner;
class RefHolder : public virtual GenericObject {
public:
  explicit RefHolder(const Owner& O) : owner_(O) {}
  double value() const;
private:
  const Owner& owner_; // NOLINT: the planted bug: should keep a shared_ptr
};

class Owner : public virtual GenericObject {
public:
  Owner() : data_(100, 2.5) {}
  std::shared_ptr<RefHolder> holder() const
  {
    return std::make_shared<RefHolder>(*this);
  }
  double first() const { return data_[0]; }
private:
  std::vector<double> data_;
};

inline double RefHolder::value() const { return owner_.first(); }

//-----------------------------------------------------------------------
/// For the typed probe: an index used without a check.
//-----------------------------------------------------------------------

class Unchecked : public virtual GenericObject {
public:
  double at(int I) const { return d_[I]; } // NOLINT: planted: no check
private:
  double d_[3] = {1, 2, 3}; // NOLINT
};

//-----------------------------------------------------------------------
/// For memcheck (cxx_suites.sh valgrind): a member left uninitialized
/// that is written to an archive.
//-----------------------------------------------------------------------

class Uninit {
public:
  Uninit() : a_(1) {} // NOLINT: the planted bug: b_ isn't set
  template<class Archive> void serialize(Archive& Ar, const unsigned int)
  {
    Ar& boost::serialization::make_nvp("a", a_);
    Ar& boost::serialization::make_nvp("b", b_);
  }
private:
  int a_;
  double b_;
};

//-----------------------------------------------------------------------
/// For the decimal comma locale run (pytests.sh with BH_LOCALE): a number
/// formatted with snprintf, which follows the C locale (1,5 in de_DE).
//-----------------------------------------------------------------------

class Formatted : public virtual GenericObject {
public:
  static std::string text(double X)
  {
    char buf[64]; // NOLINT
    std::snprintf(buf, sizeof buf, "%g", X); // the planted bug
    return buf;
  }
};
}
