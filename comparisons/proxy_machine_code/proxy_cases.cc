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
// The `proxy` half of the machine-code comparison in README.md. Every
// function here has a counterpart of the same name in protocol_cases.cc.

#include <proxy/proxy.h>

#include <memory>
#include <utility>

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

namespace cases {

// Calls with the concrete type hidden.
double owner_area(const Owner& owner) { return owner->area(); }

void owner_scale(Owner& owner, double factor) { owner->scale(factor); }

int owner_sides(const Owner& owner) { return owner->sides(); }

double view_area(View view) { return view->area(); }

double view_reference_area(const View& view) { return view->area(); }

// Calls with the concrete type visible.
double visible_owner_area(double radius) {
  Owner owner = pro::make_proxy<Shape>(Circle{radius});
  return owner->area();
}

double visible_view_area(Circle& circle) {
  View view = pro::make_proxy_view<Shape>(circle);
  return view->area();
}

double visible_polygon_area(const Polygon& polygon) {
  Owner owner = pro::make_proxy<Shape>(polygon);
  return owner->area();
}

// Calls beside a local variable that needs cleanup.
double guarded_area(const Owner& owner) {
  Guard guard;
  return owner->area();
}

int guarded_sides(const Owner& owner) {
  Guard guard;
  return owner->sides();
}

// Construction, copy, move and destruction.
Owner make_circle(double radius) {
  return pro::make_proxy<Shape>(Circle{radius});
}

Owner make_polygon(const Polygon& polygon) {
  return pro::make_proxy<Shape>(polygon);
}

View make_view(Circle& circle) { return pro::make_proxy_view<Shape>(circle); }

Owner copy(const Owner& owner) { return owner; }

Owner move(Owner&& owner) { return std::move(owner); }

void destroy(Owner& owner) { std::destroy_at(&owner); }

}  // namespace cases

static_assert(sizeof(Owner) == 3 * sizeof(void*));
static_assert(sizeof(View) == 2 * sizeof(void*));
