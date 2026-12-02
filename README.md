# `protocol`: Structural Subtyping for C++

[![Language](https://img.shields.io/badge/language-C++-blue.svg)](https://isocpp.org/)
[![Standard](https://img.shields.io/badge/C%2B%2B-20%2B-blue.svg)](https://en.wikipedia.org/wiki/C%2B%2B20)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](https://opensource.org/licenses/MIT)

We propose the addition of two class templates, `protocol<T, A>` and
`protocol_view<T>`, to the C++ Standard Library. Both classes support
structural-subtyping, `protocol` is owning, `protocol_view` is non-owning.

See [DRAFT.md](DRAFT.md) for more details on design.

This repository contains both the ISO C++ proposal to add these new library
types and a reference implementation, `xyz/protocol.hh`, built on C++26
reflection (P2996). It requires a compiler with reflection support, such as a
GCC trunk snapshot with `-freflection`.

## Example

```c++
#include <xyz/protocol.hh>

#include <print>
#include <vector>

// The interface: any type with these member functions conforms.
struct Shape {
  double area() const;
  void scale(double factor);
};

// Conforming types do not name the interface or derive from anything.
struct Circle {
  double radius;
  double area() const { return 3.14159 * radius * radius; }
  void scale(double factor) { radius *= factor; }
};

struct Square {
  double side;
  double area() const { return side * side; }
  void scale(double factor) { side *= factor; }
};

// A `protocol_view` refers to a conforming object without owning it.
void print_area(xyz::protocol_view<const Shape> shape) {
  std::println("area {}", shape.area());
}

int main() {
  // A `protocol` owns a conforming object and copies it deeply.
  std::vector<xyz::protocol<Shape>> shapes;
  shapes.emplace_back(Circle{1.0});
  shapes.emplace_back(Square{2.0});

  auto copies = shapes;
  for (auto& shape : copies) {
    shape.scale(2.0);
  }

  for (const auto& shape : shapes) {
    print_area(shape);
  }
  for (const auto& shape : copies) {
    print_area(shape);
  }

  const Square square{3.0};
  print_area(square);
}
```

[Compiler Explorer](https://godbolt.org/z/zhqf7f1o4) runs this example. It has
`protocol` as a library that follows `main`; add `-std=c++26 -freflection` to
the flags of GCC trunk.

## Standardization

The paper [P4148R2](https://wg21.link/p4148r2) (derived from
[DRAFT.md](DRAFT.md)) was presented to the C++ Standard Library Incubator
working group in Brno on June 11th 2026. The authors have been encouraged to
continue work.

## Contributing and Development

For build instructions, testing and contributing guidelines, see
[CONTRIBUTING.md](CONTRIBUTING.md).

## GitHub codespaces

Press `.` or visit [https://github.dev/jbcoe/cc-protocol] to open the project in
an instant, cloud-based, development environment. We have defined a
[devcontainer](.devcontainer/devcontainer.json) that will automatically install
the dependencies required to build and test the project.
