// Python bindings for director_example.h (converted from director_example.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "director_example.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyDirectorExample : public DirectorExample {
public:
  NB_TRAMPOLINE(DirectorExample);
  PyDirectorExample() : DirectorExample() {}
  std::string desc() const override { NB_OVERRIDE_NAME("desc", desc); }
  int func(int v) const override { NB_OVERRIDE_NAME("func", func, v); }
};
}

CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PyDirectorExample, DirectorExample, DirectorExample)

void init_director_example(nb::module_& m)
{
  nb::bind_vector<std::vector<std::shared_ptr<DirectorExample>>>(m, "Vector_DirectorExample");
  nb::bind_vector<std::vector<std::vector<std::shared_ptr<DirectorExample>>>>(m, "Vector_Vector_DirectorExample");
  nb::bind_vector<std::vector<std::vector<int>>>(m, "Vector_Vector_int");
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::DirectorExample");
    nb::class_<DirectorExample, PyDirectorExample> c(m, "DirectorExample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<int, const std::string &>(), "v"_a, "name"_a);
    c.def("desc", [](const DirectorExample& self) -> decltype(auto) {  if(dynamic_cast<const PyDirectorExample*>(&self)) return self.DirectorExample::desc(); return self.desc(); }, doc("desc"));
    c.def("func", [](const DirectorExample& self, int v) -> decltype(auto) {  if(dynamic_cast<const PyDirectorExample*>(&self)) return self.DirectorExample::func(v); return self.func(v); }, "v"_a, doc("func"));
    c.def("value_to_add", nb::overload_cast<>(&DirectorExample::value_to_add, nb::const_), doc("value_to_add"));
    c.def("value_to_add", nb::overload_cast<int>(&DirectorExample::value_to_add), "v"_a, doc("value_to_add"));
    c.def("name", &DirectorExample::name, doc("name"));
    c.def("same_object", &DirectorExample::same_object, "obj2"_a, doc("same_object"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<DirectorExample>();
    cxx_python_rules_nb::register_alias<PyDirectorExample, DirectorExample>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::DirectorExampleNested");
    nb::class_<DirectorExampleNested, DirectorExample> c(m, "DirectorExampleNested", doc());
    c.def(nb::new_([](int value_to_add, const std::string & name, const std::shared_ptr<DirectorExample> Obj) { return std::make_shared<DirectorExampleNested>(value_to_add, name, Obj); }), "value_to_add"_a, "name"_a, "obj"_a);
    c.def_prop_ro("obj", nb::overload_cast<>(&DirectorExampleNested::obj, nb::const_), doc("obj"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<DirectorExampleNested>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::DirectorExampleWeakPtr");
    nb::class_<DirectorExampleWeakPtr> c(m, "DirectorExampleWeakPtr", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([](const std::shared_ptr<DirectorExample> & arg0) { return std::make_shared<DirectorExampleWeakPtr>(arg0); }), "arg0"_a);
    c.def("a", nb::overload_cast<>(&DirectorExampleWeakPtr::a, nb::const_), doc("a"));
    c.def("a", [](DirectorExampleWeakPtr& self, const std::shared_ptr<DirectorExample> & arg0) -> decltype(auto) {  return self.a(arg0); }, "arg0"_a, doc("a"));
    c.def("expired", &DirectorExampleWeakPtr::expired, doc("expired"));
    c.def("use_count", &DirectorExampleWeakPtr::use_count, doc("use_count"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<DirectorExampleWeakPtr>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::DirectorExampleUser");
    nb::class_<DirectorExampleUser> c(m, "DirectorExampleUser", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([]() { return std::make_shared<DirectorExampleUser>(); }));
    c.def("value_vec", &DirectorExampleUser::value_vec, doc("value_vec"));
    c.def("set_vec", &DirectorExampleUser::set_vec, "v"_a, doc("set_vec"));
    c.def("value_vec_vec", &DirectorExampleUser::value_vec_vec, doc("value_vec_vec"));
    c.def("set_vec_vec", &DirectorExampleUser::set_vec_vec, "v"_a, doc("set_vec_vec"));
    c.def("value", &DirectorExampleUser::value, doc("value"));
    c.def("value_vec_int", &DirectorExampleUser::value_vec_int, doc("value_vec_int"));
    c.def("set_vec_int", &DirectorExampleUser::set_vec_int, "v"_a, doc("set_vec_int"));
    c.def("value_vec_vec_int", &DirectorExampleUser::value_vec_vec_int, doc("value_vec_vec_int"));
    c.def("set_vec_vec_int", &DirectorExampleUser::set_vec_vec_int, "v"_a, doc("set_vec_vec_int"));
    c.def("set_value", &DirectorExampleUser::set_value, "v"_a, doc("set_value"));
    c.def("apply_func", nb::overload_cast<int>(&DirectorExampleUser::apply_func, nb::const_), "v"_a, doc("apply_func"));
    c.def("apply_func", nb::overload_cast<int, int>(&DirectorExampleUser::apply_func, nb::const_), "v"_a, "ind"_a, doc("apply_func"));
    c.def("apply_func", nb::overload_cast<int, int, int>(&DirectorExampleUser::apply_func, nb::const_), "v"_a, "ind"_a, "ind2"_a, doc("apply_func"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<DirectorExampleUser>();
  }
}
