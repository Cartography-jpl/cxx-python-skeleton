/*
    Fork of nanobind/stl/shared_ptr.h (nanobind 3.1.0): type caster for
    std::shared_ptr<T>.

    Copyright (c) 2022 Wenzel Jakob. All rights reserved. Use of this source
    code is governed by a BSD-style license that can be found in the
    LICENSE file of nanobind.

    Use this instead of nanobind/stl/shared_ptr.h (never include both).
    Changes from upstream, all marked "CXX_PYTHON_RULES FORK", needed for classes
    with virtual bases (the GenericObject hierarchy, see type_registry.h and
    cxx_python_rules/nanobind/README.md):

    1. enable_shared_from_this path: std::dynamic_pointer_cast instead of
       static_pointer_cast (ill-formed across a virtual base).
    2. from_cpp: for a GenericObject, find the most derived *bound* type
       through the type registry and hand nanobind the address of that
       subobject (dynamic_cast; nanobind would otherwise use the address of
       the static type as if it were the derived one, which crashes for a
       virtual base). If the dynamic type isn't registered (a C++ only
       subclass), the static type is used.
    3. from_python: None gives an empty shared_ptr, and if
       nanobind can't convert the object (a parameter typed as a secondary
       or virtual base, or as GenericObject), the registry converts it
       through shared_ptr<GenericObject> and a dynamic_pointer_cast.

    Re-check this against the upstream file when nanobind is upgraded.
*/

#pragma once
// CXX_PYTHON_RULES FORK: treat as a system header, so the project's warning
// flags (e.g. -Wold-style-cast) don't apply to this copy of upstream code.
#pragma GCC system_header

#include <nanobind/nanobind.h>
#include <memory>
#include "type_registry.h"

// CXX_PYTHON_RULES FORK: a reminder to compare this file with upstream.
static_assert(NB_VERSION_MAJOR == 3 && NB_VERSION_MINOR == 1,
              "nanobind changed: compare gc_shared_ptr.h with nanobind's "
              "stl/shared_ptr.h, and CXX_PYTHON_RULES_NB_OVERRIDE_REF "
              "(cxx_python_rules_nb.h) with nanobind's trampoline code, then "
              "update the version here");

NAMESPACE_BEGIN(NB_NAMESPACE)
NAMESPACE_BEGIN(detail)

// shared_ptr deleter that reduces the reference count of a Python object
struct py_deleter {
    void operator()(void *) noexcept {
        // Don't run the deleter if the interpreter has been shut down
        if (cleanup_guard guard{})
            Py_DECREF(o);
    }

    PyObject *o;
};

/**
 * Create a std::shared_ptr for `ptr` that owns a reference to the Python
 * object `h`; if `ptr` is non-null, then the refcount of `h` is incremented
 * before creating the shared_ptr and decremented by its deleter.
 *
 * Usually this is instantiated with T = void, to reduce template bloat.
 * But if the pointee type uses enable_shared_from_this, we instantiate
 * with T = that type, in order to allow its internal weak_ptr to share
 * ownership with the shared_ptr we're creating.
 */
template <typename T>
inline NB_NOINLINE std::shared_ptr<T>
shared_from_python(T *ptr, handle h) noexcept {
    if (ptr)
        return std::shared_ptr<T>(ptr, py_deleter{ h.inc_ref().ptr() });
    else
        return std::shared_ptr<T>(nullptr);
}

inline NB_NOINLINE void shared_from_cpp(std::shared_ptr<void> &&ptr,
                                        PyObject *o) noexcept {
    NB_CALL(keep_alive_ptr)(NB_CTX, o, new std::shared_ptr<void>(std::move(ptr)),
               [](void *p) noexcept { delete (std::shared_ptr<void> *) p; });
}

template <typename T> struct type_caster<std::shared_ptr<T>> {
    static constexpr bool IsClass = true;
    using Caster = make_caster<T>;
    using Td = std::decay_t<T>;
    // CXX_PYTHON_RULES FORK
    static constexpr bool IsGeneric =
        std::is_base_of_v<CXX_PYTHON_RULES_NAMESPACE::GenericObject, Td>;

    NB_TYPE_CASTER(std::shared_ptr<T>, Caster::Name)

    static_assert(is_base_caster_v<Caster>,
                  "Conversion of ``shared_ptr<T>`` requires that ``T`` is "
                  "handled by nanobind's regular class binding mechanism. "
                  "However, a type caster was registered to intercept this "
                  "particular type, which is not allowed.");

    bool from_python(handle src, uint32_t flags,
                     cleanup_list *cleanup) noexcept {
        // CXX_PYTHON_RULES FORK: None is an empty pointer, only where it
        // is allowed: an argument declared .none() (accepts_none; the
        // dispatcher refuses None for any other top level argument), and an
        // element of a list, vector, map or optional given for such an
        // argument (their casters pass the argument's flags down). So
        // IgcArray([None]) is a TypeError, not a null pointer that crashes
        // later (geocal code quality review BA6, framework DR32: None only
        // where C++ accepts a null). nb::cast (cast_flags::manual) refuses
        // it too: bind_vector's constructor and extend convert each element
        // with nb::cast. The rules library's own nb::cast uses that need a
        // null (a python override returning None, override_result; a
        // pickled vector holding one, pickle_vector) check for None first.
        if (src.is_none()) {
            if (!(flags & (uint32_t) cast_flags::accepts_none))
                return false;
            value = nullptr;
            return true;
        }
        Caster caster;
        if (!caster.from_python(src, flags & ~(uint32_t) cast_flags::convert,
                                cleanup)) {
            // CXX_PYTHON_RULES FORK: try the registry (only in the second,
            // converting pass of overload resolution, so an exact match in
            // another overload wins).
            if constexpr (IsGeneric) {
                if (flags & (uint32_t) cast_flags::convert) {
                    try {
                        auto g = CXX_PYTHON_RULES_NAMESPACE::nbreg::to_generic(src);
                        if (g) {
                            value = std::dynamic_pointer_cast<T>(g);
                            return (bool) value;
                        }
                    } catch (...) {
                    }
                }
            }
            return false;
        }

        Td *ptr = caster.operator Td *();
        if constexpr (has_shared_from_this_v<T>) {
            if (ptr) {
                // Guard against concurrent conversions of the same object,
                // which would race on its internal 'weak_this' member
                ft_object_guard guard(src);
                if (auto sp = ptr->weak_from_this().lock()) {
                    // There is already a C++ shared_ptr for this object. Use it.
                    // CXX_PYTHON_RULES FORK: dynamic, the enable_shared_from_this
                    // base can be behind a virtual base.
                    value = std::dynamic_pointer_cast<T>(std::move(sp));
                    return true;
                }
                // Otherwise create a new one. Use shared_from_python<T>(...)
                // so that future calls to ptr->shared_from_this() can share
                // ownership with it.
                value = shared_from_python(ptr, src);
                return true;
            }
            value = shared_from_python(ptr, src);
        } else {
            value = std::static_pointer_cast<T>(
                shared_from_python(static_cast<void *>(ptr), src));
        }
        return true;
    }

    static handle from_cpp(const Value &value, rv_policy,
                           cleanup_list *cleanup) noexcept {
        bool is_new = false;
        handle result;

        Td *ptr = (Td *) value.get();
        const std::type_info *type = &typeid(Td);

        constexpr bool has_type_hook =
            !std::is_base_of_v<std::false_type, type_hook<Td>>;
        if constexpr (has_type_hook)
            type = type_hook<Td>::get(ptr);

        const std::type_info *type_p = nullptr;
        void *put_ptr = (void *) ptr;
        if constexpr (IsGeneric && !has_type_hook) {
            // CXX_PYTHON_RULES FORK: most derived registered type.
            if (ptr) {
                auto *g = static_cast<CXX_PYTHON_RULES_NAMESPACE::GenericObject *>(
                    const_cast<std::remove_const_t<Td> *>(ptr));
                const auto *e = CXX_PYTHON_RULES_NAMESPACE::nbreg::find(typeid(*g));
                if (e) {
                    if (void *p = e->from_generic(g)) {
                        put_ptr = p;
                        type = e->bound;
                    }
                }
            }
        } else if constexpr (std::is_polymorphic_v<Td>) {
            type_p = (!has_type_hook && ptr) ? &typeid(*ptr) : nullptr;
        }

        result = NB_CALL(nb_type_put)(NB_CTX_C(cleanup), type, type_p, put_ptr,
                                      rv_policy::reference, cleanup, &is_new);

        if (is_new) {
            std::shared_ptr<void> pp;
            if constexpr (std::is_const_v<T>)
                pp = std::static_pointer_cast<void>(std::const_pointer_cast<Td>(value));
            else
                pp = std::static_pointer_cast<void>(value);
            shared_from_cpp(std::move(pp), result.ptr());
        }

        return result;
    }
};

NAMESPACE_END(detail)
NAMESPACE_END(NB_NAMESPACE)
