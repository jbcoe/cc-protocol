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
#ifndef XYZ_PROTOCOL_COMPARISONS_PROXY_MACHINE_CODE_SHAPES_H_
#define XYZ_PROTOCOL_COMPARISONS_PROXY_MACHINE_CODE_SHAPES_H_

// The conforming types that protocol_cases.cc and proxy_cases.cc share.

#include <array>

// Small enough for the inline storage of both libraries. Its member functions
// are visible to the optimiser.
struct Circle {
  double radius;

  double area() const { return 3.0 * radius * radius; }

  void scale(double factor) { radius *= factor; }

  int sides() const noexcept { return 0; }
};

// Too large for the inline storage of either library. Its member functions
// are defined in another translation unit.
struct Polygon {
  std::array<double, 6> lengths;

  double area() const;
  void scale(double factor);
  int sides() const noexcept;
};

// A local variable with a destructor that the optimiser cannot see.
struct Guard {
  Guard();
  ~Guard();  // NOLINT(performance-trivially-destructible)
};

#endif  // XYZ_PROTOCOL_COMPARISONS_PROXY_MACHINE_CODE_SHAPES_H_
