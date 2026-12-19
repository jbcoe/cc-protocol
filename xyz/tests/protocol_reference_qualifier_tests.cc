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

#include <cstdint>
#include <type_traits>
#include <utility>

#include "xyz/protocol.hh"
#include "xyz/tests/test_helpers.h"

namespace xyz::tests {
namespace {

enum class ReferenceQualifier : std::uint8_t {
  LValue,
  ConstLValue,
  RValue,
  ConstRValue,
};

TEST(ReflectionProtocolTest, MemberFunctionReferenceQualifiers) {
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
  // NOLINTBEGIN(performance-move-const-arg,hicpp-move-const-arg): the test
  // calls the `const&&` overload.
  EXPECT_EQ(std::move(std::as_const(p)).fn(), ReferenceQualifier::ConstRValue);
  // NOLINTEND(performance-move-const-arg,hicpp-move-const-arg)
}

TEST(ReflectionProtocolTest, CallOperatorReferenceQualifiers) {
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
  // NOLINTBEGIN(performance-move-const-arg,hicpp-move-const-arg): the test
  // calls the `const&&` overload.
  EXPECT_EQ(std::move(std::as_const(p))(), ReferenceQualifier::ConstRValue);
  // NOLINTEND(performance-move-const-arg,hicpp-move-const-arg)
}

TEST(ReflectionProtocolTest, UnaryAndBinaryOperatorReferenceQualifiers) {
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
  // NOLINTBEGIN(performance-move-const-arg,hicpp-move-const-arg): the test
  // calls the `const&&` overload.
  EXPECT_EQ(~std::move(std::as_const(p)), ReferenceQualifier::ConstRValue);
  // NOLINTEND(performance-move-const-arg,hicpp-move-const-arg)

  EXPECT_EQ(p + 1, ReferenceQualifier::LValue);
  EXPECT_EQ(std::as_const(p) + 1, ReferenceQualifier::ConstLValue);
  EXPECT_EQ(std::move(p) + 1, ReferenceQualifier::RValue);
  // NOLINTBEGIN(performance-move-const-arg,hicpp-move-const-arg): the test
  // calls the `const&&` overload.
  EXPECT_EQ(std::move(std::as_const(p)) + 1, ReferenceQualifier::ConstRValue);
  // NOLINTEND(performance-move-const-arg,hicpp-move-const-arg)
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
  // NOLINTBEGIN(performance-move-const-arg,hicpp-move-const-arg): the test
  // calls the `const&&` overload.
  EXPECT_EQ(static_cast<ReferenceQualifier>(std::move(std::as_const(p))),
            ReferenceQualifier::ConstRValue);
  // NOLINTEND(performance-move-const-arg,hicpp-move-const-arg)
}

template <typename P>
concept can_take = requires(P&& p) { std::forward<P>(p).take(); };

template <typename P>
concept can_call = requires(P&& p) { std::forward<P>(p)(); };

template <typename P>
concept can_negate = requires(P&& p) { ~std::forward<P>(p); };

TEST(ReflectionProtocolTest, LValueMemberRejectsRValueProtocol) {
  struct Interface {
    void take() &;
    void operator()() &;
    void operator~() &;
    operator int() &;
  };

  using P = protocol<Interface>;

  static_assert(can_take<P&>);
  static_assert(!can_take<const P&>);
  static_assert(!can_take<P&&>);
  static_assert(!can_take<const P&&>);
  static_assert(can_call<P&>);
  static_assert(!can_call<const P&>);
  static_assert(!can_call<P&&>);
  static_assert(!can_call<const P&&>);
  static_assert(can_negate<P&>);
  static_assert(!can_negate<const P&>);
  static_assert(!can_negate<P&&>);
  static_assert(!can_negate<const P&&>);
  static_assert(std::is_convertible_v<P&, int>);
  static_assert(!std::is_convertible_v<const P&, int>);
  static_assert(!std::is_convertible_v<P&&, int>);
  static_assert(!std::is_convertible_v<const P&&, int>);
}

TEST(ReflectionProtocolTest, RValueMemberRejectsLValueProtocol) {
  struct Interface {
    void take() &&;
    void operator()() &&;
    void operator~() &&;
    operator int() &&;
  };

  using P = protocol<Interface>;

  static_assert(can_take<P&&>);
  static_assert(!can_take<const P&&>);
  static_assert(!can_take<P&>);
  static_assert(!can_take<const P&>);
  static_assert(can_call<P&&>);
  static_assert(!can_call<const P&&>);
  static_assert(!can_call<P&>);
  static_assert(!can_call<const P&>);
  static_assert(can_negate<P&&>);
  static_assert(!can_negate<const P&&>);
  static_assert(!can_negate<P&>);
  static_assert(!can_negate<const P&>);
  static_assert(std::is_convertible_v<P&&, int>);
  static_assert(!std::is_convertible_v<const P&&, int>);
  static_assert(!std::is_convertible_v<P&, int>);
  static_assert(!std::is_convertible_v<const P&, int>);
}

TEST(ReflectionProtocolTest, ConstLValueMemberAcceptsEveryValueCategory) {
  struct Interface {
    void take() const&;
  };

  using P = protocol<Interface>;

  static_assert(can_take<P&>);
  static_assert(can_take<const P&>);
  static_assert(can_take<P&&>);
  static_assert(can_take<const P&&>);
}

TEST(ReflectionProtocolTest, ConstRValueMemberAcceptsOnlyRValues) {
  struct Interface {
    void take() const&&;
  };

  using P = protocol<Interface>;

  static_assert(can_take<P&&>);
  static_assert(can_take<const P&&>);
  static_assert(!can_take<P&>);
  static_assert(!can_take<const P&>);
}

TEST(ReflectionProtocolTest, ReferenceQualifiedMembersPropagateNoexcept) {
  struct NoexceptInterface {
    void take() & noexcept;
    void take() const& noexcept;
    void take() && noexcept;
    void take() const&& noexcept;
    void operator~() & noexcept;
    void operator~() const& noexcept;
    void operator~() && noexcept;
    void operator~() const&& noexcept;
    operator int() & noexcept;
    operator int() const& noexcept;
    operator int() && noexcept;
    operator int() const&& noexcept;
  };

  struct PotentiallyThrowingInterface {
    void take() &;
    void take() const&;
    void take() &&;
    void take() const&&;
    void operator~() &;
    void operator~() const&;
    void operator~() &&;
    void operator~() const&&;
    operator int() &;
    operator int() const&;
    operator int() &&;
    operator int() const&&;
  };

  using P = protocol<NoexceptInterface>;

  static_assert(noexcept(std::declval<P&>().take()));
  static_assert(noexcept(std::declval<const P&>().take()));
  static_assert(noexcept(std::declval<P&&>().take()));
  static_assert(noexcept(std::declval<const P&&>().take()));
  static_assert(noexcept(~std::declval<P&>()));
  static_assert(noexcept(~std::declval<const P&>()));
  static_assert(noexcept(~std::declval<P&&>()));
  static_assert(noexcept(~std::declval<const P&&>()));
  static_assert(std::is_nothrow_convertible_v<P&, int>);
  static_assert(std::is_nothrow_convertible_v<const P&, int>);
  static_assert(std::is_nothrow_convertible_v<P&&, int>);
  static_assert(std::is_nothrow_convertible_v<const P&&, int>);

  using Q = protocol<PotentiallyThrowingInterface>;

  static_assert(!noexcept(std::declval<Q&>().take()));
  static_assert(!noexcept(std::declval<const Q&>().take()));
  static_assert(!noexcept(std::declval<Q&&>().take()));
  static_assert(!noexcept(std::declval<const Q&&>().take()));
  static_assert(!noexcept(~std::declval<Q&>()));
  static_assert(!noexcept(~std::declval<const Q&>()));
  static_assert(!noexcept(~std::declval<Q&&>()));
  static_assert(!noexcept(~std::declval<const Q&&>()));
  static_assert(!std::is_nothrow_convertible_v<Q&, int>);
  static_assert(!std::is_nothrow_convertible_v<const Q&, int>);
  static_assert(!std::is_nothrow_convertible_v<Q&&, int>);
  static_assert(!std::is_nothrow_convertible_v<const Q&&, int>);
}

TEST(ReflectionProtocolTest, ExplicitConversionReferenceQualifiers) {
  struct Interface {
    explicit operator int() &;
    explicit operator int() const&;
    explicit operator int() &&;
    explicit operator int() const&&;
  };

  using P = protocol<Interface>;

  static_assert(!std::is_convertible_v<P&, int>);
  static_assert(!std::is_convertible_v<const P&, int>);
  static_assert(!std::is_convertible_v<P&&, int>);
  static_assert(!std::is_convertible_v<const P&&, int>);
  static_assert(std::is_constructible_v<int, P&>);
  static_assert(std::is_constructible_v<int, const P&>);
  static_assert(std::is_constructible_v<int, P&&>);
  static_assert(std::is_constructible_v<int, const P&&>);
}

TEST(ReflectionProtocolTest, RValueMemberCalledOnObjectInBufferOrOnHeap) {
  struct Interface {
    ReferenceQualifier fn() &;
    ReferenceQualifier fn() &&;
  };

  struct Small {
    ReferenceQualifier fn() & { return ReferenceQualifier::LValue; }

    ReferenceQualifier fn() && { return ReferenceQualifier::RValue; }
  };

  struct Large {
    TooLargeForSmallBuffer padding{};

    ReferenceQualifier fn() & { return ReferenceQualifier::LValue; }

    ReferenceQualifier fn() && { return ReferenceQualifier::RValue; }
  };

  protocol<Interface> small(Small{});
  EXPECT_EQ(small.fn(), ReferenceQualifier::LValue);
  EXPECT_EQ(std::move(small).fn(), ReferenceQualifier::RValue);

  protocol<Interface> large(Large{});
  EXPECT_EQ(large.fn(), ReferenceQualifier::LValue);
  EXPECT_EQ(std::move(large).fn(), ReferenceQualifier::RValue);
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

    // NOLINTBEGIN(cppcoreguidelines-rvalue-reference-param-not-moved): the
    // test needs a `&&` object parameter, not a move.
    ReferenceQualifier fn(this Conforming&&) {
      // NOLINTEND(cppcoreguidelines-rvalue-reference-param-not-moved)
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
  // NOLINTBEGIN(performance-move-const-arg,hicpp-move-const-arg): the test
  // calls the `const&&` overload.
  EXPECT_EQ(std::move(std::as_const(p)).fn(), ReferenceQualifier::ConstRValue);
  // NOLINTEND(performance-move-const-arg,hicpp-move-const-arg)
}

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

TEST(ReflectionProtocolViewTest, ViewDispatchesToLValueMember) {
  struct Interface {
    ReferenceQualifier fn() &;
    ReferenceQualifier fn() &&;
  };

  struct Conforming {
    ReferenceQualifier fn() & { return ReferenceQualifier::LValue; }

    ReferenceQualifier fn() && { return ReferenceQualifier::RValue; }
  };

  Conforming c;
  protocol_view<Interface> view(c);
  EXPECT_EQ(view.fn(), ReferenceQualifier::LValue);
  EXPECT_EQ(std::as_const(view).fn(), ReferenceQualifier::LValue);
  // NOLINTBEGIN(performance-move-const-arg,hicpp-move-const-arg): the test
  // shows that a view rvalue calls the lvalue member.
  EXPECT_EQ(std::move(view).fn(), ReferenceQualifier::LValue);

  protocol<Interface> p(c);
  protocol_view<Interface> view_of_protocol(p);
  EXPECT_EQ(std::move(view_of_protocol).fn(), ReferenceQualifier::LValue);
  // NOLINTEND(performance-move-const-arg,hicpp-move-const-arg)
}

TEST(ReflectionProtocolViewTest, ConstViewDispatchesToConstLValueMember) {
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

  Conforming c;
  protocol_view<const Interface> view(c);
  EXPECT_EQ(view.fn(), ReferenceQualifier::ConstLValue);
  EXPECT_EQ(std::as_const(view).fn(), ReferenceQualifier::ConstLValue);
  // NOLINTBEGIN(performance-move-const-arg,hicpp-move-const-arg): the test
  // shows that a view rvalue calls the lvalue member.
  EXPECT_EQ(std::move(view).fn(), ReferenceQualifier::ConstLValue);
  // NOLINTEND(performance-move-const-arg,hicpp-move-const-arg)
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
