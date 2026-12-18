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
#ifndef XYZ_PROTOCOL_COMPARISONS_PROXY_MACHINE_CODE_PROXY_CASES_H_
#define XYZ_PROTOCOL_COMPARISONS_PROXY_MACHINE_CODE_PROXY_CASES_H_

// The `proxy` half of the machine-code comparison in README.md. Every
// declaration here has a counterpart of the same name in protocol_cases.h.

#include <proxy/proxy.h>

#include <typeinfo>

#include "shapes.h"

PRO_DEF_MEM_DISPATCH(MemArea, area);
PRO_DEF_MEM_DISPATCH(MemScale, scale);
PRO_DEF_MEM_DISPATCH(MemSides, sides);

// `protocol` is copyable, so the facade asks for copy support.
struct Shape : pro::facade_builder                                //
               ::add_convention<MemArea, double() const>          //
               ::add_convention<MemScale, void(double factor)>    //
               ::add_convention<MemSides, int() const noexcept>   //
               ::support_copy<pro::constraint_level::nontrivial>  //
               ::build {};

using Owner = pro::proxy<Shape>;
using View = pro::proxy_view<Shape>;

// A `protocol` knows the type it stores whatever the interface. A `proxy`
// knows it only when its facade adds `pro::skills::rtti`, so the cases about
// the stored type have an owner of their own.
struct TypedShape : pro::facade_builder             //
                    ::add_facade<Shape>             //
                    ::add_skill<pro::skills::rtti>  //
                    ::build {};

using TypedOwner = pro::proxy<TypedShape>;

// README.md states these sizes.
static_assert(sizeof(Owner) == 3 * sizeof(void*));
static_assert(sizeof(View) == 2 * sizeof(void*));

namespace cases {

// Calls with the concrete type hidden.
double owner_area(const Owner& owner);
void owner_scale(Owner& owner, double factor);
int owner_sides(const Owner& owner);
double view_area(View view);
double view_reference_area(const View& view);

// Calls with the concrete type visible.
double visible_owner_area(double radius);
double visible_view_area(Circle& circle);
double visible_polygon_area(const Polygon& polygon);

// Calls beside a local variable that needs cleanup.
double guarded_area(const Owner& owner);
int guarded_sides(const Owner& owner);

// Construction, copy, move and destruction.
Owner make_circle(double radius);
Owner make_polygon(const Polygon& polygon);
View make_view(Circle& circle);
Owner copy(const Owner& owner);
Owner move(Owner&& owner);
void destroy(Owner& owner);

// The stored type.
TypedOwner make_typed_circle(double radius);
TypedOwner make_typed_polygon(const Polygon& polygon);
Circle* cast_to_circle(TypedOwner& owner);
const std::type_info& stored_type(const TypedOwner& owner);

}  // namespace cases

#endif  // XYZ_PROTOCOL_COMPARISONS_PROXY_MACHINE_CODE_PROXY_CASES_H_
