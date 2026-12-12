// Python bindings for array_ad_sample.h and AutoDerivativeLike
// (framework_prototype_plan.md P7 items 1 and 2): a class template over
// the rank bound from one function template with framework's python
// names, and the value and gradient type with its arithmetic, bound by
// hand (framework's are in %extend and %pythoncode).
#include "skeleton_nb_opaque.h"
#include "array_ad_sample.h"
#include <string>

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
template<int D> void bind_array_ad_like(nb::module_& m)
{
  using A = ArrayAdLike<double, D>;
  const std::string name = "ArrayAdLike_double_" + std::to_string(D);
  const auto doc = cxx_python_rules_nb::docs("Skeleton::ArrayAdLike");
  nb::class_<A> c(m, name.c_str(), doc(), nb::dynamic_attr(),
                  nb::is_weak_referenceable());
  c.def(nb::new_([]() { return std::make_shared<A>(); }));
  c.def(nb::new_([](const blitz::Array<double, D>& Val, int Nvar) {
          return std::make_shared<A>(Val, Nvar);
        }),
        "val"_a, "nvar"_a);
  c.def_prop_ro("value", &A::value, doc("value"));
  c.def_prop_ro("jacobian", &A::jacobian, doc("jacobian"));
  c.def_prop_ro("number_variable", &A::number_variable, doc("number_variable"));
  c.def_prop_ro("rows", &A::rows, doc("rows"));
  if constexpr(D == 1) {
    c.def("__getitem__", &A::element, "i"_a, doc("element"));
    c.def("set_derivative", &A::set_derivative, "i"_a, "j"_a, "v"_a,
          doc("set_derivative"));
  }
  cxx_python_rules_nb::printable(c);
  cxx_python_rules_nb::pickle_serialization(c);
  cxx_python_rules_nb::register_type<A>();
}
}

void init_array_ad_sample(nb::module_& m)
{
  {
    using AD = AutoDerivativeLike;
    const auto doc = cxx_python_rules_nb::docs("Skeleton::AutoDerivativeLike");
    auto c = cxx_python_rules_nb::unhashable(
        nb::class_<AD>(m, "AutoDerivativeLike", doc(), nb::dynamic_attr(),
                       nb::is_weak_referenceable()));
    c.def(nb::new_([](double Value, const blitz::Array<double, 1>& Gradient) {
            return std::make_shared<AD>(Value, Gradient);
          }),
          "value"_a = 0.0, "gradient"_a = blitz::Array<double, 1>());
    c.def_prop_ro("value", &AD::value, doc("value"));
    c.def_prop_ro("gradient", &AD::gradient, doc("gradient"));
    c.def_prop_ro("number_variable", &AD::number_variable,
                  doc("number_variable"));
    c.def("__eq__", &AD::operator==, nb::is_operator());
    // Arithmetic, with another AutoDerivativeLike or a float, on either
    // side (the chain rule for the gradient).
    auto grad = [](const AD& X) {
      return X.number_variable() ? X.gradient() : blitz::Array<double, 1>();
    };
    auto combine = [](const AD& X, const AD& Y, double Xs, double Ys) {
      blitz::Array<double, 1> g;
      if(X.number_variable() && Y.number_variable()) {
        if(X.number_variable() != Y.number_variable())
          throw Exception("AutoDerivativeLike: gradients of size {} and {}",
                          X.number_variable(), Y.number_variable());
        g.resize(X.number_variable());
        g = Xs * X.gradient() + Ys * Y.gradient();
      } else if(X.number_variable()) {
        g.resize(X.number_variable());
        g = Xs * X.gradient();
      } else if(Y.number_variable()) {
        g.resize(Y.number_variable());
        g = Ys * Y.gradient();
      }
      return g;
    };
    c.def(
        "__add__",
        [=](const AD& X, const AD& Y) {
          return AD(X.value() + Y.value(), combine(X, Y, 1, 1));
        },
        nb::is_operator());
    c.def(
        "__add__",
        [=](const AD& X, double Y) { return AD(X.value() + Y, grad(X)); },
        nb::is_operator());
    c.def(
        "__radd__",
        [=](const AD& X, double Y) { return AD(X.value() + Y, grad(X)); },
        nb::is_operator());
    c.def(
        "__sub__",
        [=](const AD& X, const AD& Y) {
          return AD(X.value() - Y.value(), combine(X, Y, 1, -1));
        },
        nb::is_operator());
    c.def(
        "__sub__",
        [=](const AD& X, double Y) { return AD(X.value() - Y, grad(X)); },
        nb::is_operator());
    c.def(
        "__rsub__",
        [=](const AD& X, double Y) {
          return AD(Y - X.value(), combine(X, AD(), -1, 0));
        },
        nb::is_operator());
    c.def(
        "__mul__",
        [=](const AD& X, const AD& Y) {
          return AD(X.value() * Y.value(), combine(X, Y, Y.value(), X.value()));
        },
        nb::is_operator());
    c.def(
        "__mul__",
        [=](const AD& X, double Y) {
          return AD(X.value() * Y, combine(X, AD(), Y, 0));
        },
        nb::is_operator());
    c.def(
        "__rmul__",
        [=](const AD& X, double Y) {
          return AD(X.value() * Y, combine(X, AD(), Y, 0));
        },
        nb::is_operator());
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<AD>();
  }
  bind_array_ad_like<1>(m);
  bind_array_ad_like<2>(m);
  bind_array_ad_like<3>(m);
  bind_array_ad_like<4>(m);
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ArrayAdUser");
    nb::class_<ArrayAdUser> c(m, "ArrayAdUser", doc(), nb::dynamic_attr(),
                              nb::is_weak_referenceable());
    c.def_static("ramp", &ArrayAdUser::ramp, "n"_a, "nvar"_a, doc("ramp"));
    c.def_static("grid", &ArrayAdUser::grid, "rows"_a, "cols"_a, "nvar"_a,
                 doc("grid"));
    c.def_static("sum", &ArrayAdUser::sum, "a"_a, doc("sum"));
    c.def_static("make", &ArrayAdUser::make, "n"_a, doc("make"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ArrayAdUser>();
  }
}
