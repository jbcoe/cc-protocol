"""
Generate xyz/detail/operator_thunks.hh to an output file.

C++26 reflection cannot generate operator overloads so we resort to Python.
"""

import argparse
import shutil
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class OperatorDefinition:
    """A C++ member operator."""

    meta_enum_name: str
    symbol: str
    unary_only: bool = False
    variadic_template: bool = True
    comment: str | None = None


OPERATORS: tuple[OperatorDefinition, ...] = (
    OperatorDefinition("op_parentheses", "()"),
    OperatorDefinition("op_square_brackets", "[]", comment="// operator []"),
    OperatorDefinition(
        "op_arrow",
        "->",
        unary_only=True,
        variadic_template=True,
        comment="// operator ->",
    ),
    OperatorDefinition("op_star", "*", comment="// operator *"),
    OperatorDefinition("op_arrow_star", "->*"),
    OperatorDefinition(
        "op_tilde",
        "~",
        unary_only=True,
        variadic_template=False,
        comment=(
            "// operator~: always unary as a member"
            " (the language forbids a parameter),\n"
            "// so this uses a fixed R(*)() rather than"
            " the generic R(*)(Args...) shape."
        ),
    ),
    OperatorDefinition(
        "op_exclamation",
        "!",
        unary_only=True,
        variadic_template=False,
        comment=(
            "// operator!: always unary as a member, for the same reason as operator~."
        ),
    ),
    OperatorDefinition("op_plus", "+"),
    OperatorDefinition("op_minus", "-"),
    OperatorDefinition("op_slash", "/"),
    OperatorDefinition("op_percent", "%"),
    OperatorDefinition("op_caret", "^"),
    OperatorDefinition("op_ampersand", "&"),
    OperatorDefinition("op_pipe", "|"),
    OperatorDefinition("op_plus_equals", "+="),
    OperatorDefinition("op_minus_equals", "-="),
    OperatorDefinition("op_star_equals", "*="),
    OperatorDefinition("op_slash_equals", "/="),
    OperatorDefinition("op_percent_equals", "%="),
    OperatorDefinition("op_caret_equals", "^="),
    OperatorDefinition("op_ampersand_equals", "&="),
    OperatorDefinition("op_pipe_equals", "|="),
    OperatorDefinition("op_ampersand_ampersand", "&&"),
    OperatorDefinition("op_pipe_pipe", "||"),
    OperatorDefinition("op_less_less", "<<"),
    OperatorDefinition("op_greater_greater", ">>"),
    OperatorDefinition("op_less_less_equals", "<<="),
    OperatorDefinition("op_greater_greater_equals", ">>="),
    OperatorDefinition("op_plus_plus", "++"),
    OperatorDefinition("op_minus_minus", "--"),
    OperatorDefinition("op_comma", ","),
    OperatorDefinition("op_equals_equals", "=="),
    OperatorDefinition("op_exclamation_equals", "!="),
    OperatorDefinition("op_less", "<"),
    OperatorDefinition("op_less_equals", "<="),
    OperatorDefinition("op_greater", ">"),
    OperatorDefinition("op_greater_equals", ">="),
    OperatorDefinition("op_spaceship", "<=>"),
)

HEADER_PROLOGUE = """\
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
#ifndef XYZ_PROTOCOL_OPERATOR_THUNKS_HH_
#define XYZ_PROTOCOL_OPERATOR_THUNKS_HH_

#include <meta>
#include <utility>

#include "xyz/detail/overload_spec.hh"
#include "xyz/detail/vtable.hh"

namespace xyz::detail {

// Thunk for one overload of a synthesised call operator. `operator()` can't
// be reached through a named member, so `xyz_protocol_operator_overload_set`
// derives from this thunk directly instead of holding it as a data member,
// letting `ProtocolType` be recovered with a plain static_cast.
template <std::meta::operators Operator, typename FnPtrType,
          typename ProtocolType, typename Vtable, std::meta::info Member,
          member_qualifiers MemberQualifiers>
struct xyz_protocol_operator_thunk {
  static_assert(
      false,
      "Unspecialized xyz_protocol_operator_thunk cannot be instantiated.");
};

// The overload set for a synthesised operator X inheriting from an
// `xyz_protocol_operator_thunk` for each overload.
template <std::meta::operators Operator, typename ProtocolType, typename Vtable,
          typename... OverloadSpecs>
struct xyz_protocol_operator_overload_set {
  static_assert(false,
                "Unspecialized xyz_protocol_operator_overload_set cannot be "
                "instantiated.");
};

// The `xyz_protocol_operator_thunk` specialisation for an `overload_spec`.
template <typename OverloadSpec, typename ProtocolType, typename Vtable>
struct operator_thunk_for;

template <std::meta::info Member, member_qualifiers MemberQualifiers,
          typename ProtocolType, typename Vtable>
struct operator_thunk_for<overload_spec<Member, MemberQualifiers>, ProtocolType,
                          Vtable> {
  // clang-format off
  using type =
      typename[:substitute(^^xyz_protocol_operator_thunk,
                    {
                        std::meta::reflect_constant(operator_of(Member)),
                        function_pointer_type_of(Member),
                         ^^ProtocolType, ^^Vtable,
                        std::meta::reflect_constant(Member),
                        std::meta::reflect_constant(MemberQualifiers)
                    }):];
  // clang-format on
};

template <typename OverloadSpec, typename ProtocolType, typename Vtable>
using operator_thunk_t =
    operator_thunk_for<OverloadSpec, ProtocolType, Vtable>::type;
"""

HEADER_EPILOGUE = """\
}  // namespace xyz::detail

#endif  // XYZ_PROTOCOL_OPERATOR_THUNKS_HH_
"""


def render_operator_block(operator_definition: OperatorDefinition) -> str:
    """Render the thunk and overload-set specializations for one operator."""
    meta_enum_name = operator_definition.meta_enum_name
    symbol = operator_definition.symbol
    if operator_definition.variadic_template:
        template_parameters = (
            "typename R, typename... Args, bool IsNoexcept, typename ProtocolType,\n"
            "          typename Vtable, std::meta::info Member,\n"
            "          member_qualifiers MemberQualifiers"
        )
        function_pointer_type = "R (*)(Args...) noexcept(IsNoexcept)"
    else:
        template_parameters = (
            "typename R, bool IsNoexcept, typename ProtocolType,\n"
            "          typename Vtable, std::meta::info Member,\n"
            "          member_qualifiers MemberQualifiers"
        )
        function_pointer_type = "R (*)() noexcept(IsNoexcept)"

    if operator_definition.unary_only:
        parameter_list = ""
        forwarded_arguments = ""
    else:
        parameter_list = "Args... args"
        forwarded_arguments = ",\n        std::forward<Args>(args)..."

    comment = operator_definition.comment or f"// operator{symbol}"
    using_operator_name = f"operator{symbol} " if symbol == "," else f"operator{symbol}"

    return f"""\
{comment}
template <{template_parameters}>
struct xyz_protocol_operator_thunk<
    std::meta::operators::{meta_enum_name},
    {function_pointer_type},
    ProtocolType, Vtable, Member, MemberQualifiers> {{
  R operator{symbol}({parameter_list}) noexcept(IsNoexcept)
    requires(MemberQualifiers == member_qualifiers::unqualified)
  {{
    auto* protocol_object = static_cast<ProtocolType*>(this);
    return call_through_vtable<Member, Vtable>(
        protocol_object, protocol_object->xyz_protocol_vtable_,
        protocol_object->xyz_protocol_erased_object(){forwarded_arguments});
  }}

  R operator{symbol}({parameter_list}) const noexcept(IsNoexcept)
    requires(MemberQualifiers == member_qualifiers::const_qualified)
  {{
    const auto* protocol_object = static_cast<const ProtocolType*>(this);
    return call_through_vtable<Member, Vtable>(
        protocol_object, protocol_object->xyz_protocol_vtable_,
        protocol_object->xyz_protocol_erased_object(){forwarded_arguments});
  }}

 protected:
  xyz_protocol_operator_thunk() = default;
  ~xyz_protocol_operator_thunk() = default;
  xyz_protocol_operator_thunk(const xyz_protocol_operator_thunk&) = default;
  xyz_protocol_operator_thunk(xyz_protocol_operator_thunk&&) = default;
  xyz_protocol_operator_thunk& operator=(const xyz_protocol_operator_thunk&) =
      default;
  xyz_protocol_operator_thunk& operator=(xyz_protocol_operator_thunk&&) =
      default;
}};

template <typename ProtocolType, typename Vtable, typename... OverloadSpecs>
struct xyz_protocol_operator_overload_set<
    std::meta::operators::{meta_enum_name}, ProtocolType, Vtable,
    OverloadSpecs...>
    : operator_thunk_t<OverloadSpecs, ProtocolType, Vtable>... {{
  using operator_thunk_t<OverloadSpecs, ProtocolType, Vtable>::{using_operator_name}...;

 protected:
  xyz_protocol_operator_overload_set() = default;
  ~xyz_protocol_operator_overload_set() = default;
  xyz_protocol_operator_overload_set(
      const xyz_protocol_operator_overload_set&) = default;
  xyz_protocol_operator_overload_set(xyz_protocol_operator_overload_set&&) =
      default;
  xyz_protocol_operator_overload_set& operator=(
      const xyz_protocol_operator_overload_set&) = default;
  xyz_protocol_operator_overload_set& operator=(
      xyz_protocol_operator_overload_set&&) = default;
}};
"""


def generate_header() -> str:
    """Return the full contents of xyz/detail/operator_thunks.hh."""
    sections = [HEADER_PROLOGUE]
    sections.extend(render_operator_block(operator) for operator in OPERATORS)
    sections.append(HEADER_EPILOGUE)
    return "\n".join(sections)


DEFAULT_OUTPUT_PATH = (
    Path(__file__).resolve().parent.parent / "xyz" / "detail" / "operator_thunks.hh"
)


def format_cpp(source: str, output_path: Path) -> str:
    """Format generated C++ source with clang-format."""
    clang_format = shutil.which("clang-format")
    if clang_format is None:
        sibling = Path(sys.executable).resolve().parent / "clang-format"
        if sibling.is_file():
            clang_format = str(sibling)
    if clang_format is None:
        raise FileNotFoundError("clang-format not found on PATH or next to Python")
    completed = subprocess.run(
        [clang_format, f"--assume-filename={output_path}"],
        input=source,
        text=True,
        capture_output=True,
        check=True,
    )
    return completed.stdout


def main() -> None:
    """Write the generated operator thunks header to the requested output path."""
    argument_parser = argparse.ArgumentParser(
        description="Generate xyz/detail/operator_thunks.hh."
    )
    argument_parser.add_argument(
        "--output",
        type=Path,
        default=DEFAULT_OUTPUT_PATH,
        help="Output file path (default: xyz/detail/operator_thunks.hh).",
    )
    parsed_arguments = argument_parser.parse_args()
    output_path: Path = parsed_arguments.output
    output_path.parent.mkdir(parents=True, exist_ok=True)
    formatted_header = format_cpp(generate_header(), output_path)
    output_path.write_text(formatted_header, encoding="utf-8")


if __name__ == "__main__":
    main()
