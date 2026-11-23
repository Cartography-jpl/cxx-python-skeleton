#include "array_ad_sample.h"
#include "skeleton_serialize_support.h"

using namespace Skeleton;

ArrayAdLike<double, 1> ArrayAdUser::ramp(int N, int Nvar)
{
  blitz::Array<double, 1> v(N);
  for(int i = 0; i < N; ++i)
    v(i) = i;
  ArrayAdLike<double, 1> res(v, Nvar);
  if(Nvar > 0)
    for(int i = 0; i < N; ++i)
      res.set_derivative(i, i % Nvar, 1);
  return res;
}

ArrayAdLike<double, 2> ArrayAdUser::grid(int Rows, int Cols, int Nvar)
{
  blitz::Array<double, 2> v(Rows, Cols);
  for(int i = 0; i < Rows; ++i)
    for(int j = 0; j < Cols; ++j)
      v(i, j) = 10 * i + j;
  return {v, Nvar};
}

AutoDerivativeLike
ArrayAdUser::sum(const blitz::Array<AutoDerivativeLike, 1>& A)
{
  double v = 0;
  blitz::Array<double, 1> g;
  for(int i = 0; i < A.rows(); ++i) {
    v += A(i).value();
    if(g.rows() == 0 && A(i).number_variable() > 0) {
      g.resize(A(i).number_variable());
      g = 0;
    }
    if(A(i).number_variable() == g.rows() && g.rows() > 0)
      g += A(i).gradient();
  }
  return {v, g};
}

blitz::Array<AutoDerivativeLike, 1> ArrayAdUser::make(int N)
{
  blitz::Array<AutoDerivativeLike, 1> res(N);
  for(int i = 0; i < N; ++i) {
    blitz::Array<double, 1> g(2);
    g = i, -i;
    res(i) = AutoDerivativeLike(i, g);
  }
  return res;
}

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
template<class T, int D>
template<class Archive>
void ArrayAdLike<T, D>::serialize(Archive& ar,
                                  [[maybe_unused]] const unsigned int version)
{
  register_serialized_base<ArrayAdLike<T, D>, GenericObject>();
  ar& SKELETON_NVP_(value) & SKELETON_NVP_(jacobian);
}

SKELETON_EXPORT_IMPLEMENT(ArrayAdLike_double_1);
SKELETON_EXPORT_IMPLEMENT(ArrayAdLike_double_2);
SKELETON_EXPORT_IMPLEMENT(ArrayAdLike_double_3);
SKELETON_EXPORT_IMPLEMENT(ArrayAdLike_double_4);
SKELETON_SERIALIZE_INSTANTIATE(ArrayAdLike<double, 1>);
SKELETON_SERIALIZE_INSTANTIATE(ArrayAdLike<double, 2>);
SKELETON_SERIALIZE_INSTANTIATE(ArrayAdLike<double, 3>);
SKELETON_SERIALIZE_INSTANTIATE(ArrayAdLike<double, 4>);
#endif
