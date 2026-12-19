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
#ifndef XYZ_PROTOCOL_MEMBER_FUNCTION_THUNKS_HH_
#define XYZ_PROTOCOL_MEMBER_FUNCTION_THUNKS_HH_

#include <meta>
#include <utility>

#include "xyz/detail/overload_spec.hh"
#include "xyz/detail/vtable.hh"

namespace xyz::detail {

// Vanishing-this-pointer thunk for one overload of a synthesised named
// member function. A generated `member_base` holds it as its sole data
// member, named after the interface method, giving
// `p.member_function_name(args)` call syntax.
template <typename FnPtrType, typename EnclosingType, typename ProtocolType,
          typename Vtable, std::meta::info Member,
          member_qualifiers MemberQualifiers>
struct member_function_thunk {
  static_assert(false,
                "Unspecialized member_function_thunk cannot be instantiated.");
};

template <typename R, typename... Args, bool IsNoexcept, typename EnclosingType,
          typename ProtocolType, typename Vtable, std::meta::info Member,
          member_qualifiers MemberQualifiers>
struct member_function_thunk<R (*)(Args...) noexcept(IsNoexcept), EnclosingType,
                             ProtocolType, Vtable, Member, MemberQualifiers> {
  R operator()(Args... args) noexcept(IsNoexcept)
    requires(MemberQualifiers == member_qualifiers::unqualified)
  {
    auto* enclosing = reinterpret_cast<EnclosingType*>(this);
    auto* protocol_object = static_cast<ProtocolType*>(enclosing);
    return call_through_vtable<Member, Vtable>(
        protocol_object, protocol_object->xyz_protocol_vtable_,
        protocol_object->xyz_protocol_erased_object(),
        std::forward<Args>(args)...);
  }

  R operator()(Args... args) const noexcept(IsNoexcept)
    requires(MemberQualifiers == member_qualifiers::const_qualified)
  {
    const auto* enclosing = reinterpret_cast<const EnclosingType*>(this);
    const auto* protocol_object = static_cast<const ProtocolType*>(enclosing);
    return call_through_vtable<Member, Vtable>(
        protocol_object, protocol_object->xyz_protocol_vtable_,
        protocol_object->xyz_protocol_erased_object(),
        std::forward<Args>(args)...);
  }

  R operator()(Args... args) & noexcept(IsNoexcept)
    requires(MemberQualifiers == member_qualifiers::lvalue_qualified)
  {
    auto* enclosing = reinterpret_cast<EnclosingType*>(this);
    auto* protocol_object = static_cast<ProtocolType*>(enclosing);
    return call_through_vtable<Member, Vtable>(
        protocol_object, protocol_object->xyz_protocol_vtable_,
        protocol_object->xyz_protocol_erased_object(),
        std::forward<Args>(args)...);
  }

  R operator()(Args... args) const& noexcept(IsNoexcept)
    requires(MemberQualifiers == member_qualifiers::const_lvalue_qualified)
  {
    const auto* enclosing = reinterpret_cast<const EnclosingType*>(this);
    const auto* protocol_object = static_cast<const ProtocolType*>(enclosing);
    return call_through_vtable<Member, Vtable>(
        protocol_object, protocol_object->xyz_protocol_vtable_,
        protocol_object->xyz_protocol_erased_object(),
        std::forward<Args>(args)...);
  }

  R operator()(Args... args) && noexcept(IsNoexcept)
    requires(MemberQualifiers == member_qualifiers::rvalue_qualified)
  {
    auto* enclosing = reinterpret_cast<EnclosingType*>(this);
    auto* protocol_object = static_cast<ProtocolType*>(enclosing);
    return call_through_vtable<Member, Vtable>(
        protocol_object, protocol_object->xyz_protocol_vtable_,
        protocol_object->xyz_protocol_erased_object(),
        std::forward<Args>(args)...);
  }

  R operator()(Args... args) const&& noexcept(IsNoexcept)
    requires(MemberQualifiers == member_qualifiers::const_rvalue_qualified)
  {
    const auto* enclosing = reinterpret_cast<const EnclosingType*>(this);
    const auto* protocol_object = static_cast<const ProtocolType*>(enclosing);
    return call_through_vtable<Member, Vtable>(
        protocol_object, protocol_object->xyz_protocol_vtable_,
        protocol_object->xyz_protocol_erased_object(),
        std::forward<Args>(args)...);
  }

 protected:
  // Only `member_function_overload_set` may create or copy a thunk.
  member_function_thunk() = default;
  ~member_function_thunk() = default;
  member_function_thunk(const member_function_thunk&) = default;
  member_function_thunk(member_function_thunk&&) = default;
  member_function_thunk& operator=(const member_function_thunk&) = default;
  member_function_thunk& operator=(member_function_thunk&&) = default;
};

// The `member_function_thunk` specialisation for an `overload_spec`.
template <typename OverloadSpec, typename EnclosingType, typename ProtocolType,
          typename Vtable>
struct member_function_thunk_for;

template <std::meta::info Member, member_qualifiers MemberQualifiers,
          typename EnclosingType, typename ProtocolType, typename Vtable>
struct member_function_thunk_for<overload_spec<Member, MemberQualifiers>,
                                 EnclosingType, ProtocolType, Vtable> {
  // clang-format off
  using type = typename[:substitute(
      ^^member_function_thunk, {function_pointer_type_of(Member), ^^EnclosingType, ^^ProtocolType, ^^Vtable,
                       std::meta::reflect_constant(Member),
                       std::meta::reflect_constant(MemberQualifiers)}):];
  // clang-format on
};

template <typename Spec, typename EnclosingType, typename ProtocolType,
          typename Vtable>
using member_function_thunk_t =
    member_function_thunk_for<Spec, EnclosingType, ProtocolType, Vtable>::type;

// The overload set for one synthesised named member function: a
// `member_function_thunk` per overload, with every operator() brought into
// scope so that overload resolution among them works as for a member function
// of the interface.
template <typename EnclosingType, typename ProtocolType, typename Vtable,
          typename... OverloadSpecs>
struct member_function_overload_set
    : member_function_thunk_t<OverloadSpecs, EnclosingType, ProtocolType,
                              Vtable>... {
  using member_function_thunk_t<OverloadSpecs, EnclosingType, ProtocolType,
                                Vtable>::operator()...;

 private:
  friend EnclosingType;
  member_function_overload_set() = default;
  ~member_function_overload_set() = default;
  member_function_overload_set(const member_function_overload_set&) = default;
  member_function_overload_set(member_function_overload_set&&) = default;
  member_function_overload_set& operator=(const member_function_overload_set&) =
      default;
  member_function_overload_set& operator=(member_function_overload_set&&) =
      default;
};

}  // namespace xyz::detail

#endif  // XYZ_PROTOCOL_MEMBER_FUNCTION_THUNKS_HH_
