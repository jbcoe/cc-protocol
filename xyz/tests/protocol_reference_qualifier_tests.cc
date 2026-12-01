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
#include <gtest/gtest.h>

#include <memory>
#include <type_traits>
#include <utility>

#include "xyz/protocol.hh"
#include "xyz/tests/test_helpers.h"

namespace xyz::tests {
namespace {

enum class ReferenceQualifier {
  None,
  Const,
  LValue,
  ConstLValue,
  RValue,
  ConstRValue,
};

// Is this not already covered by another test?
TEST(ReflectionProtocolTest, ReferenceQualifiers_NoneAndConst) {
  struct Interface {
    ReferenceQualifier fn();
    ReferenceQualifier fn() const;
  };

  struct Conforming {
    ReferenceQualifier fn() { return ReferenceQualifier::None; }

    ReferenceQualifier fn() const { return ReferenceQualifier::Const; }
  };

  protocol<Interface> p(Conforming{});
  EXPECT_EQ(p.fn(), ReferenceQualifier::None);
  EXPECT_EQ(std::as_const(p).fn(), ReferenceQualifier::Const);
}

TEST(ReflectionProtocolTest, ReferenceQualifiers_LValueAndRValue) {
  struct Interface {
    ReferenceQualifier fn() &;
    ReferenceQualifier fn() const&;
    ReferenceQualifier fn() &&;
    ReferenceQualifier fn() const&&;
  };

  struct Conforming {
    ReferenceQualifier fn() & { return ReferenceQualifier::LValue; }

    ReferenceQualifier fn() const& { return ReferenceQualifier::ConstLValue; }

    ReferenceQualifier fn() && { return ReferenceQualifier::RValue; }

    ReferenceQualifier fn() const&& { return ReferenceQualifier::ConstRValue; }
  };

  protocol<Interface> p(Conforming{});
  EXPECT_EQ(p.fn(), ReferenceQualifier::LValue);
  EXPECT_EQ(std::as_const(p).fn(), ReferenceQualifier::ConstLValue);
  EXPECT_EQ(std::move(p).fn(), ReferenceQualifier::RValue);
  EXPECT_EQ(std::move(std::as_const(p)).fn(), ReferenceQualifier::ConstRValue);
}

TEST(ReflectionProtocolTest, OperatorReferenceQualifiers_CallOperator) {
  struct Interface {
    ReferenceQualifier operator()() &;
    ReferenceQualifier operator()() const&;
    ReferenceQualifier operator()() &&;
    ReferenceQualifier operator()() const&&;
  };

  struct Conforming {
    ReferenceQualifier operator()() & { return ReferenceQualifier::LValue; }

    ReferenceQualifier operator()() const& {
      return ReferenceQualifier::ConstLValue;
    }

    ReferenceQualifier operator()() && { return ReferenceQualifier::RValue; }

    ReferenceQualifier operator()() const&& {
      return ReferenceQualifier::ConstRValue;
    }
  };

  protocol<Interface> p(Conforming{});
  EXPECT_EQ(p(), ReferenceQualifier::LValue);
  EXPECT_EQ(std::as_const(p)(), ReferenceQualifier::ConstLValue);
  EXPECT_EQ(std::move(p)(), ReferenceQualifier::RValue);
  EXPECT_EQ(std::move(std::as_const(p))(), ReferenceQualifier::ConstRValue);
}

TEST(ReflectionProtocolTest, OperatorReferenceQualifiers_UnaryAndBinary) {
  struct Interface {
    ReferenceQualifier operator~() &;
    ReferenceQualifier operator~() const&;
    ReferenceQualifier operator~() &&;
    ReferenceQualifier operator~() const&&;

    ReferenceQualifier operator+(int) &;
    ReferenceQualifier operator+(int) const&;
    ReferenceQualifier operator+(int) &&;
    ReferenceQualifier operator+(int) const&&;
  };

  struct Conforming {
    ReferenceQualifier operator~() & { return ReferenceQualifier::LValue; }

    ReferenceQualifier operator~() const& {
      return ReferenceQualifier::ConstLValue;
    }

    ReferenceQualifier operator~() && { return ReferenceQualifier::RValue; }

    ReferenceQualifier operator~() const&& {
      return ReferenceQualifier::ConstRValue;
    }

    ReferenceQualifier operator+(int) & { return ReferenceQualifier::LValue; }

    ReferenceQualifier operator+(int) const& {
      return ReferenceQualifier::ConstLValue;
    }

    ReferenceQualifier operator+(int) && { return ReferenceQualifier::RValue; }

    ReferenceQualifier operator+(int) const&& {
      return ReferenceQualifier::ConstRValue;
    }
  };

  protocol<Interface> p(Conforming{});
  EXPECT_EQ(~p, ReferenceQualifier::LValue);
  EXPECT_EQ(~std::as_const(p), ReferenceQualifier::ConstLValue);
  EXPECT_EQ(~std::move(p), ReferenceQualifier::RValue);
  EXPECT_EQ(~std::move(std::as_const(p)), ReferenceQualifier::ConstRValue);

  EXPECT_EQ(p + 1, ReferenceQualifier::LValue);
  EXPECT_EQ(std::as_const(p) + 1, ReferenceQualifier::ConstLValue);
  EXPECT_EQ(std::move(p) + 1, ReferenceQualifier::RValue);
  EXPECT_EQ(std::move(std::as_const(p)) + 1, ReferenceQualifier::ConstRValue);
}

TEST(ReflectionProtocolTest, ConversionReferenceQualifiers) {
  struct Interface {
    operator ReferenceQualifier() &;
    operator ReferenceQualifier() const&;
    operator ReferenceQualifier() &&;
    operator ReferenceQualifier() const&&;
  };

  struct Conforming {
    operator ReferenceQualifier() & { return ReferenceQualifier::LValue; }

    operator ReferenceQualifier() const& {
      return ReferenceQualifier::ConstLValue;
    }

    operator ReferenceQualifier() && { return ReferenceQualifier::RValue; }

    operator ReferenceQualifier() const&& {
      return ReferenceQualifier::ConstRValue;
    }
  };

  protocol<Interface> p(Conforming{});
  EXPECT_EQ(static_cast<ReferenceQualifier>(p), ReferenceQualifier::LValue);
  EXPECT_EQ(static_cast<ReferenceQualifier>(std::as_const(p)),
            ReferenceQualifier::ConstLValue);
  EXPECT_EQ(static_cast<ReferenceQualifier>(std::move(p)),
            ReferenceQualifier::RValue);
  EXPECT_EQ(static_cast<ReferenceQualifier>(std::move(std::as_const(p))),
            ReferenceQualifier::ConstRValue);
}

template <typename P>
concept can_take = requires(P&& p) { std::forward<P>(p).take(); };

template <typename P>
concept can_call = requires(P&& p) { std::forward<P>(p)(); };

template <typename P>
concept can_negate = requires(P&& p) { ~std::forward<P>(p); };

// Are we not missing P&& tests?
TEST(ReflectionProtocolTest, LValueMemberRejectsRValueProtocol) {
  struct Interface {
    void take() &;
    void operator()() &;
    void operator~() &;
    operator int() &;
  };

  using P = protocol<Interface>;

  static_assert(can_take<P&>);
  static_assert(!can_take<P>);
  static_assert(!can_take<const P&>);
  static_assert(can_call<P&>);
  static_assert(!can_call<P>);
  static_assert(can_negate<P&>);
  static_assert(!can_negate<P>);
  static_assert(std::is_convertible_v<P&, int>);
  static_assert(!std::is_convertible_v<P, int>);
}

// Are we not missing P&& tests?
TEST(ReflectionProtocolTest, RValueMemberRejectsLValueProtocol) {
  struct Interface {
    void take() &&;
    void operator()() &&;
    void operator~() &&;
    operator int() &&;
  };

  using P = protocol<Interface>;

  static_assert(can_take<P>);
  static_assert(!can_take<P&>);
  static_assert(!can_take<const P>);
  static_assert(can_call<P>);
  static_assert(!can_call<P&>);
  static_assert(can_negate<P>);
  static_assert(!can_negate<P&>);
  static_assert(std::is_convertible_v<P, int>);
  static_assert(!std::is_convertible_v<P&, int>);
}

// Are we not missing P&& tests?
TEST(ReflectionProtocolTest, ConstLValueMemberAcceptsEveryValueCategory) {
  struct Interface {
    void take() const&;
  };

  using P = protocol<Interface>;

  static_assert(can_take<P&>);
  static_assert(can_take<const P&>);
  static_assert(can_take<P>);
  static_assert(can_take<const P>);
}

TEST(ReflectionProtocolTest, ReferenceQualifiedMembersPropagateNoexcept) {
  struct Interface {
    void take() & noexcept;
    void take() &&;
  };

  using P = protocol<Interface>;

  static_assert(noexcept(std::declval<P&>().take()));
  static_assert(!noexcept(std::declval<P>().take()));
}

// What does this usefully test? It seems orthogonal to ref-qualifiers.
TEST(ReflectionProtocolTest, RValueMemberMovesOutOfOwnedObject) {
  struct Interface {
    Interface(const Interface&) = delete;
    Interface(Interface&&) = default;
    std::unique_ptr<int> take(std::unique_ptr<int> other) &&;
  };

  struct Small {
    std::unique_ptr<int> value = std::make_unique<int>(1);

    std::unique_ptr<int> take(std::unique_ptr<int> other) && {
      *value += *other;
      return std::move(value);
    }
  };

  struct Large : Small {
    TooLargeForSmallBuffer padding{};

    std::unique_ptr<int> take(std::unique_ptr<int> other) && {
      return std::move(*this).Small::take(std::move(other));
    }
  };

  protocol<Interface> small(std::in_place_type<Small>);
  EXPECT_EQ(*std::move(small).take(std::make_unique<int>(2)), 3);
  protocol<Interface> large(std::in_place_type<Large>);
  EXPECT_EQ(*std::move(large).take(std::make_unique<int>(3)), 4);
}

TEST(ReflectionProtocolTest, ExplicitObjectCandidateForEachReferenceQualifier) {
  struct Interface {
    ReferenceQualifier fn() &;
    ReferenceQualifier fn() const&;
    ReferenceQualifier fn() &&;
    ReferenceQualifier fn() const&&;
  };

  struct Conforming {
    ReferenceQualifier fn(this Conforming&) {
      return ReferenceQualifier::LValue;
    }

    ReferenceQualifier fn(this const Conforming&) {
      return ReferenceQualifier::ConstLValue;
    }

    ReferenceQualifier fn(this Conforming&&) {
      return ReferenceQualifier::RValue;
    }

    ReferenceQualifier fn(this const Conforming&&) {
      return ReferenceQualifier::ConstRValue;
    }
  };

  protocol<Interface> p(Conforming{});
  EXPECT_EQ(p.fn(), ReferenceQualifier::LValue);
  EXPECT_EQ(std::as_const(p).fn(), ReferenceQualifier::ConstLValue);
  EXPECT_EQ(std::move(p).fn(), ReferenceQualifier::RValue);
  EXPECT_EQ(std::move(std::as_const(p)).fn(), ReferenceQualifier::ConstRValue);
}

// I am not sure that this should pass.
TEST(ReflectionProtocolTest, StaticCandidateForRValueMember) {
  struct Interface {
    int take() &&;
  };

  struct Conforming {
    static int take() { return 42; }
  };

  protocol<Interface> p(Conforming{});
  EXPECT_EQ(std::move(p).take(), 42);
}

// We need another test for `protocol_view<const Interface>`.
// Make some notes to say that `protocol_view<Interface&&>` etc need design.
// We probably do not need to add `operator~` and `operator ReferenceQualifier`
// to every test.
TEST(ReflectionProtocolViewTest, ViewDispatchesToLValueMembers) {
  struct Interface {
    ReferenceQualifier fn() &;
    ReferenceQualifier fn() const&;
    ReferenceQualifier fn() &&;
    ReferenceQualifier fn() const&&;
    ReferenceQualifier operator~() &;
    ReferenceQualifier operator~() const&;
    ReferenceQualifier operator~() &&;
    ReferenceQualifier operator~() const&&;
    operator ReferenceQualifier() &;
    operator ReferenceQualifier() const&;
    operator ReferenceQualifier() &&;
    operator ReferenceQualifier() const&&;
  };

  struct Conforming {
    ReferenceQualifier fn() & { return ReferenceQualifier::LValue; }

    ReferenceQualifier fn() const& { return ReferenceQualifier::ConstLValue; }

    ReferenceQualifier fn() && { return ReferenceQualifier::RValue; }

    ReferenceQualifier fn() const&& { return ReferenceQualifier::ConstRValue; }

    ReferenceQualifier operator~() & { return ReferenceQualifier::LValue; }

    ReferenceQualifier operator~() const& {
      return ReferenceQualifier::ConstLValue;
    }

    ReferenceQualifier operator~() && { return ReferenceQualifier::RValue; }

    ReferenceQualifier operator~() const&& {
      return ReferenceQualifier::ConstRValue;
    }

    operator ReferenceQualifier() & { return ReferenceQualifier::LValue; }

    operator ReferenceQualifier() const& {
      return ReferenceQualifier::ConstLValue;
    }

    operator ReferenceQualifier() && { return ReferenceQualifier::RValue; }

    operator ReferenceQualifier() const&& {
      return ReferenceQualifier::ConstRValue;
    }
  };

  Conforming c;
  protocol_view<Interface> view(c);
  EXPECT_EQ(view.fn(), ReferenceQualifier::LValue);
  EXPECT_EQ(std::as_const(view).fn(), ReferenceQualifier::LValue);
  EXPECT_EQ(std::move(view).fn(), ReferenceQualifier::LValue);
  EXPECT_EQ(~std::move(view), ReferenceQualifier::LValue);
  EXPECT_EQ(static_cast<ReferenceQualifier>(std::move(view)),
            ReferenceQualifier::LValue);

  protocol_view<const Interface> const_view(c);
  EXPECT_EQ(const_view.fn(), ReferenceQualifier::ConstLValue);
  EXPECT_EQ(std::move(const_view).fn(), ReferenceQualifier::ConstLValue);
  EXPECT_EQ(~std::move(const_view), ReferenceQualifier::ConstLValue);
  EXPECT_EQ(static_cast<ReferenceQualifier>(std::move(const_view)),
            ReferenceQualifier::ConstLValue);

  protocol<Interface> p(c);
  protocol_view<Interface> view_of_protocol(p);
  EXPECT_EQ(std::move(view_of_protocol).fn(), ReferenceQualifier::LValue);
}

TEST(ReflectionProtocolViewTest, ViewDoesNotExposeRValueMembers) {
  struct Interface {
    void take() &&;
    void operator()() const&&;
    operator int() &&;
  };

  static_assert(!can_take<protocol_view<Interface>&>);
  static_assert(!can_take<protocol_view<Interface>>);
  static_assert(!can_call<protocol_view<Interface>>);
  static_assert(!can_call<protocol_view<const Interface>>);
  static_assert(!std::is_convertible_v<protocol_view<Interface>, int>);
}

TEST(ReflectionProtocolViewTest, RValueMemberDoesNotHideConstLValueMember) {
  struct Interface {
    ReferenceQualifier fn() const&;
    ReferenceQualifier fn() &&;
  };

  struct Conforming {
    ReferenceQualifier fn() const& { return ReferenceQualifier::ConstLValue; }

    ReferenceQualifier fn() && { return ReferenceQualifier::RValue; }
  };

  Conforming c;
  protocol_view<Interface> view(c);
  EXPECT_EQ(view.fn(), ReferenceQualifier::ConstLValue);
}

}  // namespace
}  // namespace xyz::tests
