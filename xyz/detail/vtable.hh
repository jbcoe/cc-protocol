/* Copyright (c) 2025 The XYZ Protocol Authors. All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
==============================================================================*/
#ifndef XYZ_PROTOCOL_VTABLE_HH_
#define XYZ_PROTOCOL_VTABLE_HH_

#include <cassert>
#include <meta>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

#include "xyz/detail/conformance.hh"
#include "xyz/detail/name_mangling.hh"
#include "xyz/detail/overload_spec.hh"
#include "xyz/detail/protocol_traits.hh"
#include "xyz/detail/small_buffer.hh"

namespace xyz::detail {

// The mangled name of `Member`, computed once per distinct `Member`.
template <std::meta::info Member>
constexpr inline auto mangled_name_of =
    std::define_static_string(xyz::detail::mangle(Member));

// The `VtableType` entry named after the mangled member function `Member`.
template <std::meta::info VtableType, std::meta::info Member>
consteval std::meta::info find_vtable_entry() {
  std::string_view name = mangled_name_of<Member>;
  std::vector<std::meta::info> entries = nonstatic_data_members_of(
      VtableType, std::meta::access_context::unprivileged());
  for (std::meta::info entry : entries) {
    if (identifier_of(entry) == name) return entry;
  }
  throw std::runtime_error("find_vtable_entry: no entry named '" +
                           std::string(name) + "'");
}

// Asserts that `entry`, a member function entry a call has loaded from the
// vtable of a protocol, is not null, as the entries of the valueless vtable
// are. A function of its own so that coverage attributes the branch here and
// not to every call.
template <typename Entry>
constexpr void assert_not_valueless([[maybe_unused]] Entry entry) noexcept {
  assert(entry != nullptr &&
         "cannot call member function of valueless protocol");
}

// Calls the `Vtable` entry for `Member`. `Vtable` is named by the caller, not
// deduced: an owning vtable that derives from it converts at the call, so the
// type searched for the entry is the type the entry is spliced into.
template <std::meta::info Member, typename Vtable, typename ProtocolObject,
          typename Object, typename... Args>
[[gnu::always_inline]] inline decltype(auto) call_through_vtable(
    [[maybe_unused]] ProtocolObject* protocol_object, const Vtable* vtable,
    Object object, Args&&... args) {
  constexpr std::meta::info vtable_entry =
      find_vtable_entry<^^Vtable, Member>();
  if constexpr (is_protocol_v<std::remove_cv_t<ProtocolObject>>) {
    assert_not_valueless(vtable->[:vtable_entry:]);
  }
  return vtable->[:vtable_entry:](object, std::forward<Args>(args)...);
}

// Returns a list of data_member_spec values, one for each member function
// implemented by `protocol`, each describing a vtable function pointer with
// signature R(*)(Erased*, Args...) noexcept(...) for a mutable interface
// method, or R(*)(const Erased*, Args...) noexcept(...) for a const one, named
// by the member function's mangled signature (see `xyz::detail::mangle`).
template <std::meta::info interface_type, std::meta::info erased_type>
consteval std::vector<std::meta::info> generate_vtable_specs() {
  std::vector<std::meta::info> function_pointer_specs;

  function_pointer_specs.push_back(data_member_spec(
      ^^const std::type_info*, {
                                   .name = "xyz_protocol_typeid"}));

  template for (constexpr std::meta::info member :
                protocol_interface_functions_of<interface_type>) {
    // A const method takes `const Erased*`, matching the constness of the
    // access path it's called through.
    std::meta::info object_parameter_type =
        add_pointer(is_const(member) ? add_const(erased_type) : erased_type);
    std::meta::info fn_ptr_type =
        function_pointer_type_of(member, {object_parameter_type});

    // GCC UBSAN workaround: `std::string`'s pointer-taking constructors have a
    // null check GCC trunk can't constant-fold under `-fsanitize=undefined`,
    // even though `mangled_name_of<member>` is never null. The iterator-pair
    // constructor has no such check.
    std::string_view cached_name = mangled_name_of<member>;
    function_pointer_specs.push_back(data_member_spec(
        fn_ptr_type,
        std::meta::data_member_options{
            .name = std::string(cached_name.begin(), cached_name.end())}));
  }
  return function_pointer_specs;
}

// Generates a vtable with named function pointers for each public,
// non-special, member function from `T`. Name mangling ensures that
// names for overloads are unique.
template <typename T, typename Erased>
struct vtable_generator {
  struct type;
  consteval {
    define_aggregate(^^type, generate_vtable_specs<^^T, ^^Erased>());
  }
};

// The vtable whose entries take the address of the object.
template <typename T>
using vtable_t = typename vtable_generator<T, void>::type;

// The vtable whose entries take the storage of a `protocol`, which holds the
// object.
template <typename T>
using storage_vtable_t =
    typename vtable_generator<T, small_buffer_storage>::type;

// Finds the `U` that a `vtable_t` entry is passed the address of.
template <typename U>
struct view_object_access {
  static U* object(void* object) noexcept {
    return std::launder(static_cast<U*>(object));
  }

  static const U* object(const void* object) noexcept {
    return std::launder(static_cast<const U*>(object));
  }
};

// Returns `true` if `member` can only be called on an rvalue: it is `&&`
// qualified or has an explicit object parameter of rvalue reference type.
consteval bool requires_rvalue_object(std::meta::info member) {
  if (is_rvalue_reference_qualified(member)) return true;
  std::vector<std::meta::info> params = parameters_of(member);
  return !params.empty() && is_explicit_object_parameter(params.front()) &&
         is_rvalue_reference_type(type_of(params.front()));
}

// Trampolines translate type-erased calls to vtable functions to member
// function calls on the underlying (owned or viewed) object, which
// `Access::object` finds from the erased object.
template <typename FnPtrType, typename Access, std::meta::info CandidateMember>
struct trampoline;

template <typename R, typename Object, typename... Args, bool Noexcept,
          typename Access, std::meta::info CandidateMember>
struct trampoline<R (*)(Object, Args...) noexcept(Noexcept), Access,
                  CandidateMember> {
  static R operator()(Object object, Args... args) noexcept(Noexcept) {
    if constexpr (requires_rvalue_object(CandidateMember)) {
      return std::move(*Access::object(object)).[:CandidateMember:](
          std::forward<Args>(args)...);
    } else {
      return Access::object(object)->[:CandidateMember:](
          std::forward<Args>(args)...);
    }
  }
};

// Builds a `Vtable` for the interface `T` whose entries call through to the
// corresponding member of `U`, which `Access` finds from the erased object.
// For `protocol_view` some vtable entries may be unused due to const
// qualifiers. We opt for simple vtable construction logic and rely on
// generation of forwarding wrappers to determine which functions are forwarded.
template <typename Vtable, typename T, typename U, typename Access>
consteval Vtable make_vtable() {
  Vtable vtable{};

  vtable.xyz_protocol_typeid = &typeid(U);

  template for (constexpr std::meta::info member :
                protocol_interface_functions_of<^^T>) {
    constexpr std::meta::info vtable_member =
        find_vtable_entry<^^Vtable, member>();
    using FnPtrType = typename[:type_of(vtable_member):];
    constexpr std::meta::info candidate = find_conforming_member<member, ^^U>();
    vtable.[:vtable_member:] = &trampoline<FnPtrType, Access,
                                           candidate>::operator();
  }
  return vtable;
}

// The shared, compile-time vtable every protocol_view<T> (or
// protocol_view<const T>) that views a `U` points to.
template <typename T, typename U>
inline constexpr vtable_t<T> view_vtable_for =
    make_vtable<vtable_t<T>, T, U, view_object_access<U>>();

// A vtable for `T` with no member function entries, describing no object.
template <typename T>
consteval vtable_t<T> make_null_view_vtable() {
  vtable_t<T> vtable{};
  vtable.xyz_protocol_typeid = &typeid(void);
  return vtable;
}

// The vtable a view of a valueless protocol<T> points to.
template <typename T>
inline constexpr vtable_t<T> null_view_vtable_for = make_null_view_vtable<T>();

}  // namespace xyz::detail

#endif  // XYZ_PROTOCOL_VTABLE_HH_
