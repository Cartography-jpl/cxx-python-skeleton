#pragma once
#include "cxx_python_rules_mdspan.h"
#include <blitz/array.h>
#include <array>
#include <complex>
#include <concepts>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>

namespace CXX_PYTHON_RULES_NAMESPACE {
/****************************************************************/ /**
  Views between blitz::Array and mdspan, sharing the same memory. This
  is the C++ half of the numpy <-> Blitz bridge used by the python
  bindings (the other half, numpy <-> mdspan, is in
  cxx_python_rules/nanobind/blitz_array.h); it doesn't depend on python.

  Strides are in elements, as in both mdspan and blitz. Only
  non-negative strides are supported (a negative stride throws
  std::runtime_error: this generic code doesn't know the project's
  exception class); the python side copies such arrays first.
*******************************************************************/

// blitz uses int for ranks and extents, mdspan and std::array std::size_t;
// the casts below are where the two meet.
template<class T, int N>
using strided_mdspan =
    md::mdspan<T, md::dextents<std::ptrdiff_t, static_cast<std::size_t>(N)>,
               md::layout_stride>;

//-----------------------------------------------------------------------
/// mdspan view of a blitz::Array (any storage order or strides).
//-----------------------------------------------------------------------

template<class T, int N>
strided_mdspan<T, N> to_mdspan(const blitz::Array<T, N>& A)
{
  constexpr auto rank = static_cast<std::size_t>(N);
  std::array<std::ptrdiff_t, rank> ext{}, str{};
  for(std::size_t i = 0; i < rank; ++i) {
    ext[i] = A.extent(static_cast<int>(i));
    str[i] = A.stride(static_cast<int>(i));
    if(str[i] < 0)
      throw std::runtime_error("to_mdspan: negative strides not supported");
  }
  using map = strided_mdspan<T, N>::mapping_type;
  // A const blitz::Array still shares writable data (copies of it see
  // writes), and the view is as writable as A's data; use T = const U
  // for a read-only view.
  return strided_mdspan<T, N>(
      const_cast<T*>(A.data()),
      map(md::dextents<std::ptrdiff_t, rank>(ext), str));
}

//-----------------------------------------------------------------------
/// True if A's values are in memory one row after another (C order,
/// contiguous, ascending), so A.data() can go to code that wants a
/// plain C array. This looks at the strides: blitz's own
/// isStorageContiguous() is true for any contiguous order, and an
/// array made by to_blitz (so every array from python) has the default
/// (C) storage order whatever its strides, so ordering() doesn't
/// describe its memory (a Fortran order or transposed numpy array).
/// A rank of extent 1 can have any stride; an empty array is C order.
//-----------------------------------------------------------------------

template<class T, int N> bool is_c_contiguous(const blitz::Array<T, N>& A)
{
  if(A.size() == 0)
    return true;
  blitz::diffType expect = 1;
  for(int i = N - 1; i >= 0; --i) {
    if(A.extent(i) != 1 && A.stride(i) != expect)
      return false;
    expect *= A.extent(i);
  }
  return true;
}

//-----------------------------------------------------------------------
/// blitz::Array using the memory of an mdspan. Owner (may be null) is
/// kept alive as long as the blitz array or any copy of it, so the
/// memory can belong to something else (e.g. a numpy array). With no
/// owner, the caller has to keep the memory alive.
///
/// The result has M's strides and blitz's default (C) storage order,
/// whatever M's layout: indexing, assignment and copy() are right for
/// any strides (a copy() is C order), but ordering() and
/// isStorageContiguous() don't say whether data() is in C order (a
/// Fortran order or transposed numpy array is contiguous with C
/// ordering() too). Test is_c_contiguous before handing data() to code
/// that wants C order.
//-----------------------------------------------------------------------

namespace detail {
template<class T> class OwnerMemoryBlock final : public blitz::MemoryBlock<T> {
public:
  OwnerMemoryBlock(T* Data, std::size_t Length, std::shared_ptr<void> Owner)
    : blitz::MemoryBlock<T>(Length, Data), owner(std::move(Owner))
  {
  }
  OwnerMemoryBlock(const OwnerMemoryBlock&) = delete;
  OwnerMemoryBlock& operator=(const OwnerMemoryBlock&) = delete;
  ~OwnerMemoryBlock() override
  {
    // The memory belongs to owner, don't let blitz free it.
    this->dataBlockAddress() = nullptr;
  }
private:
  std::shared_ptr<void> owner;
};

// Pointer to the private MemoryBlockReference<T>::block_ member, so a
// blitz::Array can be given an OwnerMemoryBlock (blitz has no public way
// to do that without changing blitz/memblock.h).
// Set in blitz_mdspan.cc with the usual explicit-instantiation access
// trick, for the element types listed there.
template<class T> struct BlockMember {
  using type = blitz::MemoryBlock<T>* blitz::MemoryBlockReference<T>::*;
  static type ptr;
};

// The element types BlockMember is instantiated for (in blitz_mdspan.cc),
// so the types to_blitz and the numpy conversion support. To support
// another, add it here.
#define CXX_PYTHON_RULES_BLITZ_OWNER_TYPES(X)                                  \
  X(double)                                                                    \
  X(float)                                                                     \
  X(int)                                                                       \
  X(unsigned int)                                                              \
  X(short int)                                                                 \
  X(unsigned short int)                                                        \
  X(char)                                                                      \
  X(signed char)                                                               \
  X(unsigned char)                                                             \
  X(bool)                                                                      \
  X(long)                                                                      \
  X(std::complex<float>)                                                       \
  X(std::complex<double>)                                                      \
  X(std::string)

template<class T> inline constexpr bool blitz_owner_supported = false;
#define CXX_PYTHON_RULES_BLITZ_OWNER_DECLARE(T)                                \
  extern template struct BlockMember<T>;                                       \
  template<> inline constexpr bool blitz_owner_supported<T> = true;
CXX_PYTHON_RULES_BLITZ_OWNER_TYPES(CXX_PYTHON_RULES_BLITZ_OWNER_DECLARE)
#undef CXX_PYTHON_RULES_BLITZ_OWNER_DECLARE
}

//-----------------------------------------------------------------------
/// What to_blitz needs from its argument: an mdspan (any extents, layout
/// and accessor with a pointer data handle), or a type that looks like
/// one. Anything else fails here, with a short message, rather than deep
/// inside to_blitz.
//-----------------------------------------------------------------------

template<class M>
concept mdspan_like = requires(const M& m, std::size_t i) {
  typename M::element_type;
  { M::rank() } -> std::convertible_to<std::size_t>;
  { m.extent(i) } -> std::convertible_to<std::size_t>;
  { m.stride(i) } -> std::convertible_to<std::ptrdiff_t>;
  { m.data_handle() } -> std::convertible_to<typename M::element_type*>;
  { m.mapping().required_span_size() } -> std::convertible_to<std::size_t>;
};

template<mdspan_like Mdspan>
blitz::Array<typename Mdspan::element_type, Mdspan::rank()>
to_blitz(const Mdspan& M, std::shared_ptr<void> Owner = nullptr)
{
  using T = Mdspan::element_type;
  static_assert(detail::blitz_owner_supported<T>,
                "to_blitz: unsupported element type; add it to "
                "CXX_PYTHON_RULES_BLITZ_OWNER_TYPES in blitz_mdspan.h");
  constexpr int N = static_cast<int>(Mdspan::rank());
  blitz::TinyVector<int, N> shape;
  blitz::TinyVector<blitz::diffType, N> stride;
  std::size_t span = 1;
  for(std::size_t i = 0; i < Mdspan::rank(); ++i) {
    const auto b = static_cast<unsigned>(i);
    shape(b) = static_cast<int>(M.extent(i));
    stride(b) = static_cast<blitz::diffType>(M.stride(i));
    if(stride(b) < 0)
      throw std::runtime_error("to_blitz: negative strides not supported");
    if(M.extent(i) == 0)
      span = 0;
  }
  if(span != 0)
    span = static_cast<std::size_t>(M.mapping().required_span_size());
  blitz::Array<T, N> res(M.data_handle(), shape, stride,
                         blitz::neverDeleteData);
  if(Owner) {
    // res has no block (neverDeleteData), so just give it one. A new
    // MemoryBlock starts with one reference, which is res's.
    // ptr is set by a static initializer in blitz_mdspan.cc; it is null
    // only if this runs during static initialization, before that one.
    if(!detail::BlockMember<T>::ptr)
      throw std::runtime_error(
          "to_blitz was called during static initialization, before the "
          "initializers in blitz_mdspan.cc ran");
    blitz::MemoryBlockReference<T>& r = res;
    r.*detail::BlockMember<T>::ptr = new detail::OwnerMemoryBlock<T>(
        res.dataFirst(), span, std::move(Owner));
  }
  return res;
}
}
