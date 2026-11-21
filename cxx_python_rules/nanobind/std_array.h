#pragma once
// std::array<T, N> of numbers <-> numpy: in,
// anything numpy converts to a 1-D array of
// length N (list, tuple, any dtype or strides; always a copy); out, a new
// numpy array (a copy), read only: a write to it would change nothing in
// the object (ecr.position[0] = 5 is a ValueError, as with SWIG; set the
// whole property instead). Use this instead of nanobind/stl/array.h, which
// gives a python list (never include both).
//
// std::array<T, N> of anything else (e.g. geocal's AutoDerivative<double>,
// a bound class; numpy can't hold it): out, a tuple of N python objects
// (copies); in, any sequence of N objects that convert to T (a copy).
#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <memory>
#include "blitz_array.h"
#include <array>
#include <stdexcept>
#include <string>

namespace CXX_PYTHON_RULES_NAMESPACE::nbblitz {
//-----------------------------------------------------------------------
/// Python object -> std::array, throwing nb::value_error (python
/// ValueError) if it isn't N numbers, and nb::type_error (TypeError) if
/// T is an integer type and they aren't integers. For property setters,
/// where the wrong size is a ValueError (as SWIG's typemaps had it). As a
/// function argument (the type caster below) either is a TypeError, from
/// nanobind's overload resolution.
//-----------------------------------------------------------------------

template<class T, std::size_t N> std::array<T, N> to_std_array(nb::handle src)
{
  if constexpr(!is_numpy_scalar<T>) {
    std::array<T, N> res{};
    if(!sequence_to(src, res.data(), N))
      throw nb::value_error(
          ("Expected a sequence of length " + std::to_string(N)).c_str());
    return res;
  } else {
    nb::object a = numpy().attr("asarray")(src);
    // numpy would cast floats to an integer type silently (0.5 -> 0).
    if constexpr(std::is_integral_v<T> && !std::is_same_v<T, bool>) {
      const std::string kind = nb::str(a.attr("dtype").attr("kind")).c_str();
      if(kind != "i" && kind != "u")
        throw nb::type_error("Expected integers");
    }
    a = numpy().attr("asarray")(a, nb::arg("dtype") = numpy_dtype_name<T>());
    nb::detail::make_caster<nb::ndarray<const T, nb::ndim<1>, nb::device::cpu>>
        c;
    if(!c.from_python(a, 0, nullptr) || c.value.shape(0) != N)
      throw nb::value_error(
          ("Expected an array of length " + std::to_string(N)).c_str());
    std::array<T, N> res{};
    for(std::size_t i = 0; i < N; ++i)
      res[i] =
          c.value.data()[static_cast<std::ptrdiff_t>(i) * c.value.stride(0)];
    return res;
  }
}
}

NAMESPACE_BEGIN(NB_NAMESPACE)
NAMESPACE_BEGIN(detail)

// Not numbers: a tuple out, a sequence in (see the top of the file).
template<class T, std::size_t N>
  requires(!CXX_PYTHON_RULES_NAMESPACE::nbblitz::is_numpy_scalar<T>)
struct type_caster<std::array<T, N>> {
  using StdArray = std::array<T, N>;
  NB_TYPE_CASTER(StdArray, const_name("tuple"))

  bool from_python(handle src, uint32_t, cleanup_list*) noexcept
  {
    try {
      return CXX_PYTHON_RULES_NAMESPACE::nbblitz::sequence_to(src, value.data(),
                                                              N);
    } catch(...) {
      PyErr_Clear();
      return false;
    }
  }

  static handle from_cpp(const Value& v, rv_policy, cleanup_list*) noexcept
  {
    try {
      return CXX_PYTHON_RULES_NAMESPACE::nbblitz::to_tuple(v.data(), N)
          .release();
    } catch(python_error& e) {
      e.restore();
    } catch(const std::exception& e) {
      PyErr_SetString(PyExc_RuntimeError, e.what());
    }
    return handle();
  }
};

template<class T, std::size_t N> struct type_caster<std::array<T, N>> {
  using StdArray = std::array<T, N>;
  NB_TYPE_CASTER(StdArray,
                 (io_name("numpy.typing.ArrayLike", "numpy.typing.NDArray")))

  bool from_python(handle src, uint32_t, cleanup_list*) noexcept
  {
    try {
      value = CXX_PYTHON_RULES_NAMESPACE::nbblitz::to_std_array<T, N>(src);
      return true;
    } catch(...) {
      PyErr_Clear();
      return false;
    }
  }

  static handle from_cpp(const Value& v, rv_policy, cleanup_list*) noexcept
  {
    try {
      // A copy of v, owned by the unique_ptr until the capsule has it.
      auto d = std::make_unique<StdArray>(v);
      capsule owner(d.get(),
                    [](void* p) noexcept { delete static_cast<StdArray*>(p); });
      T* data = d.release()->data();
      const std::array<size_t, 1> shape{N};
      return ndarray<numpy, const T>(data, 1, shape.data(), owner)
          .cast()
          .release();
    } catch(python_error& e) {
      e.restore();
    } catch(const std::exception& e) {
      // e.g. std::bad_alloc; this function is noexcept.
      PyErr_SetString(PyExc_RuntimeError, e.what());
    }
    return handle();
  }
};

NAMESPACE_END(detail)
NAMESPACE_END(NB_NAMESPACE)
