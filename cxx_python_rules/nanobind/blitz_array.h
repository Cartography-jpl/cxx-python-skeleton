#pragma once
// numpy <-> blitz::Array<T, N> for nanobind, through an mdspan view
// (blitz_mdspan.h has the mdspan <-> Blitz half, which doesn't depend on
// python). The behavior is that of the typemaps of the earlier SWIG
// bindings, which it replaced:
//
// From python (argument, by value, const& or &):
//  * a numpy array (or anything with the buffer/DLPack protocol) of
//    element type T and rank N is used without a copy, any strides. The
//    blitz array keeps the python object alive, so C++ can keep it (a
//    member set from python stays valid after python drops the array).
//    C++ writes are seen by python.
//  * anything else (a list, another dtype, negative strides) is converted
//    with numpy.asarray (a copy), but only in nanobind's second
//    (converting) pass of overload resolution. The conversion isn't
//    otherwise checked (integer widths, integer to float, strings to
//    numbers), as with SWIG, except that a floating point or complex
//    array (or a list of floats) doesn't convert to an integer or bool
//    array: it would be truncated silently. So for a function overloaded
//    on Array<int, N> and Array<double, N>, a float32 array or a list of
//    floats picks the double one whatever the order they were bound in,
//    and a function that only takes an integer array raises TypeError.
//    (Overload order still decides between overloads that both convert.)
//  * the wrong rank, or something numpy can't convert, doesn't match
//    (TypeError if no overload does).
// A non-const reference parameter (blitz::Array<T, N>&), which C++ may
// write to, only takes a view of a writable array of the right type: a
// read-only array, or one that had to be copied (a list, another dtype,
// negative strides), raises TypeError instead, because the caller would
// not see what C++ writes.
//
// To python (return value):
//  * a numpy view of the C++ memory, which keeps the blitz data alive.
//    Read only, except for a non-const reference return (T&), which is
//    writable (python writes are seen by C++). The blitz reference count
//    only covers memory blitz allocated (or memory to_blitz gave an owner).
//    A member array can wrap memory the object frees itself
//    (blitz::neverDeleteData, e.g. FFTW buffers or a memory map), which a
//    view outliving the object would read after it is freed; so for a
//    method returning such an array, and only then, the view also keeps the
//    object (self) alive. An array with its own memory (a copy, e.g. a
//    raster read) doesn't, so dropping the object still closes its file.
//  * A result returned by value whose memory is shared (a by-value copy
//    of a member, which blitz shares rather than copies) or not blitz's
//    own is copied first: python gets a value, not a live view of the
//    member that changes when the object does (geocal review BA8). A fresh
//    result isn't copied. A const& result stays a read only view.
#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include "blitz_mdspan.h"
#include "generic_object.h"
#include <blitz/array.h>
#include <array>
#include <complex>
#include <memory>
#include <type_traits>
#include <utility>

namespace CXX_PYTHON_RULES_NAMESPACE::nbblitz {
namespace nb = nanobind;

// The element types numpy holds: numbers, bool and std::complex of float
// or double. Arrays of anything else are python tuples (below).
template<class T>
inline constexpr bool is_numpy_scalar = std::is_arithmetic_v<T>;
template<> inline constexpr bool is_numpy_scalar<std::complex<float>> = true;
template<> inline constexpr bool is_numpy_scalar<std::complex<double>> = true;

template<class T> constexpr const char* numpy_dtype_name()
{
  static_assert(
      is_numpy_scalar<T>,
      "numpy_dtype_name: only numbers, bool and complex are supported");
  if constexpr(std::is_same_v<T, bool>)
    return "bool";
  else if constexpr(std::is_same_v<T, std::complex<float>>)
    return "complex64";
  else if constexpr(std::is_same_v<T, std::complex<double>>)
    return "complex128";
  else if constexpr(std::is_floating_point_v<T>)
    return sizeof(T) == 4 ? "float32" : "float64";
  else if constexpr(std::is_signed_v<T>) {
    if constexpr(sizeof(T) == 1)
      return "int8";
    else if constexpr(sizeof(T) == 2)
      return "int16";
    else if constexpr(sizeof(T) == 4)
      return "int32";
    else
      return "int64";
  } else {
    if constexpr(sizeof(T) == 1)
      return "uint8";
    else if constexpr(sizeof(T) == 2)
      return "uint16";
    else if constexpr(sizeof(T) == 4)
      return "uint32";
    else
      return "uint64";
  }
}

// Set on first use, not with a guarded static: see support() in
// cxx_python_rules_nb.h.
inline nb::module_& numpy()
{
  static nb::module_* m = nullptr;
  if(!m)
    m = new nb::module_(nb::module_::import_("numpy"));
  return *m;
}

// Keeps a python object alive; may be destroyed on any thread, with or
// without the GIL, and after the interpreter is gone.
inline std::shared_ptr<void> python_owner(nb::handle h)
{
  return std::shared_ptr<void>(h.inc_ref().ptr(), [](void* p) {
    if(Py_IsInitialized() && !Py_IsFinalizing()) {
      nb::gil_scoped_acquire gil;
      Py_DECREF(static_cast<PyObject*>(p));
    }
  });
}

template<class T, int N>
using in_array = nb::ndarray<const T, nb::ndim<static_cast<std::size_t>(N)>,
                             nb::device::cpu>;
template<class T, int N>
using writable_array =
    nb::ndarray<T, nb::ndim<static_cast<std::size_t>(N)>, nb::device::cpu>;

// src as a blitz array sharing its memory, if src is already an array of
// the right type and rank with non-negative strides (and, if Writable,
// not read-only).
template<class T, int N, bool Writable>
bool view_of(nb::handle src, blitz::Array<T, N>& res)
{
  using A = std::conditional_t<Writable, writable_array<T, N>, in_array<T, N>>;
  nb::detail::make_caster<A> c;
  if(!c.from_python(src, 0, nullptr))
    return false;
  A& a = c.value;
  constexpr auto rank = static_cast<std::size_t>(N);
  std::array<std::ptrdiff_t, rank> ext{}, str{};
  for(std::size_t i = 0; i < rank; ++i) {
    ext[i] = static_cast<std::ptrdiff_t>(a.shape(i));
    str[i] = static_cast<std::ptrdiff_t>(a.stride(i));
    if(str[i] < 0)
      return false;
  }
  using M = CXX_PYTHON_RULES_NAMESPACE::strided_mdspan<T, N>;
  M m(const_cast<T*>(a.data()),
      typename M::mapping_type(
          CXX_PYTHON_RULES_NAMESPACE::md::dextents<std::ptrdiff_t, rank>(ext),
          str));
  res.reference(CXX_PYTHON_RULES_NAMESPACE::to_blitz(m, python_owner(src)));
  return true;
}

// What the capsule owning a returned numpy view holds: a blitz array
// sharing the memory (blitz reference counts it), and the object the
// array came from, if any (see "To python" above).
// The parent is a plain PyObject* rather than an nb::object, whose hidden
// visibility a member would give this struct (-Wattributes). Made and
// deleted with the GIL held.
template<class T, int N> struct NumpyViewOwner {
  NumpyViewOwner(const blitz::Array<T, N>& A, nb::handle Parent)
    : a(A), parent(Parent.ptr())
  {
    Py_XINCREF(parent);
  }
  NumpyViewOwner(const NumpyViewOwner&) = delete;
  NumpyViewOwner& operator=(const NumpyViewOwner&) = delete;
  ~NumpyViewOwner() { Py_XDECREF(parent); }
  blitz::Array<T, N> a;
  PyObject* parent;
};

template<class T, int N>
nb::handle to_numpy(const blitz::Array<T, N>& A, bool Writable,
                    nb::handle Parent = nb::handle())
{
  // Keep Parent alive only if blitz doesn't reference count the memory
  // (an array made with neverDeleteData has no memory block): see "To
  // python" above. For an element type BlockMember doesn't cover, always
  // keep it.
  if constexpr(CXX_PYTHON_RULES_NAMESPACE::detail::blitz_owner_supported<T>) {
    const blitz::MemoryBlockReference<T>& r = A;
    auto block = CXX_PYTHON_RULES_NAMESPACE::detail::BlockMember<T>::ptr;
    if(A.size() == 0 || (block && r.*block != nullptr))
      Parent = nb::handle();
  }
  // Owned by the unique_ptr until the capsule has it, so nothing leaks
  // if making the capsule throws. The capsule destructor runs with the
  // GIL held, so it can drop the reference to Parent.
  auto keep = std::make_unique<NumpyViewOwner<T, N>>(A, Parent);
  nb::capsule owner(keep.get(), [](void* p) noexcept {
    delete static_cast<NumpyViewOwner<T, N>*>(p);
  });
  blitz::Array<T, N>* kept = &keep.release()->a;
  constexpr auto rank = static_cast<std::size_t>(N);
  std::array<size_t, rank> shape{};
  std::array<int64_t, rank> stride{};
  for(std::size_t i = 0; i < rank; ++i) {
    shape[i] = static_cast<size_t>(A.extent(static_cast<int>(i)));
    stride[i] = static_cast<int64_t>(A.stride(static_cast<int>(i)));
  }
  T* data = const_cast<T*>(kept->data());
  if(Writable)
    return nb::ndarray<nb::numpy, T>(data, rank, shape.data(), owner,
                                     stride.data())
        .cast()
        .release();
  return nb::ndarray<nb::numpy, const T>(data, rank, shape.data(), owner,
                                         stride.data())
      .cast()
      .release();
}
//-----------------------------------------------------------------------
// Arrays of something numpy can't hold (e.g. geocal's
// AutoDerivative<double>, a bound class): python tuples of python objects,
// nested for rank > 1. Always copies.
//-----------------------------------------------------------------------

// One element to python: a copy (a GenericObject through a shared_ptr, so
// the type registry gives the most derived python type).
template<class T> nb::object element_to_py(const T& V)
{
  if constexpr(std::is_base_of_v<GenericObject, T>)
    return nb::cast(std::make_shared<T>(V));
  else
    return nb::cast(V, nb::rv_policy::copy);
}

template<class T> nb::object to_tuple(const T* Data, std::size_t N)
{
  nb::list l;
  for(std::size_t i = 0; i < N; ++i)
    l.append(element_to_py(Data[i]));
  return nb::tuple(l);
}

// src, a sequence (not a str) of N objects that convert to T, into Res;
// false if it isn't.
template<class T> bool sequence_to(nb::handle Src, T* Res, std::size_t N)
{
  if(!PySequence_Check(Src.ptr()) || PyUnicode_Check(Src.ptr()) ||
     PyBytes_Check(Src.ptr()))
    return false;
  if(PySequence_Size(Src.ptr()) != static_cast<Py_ssize_t>(N)) {
    PyErr_Clear();
    return false;
  }
  for(std::size_t i = 0; i < N; ++i) {
    nb::object item =
        nb::steal(PySequence_GetItem(Src.ptr(), static_cast<Py_ssize_t>(i)));
    if(!item.is_valid()) {
      PyErr_Clear();
      return false;
    }
    if(!nb::try_cast<T>(item, Res[i]))
      return false;
  }
  return true;
}

template<class T, int N>
nb::object to_nested_tuple(const blitz::Array<T, N>& A,
                           blitz::TinyVector<int, N>& Idx, int Dim)
{
  nb::list l;
  for(int i = A.lbound(Dim); i <= A.ubound(Dim); ++i) {
    Idx(static_cast<unsigned>(Dim)) = i;
    if(Dim == N - 1)
      l.append(element_to_py(A(Idx)));
    else
      l.append(to_nested_tuple(A, Idx, Dim + 1));
  }
  return nb::tuple(l);
}

// The shape of nested sequences (the length of the first sequence at each
// depth); false if Src isn't nested that deep.
template<int N>
bool nested_shape(nb::handle Src, blitz::TinyVector<int, N>& Shape)
{
  nb::object cur = nb::borrow(Src);
  for(int d = 0; d < N; ++d) {
    if(!PySequence_Check(cur.ptr()) || PyUnicode_Check(cur.ptr()))
      return false;
    Py_ssize_t n = PySequence_Size(cur.ptr());
    if(n < 0) {
      PyErr_Clear();
      return false;
    }
    Shape(static_cast<unsigned>(d)) = static_cast<int>(n);
    if(d < N - 1) {
      if(n == 0)
        return false;
      cur = nb::steal(PySequence_GetItem(cur.ptr(), 0));
      if(!cur.is_valid()) {
        PyErr_Clear();
        return false;
      }
    }
  }
  return true;
}

template<class T, int N>
bool from_nested(nb::handle Src, blitz::Array<T, N>& A,
                 blitz::TinyVector<int, N>& Idx, int Dim)
{
  if(!PySequence_Check(Src.ptr()) ||
     PySequence_Size(Src.ptr()) != A.extent(Dim)) {
    PyErr_Clear();
    return false;
  }
  for(int i = 0; i < A.extent(Dim); ++i) {
    nb::object item = nb::steal(PySequence_GetItem(Src.ptr(), i));
    if(!item.is_valid()) {
      PyErr_Clear();
      return false;
    }
    Idx(static_cast<unsigned>(Dim)) = i;
    if(Dim == N - 1) {
      if(!nb::try_cast<T>(item, A(Idx)))
        return false;
    } else if(!from_nested(item, A, Idx, Dim + 1))
      return false;
  }
  return true;
}
}

NAMESPACE_BEGIN(NB_NAMESPACE)
NAMESPACE_BEGIN(detail)

// Not numbers: nested tuples out, nested sequences in (see above). Rank 1
// is a tuple of the elements.
template<class T, int N>
  requires(!CXX_PYTHON_RULES_NAMESPACE::nbblitz::is_numpy_scalar<T>)
struct type_caster<blitz::Array<T, N>> {
  using BlitzArray = blitz::Array<T, N>;
  NB_TYPE_CASTER(BlitzArray, const_name("tuple"))

  bool from_python(handle src, uint32_t, cleanup_list*) noexcept
  {
    try {
      blitz::TinyVector<int, N> shape, idx;
      if(!CXX_PYTHON_RULES_NAMESPACE::nbblitz::nested_shape<N>(src, shape))
        return false;
      BlitzArray a(shape);
      if(!CXX_PYTHON_RULES_NAMESPACE::nbblitz::from_nested(src, a, idx, 0))
        return false;
      value.reference(a);
      return true;
    } catch(...) {
      PyErr_Clear();
      return false;
    }
  }

  static handle from_cpp(const BlitzArray& v, rv_policy, cleanup_list*) noexcept
  {
    try {
      blitz::TinyVector<int, N> idx;
      return CXX_PYTHON_RULES_NAMESPACE::nbblitz::to_nested_tuple(v, idx, 0)
          .release();
    } catch(python_error& e) {
      e.restore();
    } catch(const std::exception& e) {
      PyErr_SetString(PyExc_RuntimeError, e.what());
    }
    return handle();
  }
};

template<class T, int N> struct type_caster<blitz::Array<T, N>> {
  using Value = blitz::Array<T, N>;
  static constexpr auto Name =
      io_name("numpy.typing.ArrayLike", "numpy.typing.NDArray");
  // What NB_TYPE_CASTER has, except that a non-const lvalue reference
  // parameter gets Value& (checked, see writable_reference) and a const
  // one const Value&; nanobind passes the declared parameter type here.
  template<typename T_>
  using Cast = std::conditional_t<
      is_pointer_v<T_>, Value*,
      std::conditional_t<
          std::is_lvalue_reference_v<T_>,
          std::conditional_t<std::is_const_v<std::remove_reference_t<T_>>,
                             const Value&, Value&>,
          Value&&>>;
  template<typename T_> static constexpr bool can_cast() { return true; }
  template<typename T_,
           enable_if_t<std::is_same_v<std::remove_cv_t<T_>, Value>> = 0>
  static handle from_cpp(T_* p, rv_policy policy, cleanup_list* list) noexcept
  {
    if(!p)
      return none().release();
    return from_cpp(*p, policy, list);
  }
  explicit operator Value*() { return &value; }
  explicit operator const Value&() { return value; }
  explicit operator Value&() { return writable_reference(); }
  explicit operator Value&&() { return std::move(value); }
  Value value;

  bool from_python(handle src, uint32_t flags, cleanup_list*) noexcept
  {
    namespace b = CXX_PYTHON_RULES_NAMESPACE::nbblitz;
    try {
      shares_writable = false;
      if(b::view_of<T, N, true>(src, value)) {
        shares_writable = true;
        return true;
      }
      if(b::view_of<T, N, false>(src, value))
        return true;
      if(!(flags & static_cast<uint32_t>(cast_flags::convert)))
        return false;
      object s = borrow(src);
      if constexpr(std::is_integral_v<T>) {
        // No float or complex to integer (or bool): that truncates
        s = b::numpy().attr("asarray")(src);
        const str kind(s.attr("dtype").attr("kind"));
        if(kind.equal(str("f")) || kind.equal(str("c")))
          return false;
      }
      object a = b::numpy().attr("array")(
          s, arg("dtype") = b::numpy_dtype_name<T>(), arg("copy") = true);
      return b::view_of<T, N, false>(a, value);
    } catch(...) {
      PyErr_Clear();
      return false;
    }
  }

  static handle from_cpp(Value& v, rv_policy, cleanup_list* list) noexcept
  {
    return convert(v, true, list);
  }
  static handle from_cpp(const Value& v, rv_policy, cleanup_list* list) noexcept
  {
    return convert(v, false, list);
  }
  // A result returned by value. nanobind calls this overload only for a
  // true temporary (a const& result takes the one above, a read only view).
  // If its memory is shared (a by-value copy of a member, a cache or a
  // python array: more than one reference to the block; or memory blitz
  // doesn't own, no block at all), python gets a copy: a view would change
  // when the C++ object does (MapInfo.transform after change_to_geodetic360,
  // a saved parameter_mask after a fit_ setter; geocal code quality review
  // BA8). A fresh result (one reference) isn't copied.
  static handle from_cpp(Value&& v, rv_policy, cleanup_list* list) noexcept
  {
    if(shares_memory(v)) {
      try {
        Value c(v.copy());
        return convert(c, false, list);
      } catch(const std::exception& e) {
        PyErr_SetString(PyExc_RuntimeError, e.what());
        return handle();
      }
    }
    return convert(v, false, list);
  }
private:
  // blitz's numReferences() is protected; a pointer to it taken through a
  // derived class can be applied to any array.
  struct RefCount : blitz::MemoryBlockReference<T> {
    static int count(const blitz::MemoryBlockReference<T>& R)
    {
      return (R.*&RefCount::numReferences)();
    }
  };
  // True if v's memory is shared (more than one reference to its block)
  // or not v's own (no block, -1).
  static bool shares_memory(const Value& v)
  {
    return v.size() != 0 && RefCount::count(v) != 1;
  }
  // True if value is a view of the python array itself, which is
  // writable.
  bool shares_writable = false;
  Value& writable_reference()
  {
    if(!shares_writable)
      throw type_error("this argument is written to by C++, so it must be a "
                       "writable numpy array of the right dtype and rank, "
                       "not read-only or converted (a copy would not show "
                       "the changes)");
    return value;
  }
  // list->self() is the method's self (null for a function without
  // arguments, and no list at all in some calls, e.g. nb::cast).
  static handle convert(const Value& v, bool Writable,
                        cleanup_list* list) noexcept
  {
    try {
      return CXX_PYTHON_RULES_NAMESPACE::nbblitz::to_numpy<T, N>(
          v, Writable, list ? handle(list->self()) : handle());
    } catch(python_error& e) {
      e.restore();
    } catch(const std::exception& e) {
      PyErr_SetString(PyExc_RuntimeError, e.what());
    }
    return handle();
  }
};

NAMESPACE_END(detail)
NAMESPACE_END(NB_NAMESPACE)
