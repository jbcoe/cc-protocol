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
#ifndef XYZ_PROTOCOL_PROTOCOL_WRAPPERS_HH_
#define XYZ_PROTOCOL_PROTOCOL_WRAPPERS_HH_

#include <algorithm>
#include <meta>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "xyz/detail/conformance.hh"
#include "xyz/detail/conversion_thunks.hh"
#include "xyz/detail/member_function_thunks.hh"
#include "xyz/detail/operator_thunks.hh"
#include "xyz/detail/overload_spec.hh"

namespace xyz::detail {

// How generated wrappers treat the const-qualification of interface members.
enum class const_policy {
  // `protocol<I>`: as declared in `I`, so `const protocol<I>` exposes only the
  // const member functions of `I` (const propagates).
  propagate,
  // `protocol_view<I>`: every wrapper is const-qualified regardless of `I`
  // (shallow const, as for `std::span`).
  constify,
  // `protocol_view<const I>`: only the const member functions of `I`.
  only_const,
};

// Returns `true` if `member` if forwarded under `ConstPolicy`.
template <const_policy ConstPolicy>
consteval bool is_forwarded_member_function(
    std::meta::info member, std::span<const std::meta::info> members) {
  switch (ConstPolicy) {
    case const_policy::propagate:
      // `protocol<T>` propagates const through forwarded member function calls
      // so supports const and non-const qualified member functions.
      return true;
    case const_policy::only_const:
      // `protocol_view<const T>` forwards only const-qualified member
      // functions that can be called on an lvalue.
      return is_const(member) && !is_rvalue_reference_qualified(member);
    case const_policy::constify:
      // `protocol_view<T>` is a view type: overload resolution through
      // a const and non-const access path must yield the same result.
      // A const-qualified member function is only given a forwarding wrapper if
      // no non-const-qualified member with the same name and parameters exists.
      // (Aside: Oh the double negatives! If only `mutable` was the keyword.)
      // The viewed object is an lvalue, so `&&` members are neither forwarded
      // nor preferred to a const-qualified member.
      if (is_rvalue_reference_qualified(member)) {
        return false;
      } else if (!is_const(member)) {
        return true;
      } else {
        return std::ranges::none_of(members, [&](std::meta::info other) {
          return member != other && !is_rvalue_reference_qualified(other) &&
                 same_name_and_parameters(member, other);
        });
      }
  }
  std::unreachable();
}

// Throws if the conversion functions `protocol_view<T>` forwards differ in
// constness. Conversion functions to different target types compete in
// overload resolution, and a non-const object prefers a non-const one, as its
// implicit object parameter binds without adding `const`. Every wrapper on
// the view is const-qualified, so that preference would be lost and the view
// could select a different conversion function than the viewed object.
consteval void reject_conversion_functions_of_mixed_constness(
    std::span<const std::meta::info> members) {
  std::meta::info first = {};
  for (std::meta::info member : members) {
    if (!is_conversion_function(member) ||
        !is_forwarded_member_function<const_policy::constify>(member,
                                                              members)) {
      continue;
    }
    if (first == std::meta::info{}) {
      first = member;
    } else if (is_const(member) != is_const(first)) {
      throw std::runtime_error(
          "conversion functions '" + std::string(display_string_of(first)) +
          "' and '" + std::string(display_string_of(member)) +
          "' differ in constness, which is not supported in a protocol_view "
          "interface");
    }
  }
}

// A single-member base wrapping the overload set for one interface member
// function name, named after that method (giving the
// `p.member_function_name(args)` call syntax).
template <std::meta::info Member, typename ProtocolType, typename Vtable,
          typename... OverloadSpecs>
struct member_base_generator {
  struct xyz_protocol_member_base;
  consteval {
    // clang-format off
    std::meta::info thunk_type = substitute(
        ^^member_function_overload_set, {^^xyz_protocol_member_base, ^^ProtocolType, ^^Vtable, ^^OverloadSpecs...});

    // clang-p2996 deprecates data_member_options::no_unique_address in
    // favour of a fork-specific attributes member that GCC does not have,
    // so the warning is silenced here rather than moving off the standard
    // field.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    define_aggregate(
      ^^xyz_protocol_member_base, {data_member_spec(thunk_type,
                             std::meta::data_member_options{
                              .name = identifier_of(Member),
                              .no_unique_address = true
                            })});
#pragma GCC diagnostic pop
    // clang-format on
  }
};

template <std::meta::info Member, typename ProtocolType, typename Vtable,
          typename... OverloadSpecs>
using member_base_t =
    member_base_generator<Member, ProtocolType, Vtable,
                          OverloadSpecs...>::xyz_protocol_member_base;

// Combines the single-member base types and overload sets produced by
// `member_base_generator`, `xyz_protocol_operator_overload_set` and
// `xyz_protocol_conversion_overload_set` into one type via multiple
// inheritance. The classes that become bases of `protocol` and `protocol_view`
// carry the `xyz_protocol_` prefix: their names are found by member lookup on
// the protocol, so would hide an interface member function of the same name.
template <typename... MemberBases>
struct xyz_protocol_member_bases_wrapper : MemberBases... {};

// Returns a `xyz_protocol_member_bases_wrapper` to enable forwarding of named
// member functions, operators and conversion functions.
// TODO: Rewrite this hard-to-read function.
template <std::meta::info InterfaceType, typename ProtocolType, typename Vtable,
          const_policy ConstPolicy>
consteval std::meta::info generate_member_bases_wrapper() {
  std::span<const std::meta::info> members =
      protocol_interface_functions_of<InterfaceType>;
  if (ConstPolicy == const_policy::constify) {
    reject_conversion_functions_of_mixed_constness(members);
  }
  std::vector<std::meta::info> member_base_types;
  std::vector<std::meta::info> matched_members;
  for (std::meta::info member : members) {
    // Find unique names/operators.
    if (contains_same_name(matched_members, member)) continue;
    matched_members.push_back(member);

    // Collect overloads.
    std::vector<std::meta::info> overload_specs;
    for (std::meta::info overload : members) {
      if (!same_name(overload, member) ||
          !is_forwarded_member_function<ConstPolicy>(overload, members))
        continue;
      const member_qualifiers qualifiers =
          ConstPolicy == const_policy::propagate
              ? member_qualifiers_of(overload)
              : member_qualifiers::const_qualified;
      // clang-format off
      overload_specs.push_back(substitute(
          ^^overload_spec, {reflect_constant(overload),
                            std::meta::reflect_constant(qualifiers)}));
      // clang-format on
    }
    if (overload_specs.empty()) continue;

    std::vector<std::meta::info> member_base_args;
    if (has_identifier(member)) {
      member_base_args.push_back(reflect_constant(member));
    } else if (is_operator_function(member)) {
      member_base_args.push_back(reflect_constant(operator_of(member)));
    } else if (is_conversion_function(member)) {
      member_base_args.push_back(dealias(return_type_of(member)));
    } else {
      std::unreachable();
    }
    member_base_args.push_back(^^ProtocolType);
    member_base_args.push_back(^^Vtable);
    member_base_args.append_range(overload_specs);
    if (has_identifier(member)) {
      member_base_types.push_back(
          substitute(^^member_base_t, member_base_args));
    } else if (is_operator_function(member)) {
      member_base_types.push_back(
          substitute(^^xyz_protocol_operator_overload_set, member_base_args));
    } else if (is_conversion_function(member)) {
      member_base_types.push_back(
          substitute(^^xyz_protocol_conversion_overload_set, member_base_args));
    } else {
      std::unreachable();
    }
  }
  return substitute(^^xyz_protocol_member_bases_wrapper, member_base_types);
}

// The generated wrapper type for `T`: a `xyz_protocol_member_bases_wrapper`
// specialisation with named members with `operator()` for each public,
// non-special, member function from `T` selected by `ConstPolicy`.
template <typename T, typename ProtocolType, typename Vtable,
          const_policy ConstPolicy>
using protocol_wrappers_t =
    typename[:generate_member_bases_wrapper<^^T, ProtocolType, Vtable,
                                            ConstPolicy>():];

}  // namespace xyz::detail

#endif  // XYZ_PROTOCOL_PROTOCOL_WRAPPERS_HH_
