// Python bindings for virtual_property_sample.h: virtual properties a
// python subclass overrides through _v_<name>, pure, implemented below a
// pure one, and implemented with no base declaring them
// (framework_prototype_plan.md P6 item 4). The pattern:
// * the property (def_prop_ro) calls self._v_<name>(), so a python
//   override is used;
// * the trampoline overrides the C++ function by the python name
//   _v_<name>: NB_OVERRIDE_PURE_NAME where it is pure, NB_OVERRIDE_NAME
//   where the class implements it;
// * _v_<name> is bound on each class that implements it, with
//   trampoline_tag dispatch, so super()._v_<name>() is the C++ function.
//   On the pure class it is bound as the member function (calling it on a
//   subclass that doesn't override raises).
#include "skeleton_nb_opaque.h"
#include "virtual_property_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyShapeLike : public ShapeLike,
                    public cxx_python_rules_nb::trampoline_tag {
public:
  NB_TRAMPOLINE(ShapeLike);
  PyShapeLike() = default;
  int num_channels() const override
  {
    NB_OVERRIDE_PURE_NAME("_v_num_channels", num_channels);
  }
};

class PyFixedShape : public FixedShape,
                     public cxx_python_rules_nb::trampoline_tag {
public:
  NB_TRAMPOLINE(FixedShape);
  PyFixedShape() = default;
  int num_channels() const override
  {
    NB_OVERRIDE_NAME("_v_num_channels", num_channels);
  }
};

class PySizedLike : public SizedLike,
                    public cxx_python_rules_nb::trampoline_tag {
public:
  NB_TRAMPOLINE(SizedLike);
  PySizedLike() = default;
  double size() const override { NB_OVERRIDE_NAME("_v_size", size); }
};
}

CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PyFixedShape, FixedShape, FixedShape)
CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PySizedLike, SizedLike, SizedLike)

void init_virtual_property_sample(nb::module_& m)
{
  using cxx_python_rules_nb::trampoline_tag;
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ShapeLike");
    nb::class_<ShapeLike, PyShapeLike> c(
        m, "ShapeLike", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    cxx_python_rules_nb::abstract_init<>(c);
    c.def("_v_num_channels", &ShapeLike::num_channels);
    c.def_prop_ro(
        "num_channels",
        [](nb::handle self) { return self.attr("_v_num_channels")(); },
        nb::for_getter(nb::sig("def num_channels(self, /) -> int")),
        doc("num_channels"));
    c.def("twice_channels", &ShapeLike::twice_channels, doc("twice_channels"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ShapeLike>();
    cxx_python_rules_nb::register_alias<PyShapeLike, ShapeLike>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::FixedShape");
    nb::class_<FixedShape, ShapeLike, PyFixedShape> c(m, "FixedShape", doc());
    c.def(nb::init<>());
    // The property is ShapeLike's; _v_num_channels is the C++
    // implementation here.
    c.def("_v_num_channels", [](const FixedShape& self) {
      if(dynamic_cast<const trampoline_tag*>(&self))
        return self.FixedShape::num_channels();
      return self.num_channels();
    });
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<FixedShape>();
    cxx_python_rules_nb::register_alias<PyFixedShape, FixedShape>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::SizedLike");
    nb::class_<SizedLike, PySizedLike> c(
        m, "SizedLike", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("_v_size", [](const SizedLike& self) {
      if(dynamic_cast<const trampoline_tag*>(&self))
        return self.SizedLike::size();
      return self.size();
    });
    c.def_prop_ro(
        "size", [](nb::handle self) { return self.attr("_v_size")(); },
        nb::for_getter(nb::sig("def size(self, /) -> float")), doc("size"));
    c.def("twice_size", &SizedLike::twice_size, doc("twice_size"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<SizedLike>();
    cxx_python_rules_nb::register_alias<PySizedLike, SizedLike>();
  }
}
