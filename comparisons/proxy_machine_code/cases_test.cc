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
// Runs the cases of one half of the comparison. The build compiles this file
// once against each half, so both halves are held to the same results.

#ifdef XYZ_PROTOCOL_COMPARISON_USES_PROXY
#include "proxy_cases.h"
#define XYZ_PROTOCOL_COMPARISON_TEST_SUITE ProxyCasesTest
#else
#include "protocol_cases.h"
#define XYZ_PROTOCOL_COMPARISON_TEST_SUITE ProtocolCasesTest
#endif

#include <gtest/gtest.h>

#include <memory>
#include <typeinfo>
#include <utility>

namespace {

constexpr Polygon kPolygon{{1.0, 2.0, 3.0, 4.0, 5.0, 6.0}};

// NOLINTBEGIN(google-readability-avoid-underscore-in-googletest-name): the
// macro names the suite; the suite's name has no underscore.

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, OwnerOfACircle) {
  Owner owner = cases::make_circle(2.0);
  EXPECT_DOUBLE_EQ(cases::owner_area(owner), 12.0);
  EXPECT_EQ(cases::owner_sides(owner), 0);

  cases::owner_scale(owner, 0.5);
  EXPECT_DOUBLE_EQ(cases::owner_area(owner), 3.0);
}

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, OwnerOfAPolygon) {
  Owner owner = cases::make_polygon(kPolygon);
  EXPECT_DOUBLE_EQ(cases::owner_area(owner), 21.0);
  EXPECT_EQ(cases::owner_sides(owner), 6);

  cases::owner_scale(owner, 2.0);
  EXPECT_DOUBLE_EQ(cases::owner_area(owner), 42.0);
}

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, View) {
  Circle circle{2.0};
  View view = cases::make_view(circle);
  EXPECT_DOUBLE_EQ(cases::view_area(view), 12.0);
  EXPECT_DOUBLE_EQ(cases::view_reference_area(view), 12.0);

  circle.radius = 1.0;
  EXPECT_DOUBLE_EQ(cases::view_area(view), 3.0);
}

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, VisibleConcreteType) {
  Circle circle{2.0};
  EXPECT_DOUBLE_EQ(cases::visible_owner_area(2.0), 12.0);
  EXPECT_DOUBLE_EQ(cases::visible_view_area(circle), 12.0);
  EXPECT_DOUBLE_EQ(cases::visible_polygon_area(kPolygon), 21.0);
}

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, BesideAGuard) {
  Owner owner = cases::make_polygon(kPolygon);
  EXPECT_DOUBLE_EQ(cases::guarded_area(owner), 21.0);
  EXPECT_EQ(cases::guarded_sides(owner), 6);
}

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, CopyIsIndependent) {
  Owner owner = cases::make_polygon(kPolygon);
  Owner copy = cases::copy(owner);
  cases::owner_scale(copy, 2.0);
  EXPECT_DOUBLE_EQ(cases::owner_area(owner), 21.0);
  EXPECT_DOUBLE_EQ(cases::owner_area(copy), 42.0);
}

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, MoveKeepsTheValue) {
  Owner circle = cases::make_circle(2.0);
  Owner moved_circle = cases::move(std::move(circle));
  EXPECT_DOUBLE_EQ(cases::owner_area(moved_circle), 12.0);

  Owner polygon = cases::make_polygon(kPolygon);
  Owner moved_polygon = cases::move(std::move(polygon));
  EXPECT_DOUBLE_EQ(cases::owner_area(moved_polygon), 21.0);
}

// A leak checker reports the polygon if `destroy` does not free it.
TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, Destroy) {
  std::allocator<Owner> allocator;
  Owner* owner = allocator.allocate(1);
  std::construct_at(owner, cases::make_polygon(kPolygon));
  EXPECT_DOUBLE_EQ(cases::owner_area(*owner), 21.0);
  cases::destroy(*owner);
  allocator.deallocate(owner, 1);
}

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, CastToTheStoredType) {
  TypedOwner circle = cases::make_typed_circle(2.0);
  Circle* stored = cases::cast_to_circle(circle);
  ASSERT_NE(stored, nullptr);
  EXPECT_DOUBLE_EQ(stored->radius, 2.0);

  TypedOwner polygon = cases::make_typed_polygon(kPolygon);
  EXPECT_EQ(cases::cast_to_circle(polygon), nullptr);
}

TEST(XYZ_PROTOCOL_COMPARISON_TEST_SUITE, StoredType) {
  TypedOwner circle = cases::make_typed_circle(2.0);
  EXPECT_TRUE(cases::stored_type(circle) == typeid(Circle));

  TypedOwner polygon = cases::make_typed_polygon(kPolygon);
  EXPECT_TRUE(cases::stored_type(polygon) == typeid(Polygon));
}

// NOLINTEND(google-readability-avoid-underscore-in-googletest-name)

}  // namespace
