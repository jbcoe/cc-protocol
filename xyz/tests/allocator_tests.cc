/* Copyright (c) 2016 The Value Types Authors. All Rights Reserved.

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

#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

#include "xyz/protocol.hh"
#include "xyz/tests/tagged_allocator.h"
#include "xyz/tests/test_helpers.h"
#include "xyz/tests/tracking_allocator.h"

namespace xyz::tests {
namespace {

// A simple interface to test protocol with.
struct IntLike {
  int value() const noexcept;
};

// A narrower interface than IntLike, so we can
// test narrowing constructors.
struct Blank {};

using TestAlloc = xyz::tests::TrackingAllocator<std::byte>;
using TestProtocol = xyz::protocol<IntLike, TestAlloc>;

// A simple test class that we will place in protocol.
class Tester {
  int val_;

  [[maybe_unused]] TooLargeForSmallBuffer padding_;

 public:
  Tester(int value) noexcept : val_(value), padding_{} {}

  // Just so we can exercise protocol's in-place init list constructor.
  Tester(std::initializer_list<int>) noexcept : val_(0), padding_{} {}

  int value() const noexcept { return val_; }
};

TEST(ProtocolTest, Construction) {
  static_assert(
      not std::is_nothrow_constructible_v<TestProtocol, std::allocator_arg_t,
                                          TestAlloc, Tester>);

  AllocationCounter counter;
  {
    TestAlloc alloc = counter.allocator();
    TestProtocol p{std::allocator_arg, alloc, Tester(15)};

    EXPECT_EQ(counter.allocs, 1);
    EXPECT_EQ(counter.deallocs, 0);
  }
  // Memory is cleaned up after the block scope closes.
  EXPECT_EQ(counter.allocs, 1);
  EXPECT_EQ(counter.deallocs, 1);
}

TEST(ProtocolTest, InPlaceConstruction) {
  AllocationCounter counter;
  {
    TestAlloc alloc = counter.allocator();
    TestProtocol p{std::allocator_arg, alloc, std::in_place_type<Tester>, 15};

    EXPECT_EQ(counter.allocs, 1);
    EXPECT_EQ(counter.deallocs, 0);
  }
  EXPECT_EQ(counter.allocs, 1);
  EXPECT_EQ(counter.deallocs, 1);
}

TEST(ProtocolTest, ClassSpecificAllocationFunctionsAreNotUsed) {
  // Like std::polymorphic, protocol allocates and constructs only through its
  // allocator, so it can own a type whose allocation functions are deleted.
  struct NoNew {
    [[maybe_unused]] TooLargeForSmallBuffer padding_{};

    static void* operator new(std::size_t) = delete;
    static void operator delete(void*) = delete;

    int value() const noexcept { return 7; }
  };

  AllocationCounter counter;
  {
    TestAlloc alloc = counter.allocator();
    TestProtocol p{std::allocator_arg, alloc, std::in_place_type<NoNew>};
    // NOLINTBEGIN(performance-unnecessary-copy-initialization): the copy has
    // to allocate through the allocator too.
    TestProtocol copy{p};
    // NOLINTEND(performance-unnecessary-copy-initialization)

    EXPECT_EQ(copy.value(), 7);
    EXPECT_EQ(counter.allocs, 2);
    EXPECT_EQ(counter.deallocs, 0);
  }
  EXPECT_EQ(counter.allocs, 2);
  EXPECT_EQ(counter.deallocs, 2);
}

TEST(ProtocolTest, InitListConstruction) {
  AllocationCounter counter;
  {
    TestAlloc alloc = counter.allocator();
    TestProtocol p{
        std::allocator_arg, alloc, std::in_place_type<Tester>, {1, 2, 3}};

    EXPECT_EQ(counter.allocs, 1);
    EXPECT_EQ(counter.deallocs, 0);
  }
  EXPECT_EQ(counter.allocs, 1);
  EXPECT_EQ(counter.deallocs, 1);
}

TEST(ProtocolTest, CopyConstruction) {
  static_assert(not std::is_nothrow_copy_constructible_v<TestProtocol>);

  AllocationCounter counter;
  {
    TestAlloc alloc = counter.allocator();
    TestProtocol p1{std::allocator_arg, alloc, Tester(25)};
    // NOLINTBEGIN(performance-unnecessary-copy-initialization): the test
    // exercises copy construction on purpose.
    xyz::protocol p2{p1};
    // NOLINTEND(performance-unnecessary-copy-initialization)
    EXPECT_EQ(counter.allocs, 2);  // Once for p1, and once for p2.
    EXPECT_EQ(counter.deallocs, 0);
  }
  EXPECT_EQ(counter.allocs, 2);
  EXPECT_EQ(counter.deallocs, 2);
}

TEST(ProtocolTest, CopyConstructionEqual) {
  AllocationCounter counter;
  {
    // TestAllocs are considered equivalent if they point to
    // the same allocs and deallocs variables. Therefore,
    // alloc1 == alloc2 here.
    TestAlloc alloc1 = counter.allocator();
    TestAlloc alloc2 = counter.allocator();
    ASSERT_EQ(alloc1, alloc2);

    TestProtocol p1{std::allocator_arg, alloc1, Tester(100)};

    TestProtocol p2{std::allocator_arg, alloc2, p1};

    // Both alloc1 and alloc2 point at the same counter.
    EXPECT_EQ(counter.allocs, 2);
    EXPECT_EQ(counter.deallocs, 0);
  }
  EXPECT_EQ(counter.allocs, 2);
  EXPECT_EQ(counter.deallocs, 2);
}

TEST(ProtocolTest, CopyConstructionUnequal) {
  AllocationCounter counter1;

  AllocationCounter counter2;
  {
    // alloc1 != alloc2 now, so p1 and p2 should allocate with
    // their own respective allocators.
    TestAlloc alloc1 = counter1.allocator();
    TestAlloc alloc2 = counter2.allocator();
    ASSERT_NE(alloc1, alloc2);

    TestProtocol p1{std::allocator_arg, alloc1, Tester(100)};
    // p2 copies from p1, but allocates using alloc2.
    TestProtocol p2{std::allocator_arg, alloc2, p1};

    EXPECT_EQ(counter1.allocs, 1);  // From p1.
    EXPECT_EQ(counter2.allocs, 1);  // From p2.
    EXPECT_EQ(counter1.deallocs, 0);
    EXPECT_EQ(counter2.deallocs, 0);
  }
  EXPECT_EQ(counter1.deallocs, 1);
  EXPECT_EQ(counter2.deallocs, 1);
}

TEST(ProtocolTest, CopyAssignmentEqual) {
  AllocationCounter counter;
  {
    TestAlloc alloc = counter.allocator();

    TestProtocol p1{std::allocator_arg, alloc, Tester(30)};
    TestProtocol p2{std::allocator_arg, alloc, Tester(40)};
    EXPECT_EQ(counter.allocs, 2);
    EXPECT_EQ(counter.deallocs, 0);

    p1 = p2;
    // One allocation for constructing p1; one for p2; and
    // one for copy assignment.
    EXPECT_EQ(counter.allocs, 3);
    // p1's original state should have been deallocated.
    EXPECT_EQ(counter.deallocs, 1);
  }
  EXPECT_EQ(counter.allocs, 3);
  EXPECT_EQ(counter.deallocs, 3);
}

TEST(ProtocolTest, CopyAssignmentUnequal) {
  AllocationCounter counter1;

  AllocationCounter counter2;
  {
    TestAlloc alloc1 = counter1.allocator();
    TestAlloc alloc2 = counter2.allocator();
    ASSERT_NE(alloc1, alloc2);

    TestProtocol p1{std::allocator_arg, alloc1, Tester(100)};
    TestProtocol p2{std::allocator_arg, alloc2, Tester(200)};

    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter2.allocs, 1);

    p1 = p2;

    // The new copy is created with alloc1, and the original
    // p1 is deallocated with alloc1.
    EXPECT_EQ(counter1.allocs, 2);
    EXPECT_EQ(counter1.deallocs, 1);

    // alloc2 was never used for additional memory.
    EXPECT_EQ(counter2.allocs, 1);
  }
  EXPECT_EQ(counter1.deallocs, 2);
  EXPECT_EQ(counter2.deallocs, 1);
}

TEST(ProtocolTest, ValuelessSpecialMembersAreNoOps) {
  AllocationCounter counter1;

  AllocationCounter counter2;

  TestAlloc alloc1 = counter1.allocator();
  TestAlloc alloc2 = counter2.allocator();

  TestProtocol source{std::allocator_arg, alloc1, Tester(1)};
  TestProtocol sink{std::move(source)};
  // NOLINTBEGIN(bugprone-use-after-move,hicpp-invalid-access-moved): the
  // test exercises the moved-from state on purpose.
  ASSERT_TRUE(valueless_after_move(source));

  // Copying a valueless protocol goes through the null vtable's copy entry
  // and allocates nothing.
  TestProtocol copy{source};
  EXPECT_TRUE(valueless_after_move(copy));

  // Moving a valueless protocol to an unequal allocator takes the slow path
  // through the null vtable's move and destroy entries.
  TestProtocol moved{std::allocator_arg, alloc2, std::move(source)};
  EXPECT_TRUE(valueless_after_move(moved));

  // Moving a valueless protocol with an equal allocator takes the fast path
  // through the null vtable's relocate entry.
  TestProtocol relocated{std::move(copy)};
  EXPECT_TRUE(valueless_after_move(relocated));
  // NOLINTEND(bugprone-use-after-move,hicpp-invalid-access-moved)
  EXPECT_EQ(counter1.allocs, 1);
  EXPECT_EQ(counter2.allocs, 0);
}

TEST(ProtocolTest, MoveConstruction) {
  // protocol should always be nothrow move constructible.
  static_assert(std::is_nothrow_move_constructible_v<TestProtocol>);

  AllocationCounter counter;
  {
    TestAlloc alloc = counter.allocator();

    TestProtocol p1{std::allocator_arg, alloc, Tester(50)};
    EXPECT_EQ(counter.allocs, 1);

    TestProtocol p2{std::move(p1)};
    EXPECT_EQ(counter.allocs, 1);  // No new allocations.
    EXPECT_EQ(counter.deallocs, 0);
  }
  EXPECT_EQ(counter.allocs, 1);
  EXPECT_EQ(counter.deallocs, 1);
}

TEST(ProtocolTest, MoveConstructionEqual) {
  static_assert(
      not std::is_nothrow_constructible_v<TestProtocol, std::allocator_arg_t,
                                          TestAlloc, TestProtocol&&>);

  AllocationCounter counter;
  {
    TestAlloc alloc1 = counter.allocator();
    TestProtocol p1{std::allocator_arg, alloc1, Tester(100)};

    TestAlloc alloc2 = counter.allocator();
    TestProtocol p2{std::allocator_arg, alloc2, std::move(p1)};

    // alloc1 == alloc2, so no new memory needs to be allocated by
    // p2.
    EXPECT_EQ(counter.allocs, 1);
    EXPECT_EQ(counter.deallocs, 0);
  }
  EXPECT_EQ(counter.allocs, 1);
  EXPECT_EQ(counter.deallocs, 1);
}

TEST(ProtocolTest, MoveConstructionUnequal) {
  AllocationCounter counter1;

  AllocationCounter counter2;
  {
    TestAlloc alloc1 = counter1.allocator();
    TestProtocol p1{std::allocator_arg, alloc1, Tester(100)};
    EXPECT_EQ(counter1.allocs, 1);

    // alloc2 != alloc1. We cannot perform a simple pointer-swap
    // in this case, and must reallocate and move the underlying
    // memory.
    TestAlloc alloc2 = counter2.allocator();
    TestProtocol p2{std::allocator_arg, alloc2, std::move(p1)};
    // A new allocation is performed by alloc2.
    EXPECT_EQ(counter2.allocs, 1);
    // p1 is moved-from and therefore has deallocated its memory.
    EXPECT_EQ(counter1.deallocs, 1);

    EXPECT_EQ(counter2.deallocs, 0);
  }
  EXPECT_EQ(counter2.deallocs, 1);
}

TEST(ProtocolTest, MoveAssignmentEqual) {
  // Since TestAllocs are not always equivalent and do not propagate on move,
  // operator=(TestProtocol&&) should not be noexcept.
  static_assert(not std::is_nothrow_move_assignable_v<TestProtocol>);

  AllocationCounter counter;
  {
    TestAlloc alloc = counter.allocator();

    TestProtocol p1{std::allocator_arg, alloc, Tester(30)};
    TestProtocol p2{std::allocator_arg, alloc, Tester(40)};
    EXPECT_EQ(counter.allocs, 2);
    EXPECT_EQ(counter.deallocs, 0);

    // Both use the same allocator, so moving is a simple pointer swap.
    p1 = std::move(p2);
    EXPECT_EQ(counter.allocs, 2);
    EXPECT_EQ(counter.deallocs, 1);  // p2 has been deallocated.
  }
  EXPECT_EQ(counter.allocs, 2);
  EXPECT_EQ(counter.deallocs, 2);
}

TEST(ProtocolTest, MoveAssignmentUnequal) {
  AllocationCounter counter1;

  AllocationCounter counter2;
  {
    TestAlloc alloc1 = counter1.allocator();
    TestProtocol p1{std::allocator_arg, alloc1, Tester(100)};

    TestAlloc alloc2 = counter2.allocator();
    TestProtocol p2{std::allocator_arg, alloc2, p1};

    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter2.allocs, 1);

    // alloc1 != alloc2, so the underlying type must be moved into
    // a new storage.
    p1 = std::move(p2);

    // Allocates for original construction, and once for move assignment.
    EXPECT_EQ(counter1.allocs, 2);
    EXPECT_EQ(counter2.deallocs, 1);
  }
  EXPECT_EQ(counter1.deallocs, 2);
}

TEST(ProtocolTest, SwapEqual) {
  AllocationCounter counter;
  {
    TestAlloc alloc1 = counter.allocator();
    TestProtocol p1{std::allocator_arg, alloc1, Tester(100)};

    TestAlloc alloc2 = counter.allocator();
    TestProtocol p2{std::allocator_arg, alloc2, p1};

    EXPECT_EQ(counter.allocs, 2);

    // alloc1 == alloc2, so p1 and p2 should swap safely.
    using std::swap;
    swap(p1, p2);

    EXPECT_EQ(counter.allocs, 2);
    EXPECT_EQ(counter.deallocs, 0);

    // Both keep their original allocator, but now manage
    // each other's memory.
    EXPECT_EQ(p1.get_allocator(), alloc1);
    EXPECT_EQ(p2.get_allocator(), alloc2);
  }
  EXPECT_EQ(counter.deallocs, 2);
}

// Tests that swap fails gracefully with an assert in debug mode.
// In release mode, this is undefined behavior.
#if (defined(_MSC_VER) && defined(_DEBUG)) || (!defined(NDEBUG))
TEST(ProtocolTest, SwapUnequal) {
  AllocationCounter counter1;
  TestAlloc alloc1 = counter1.allocator();
  TestProtocol p1{std::allocator_arg, alloc1, Tester(100)};

  AllocationCounter counter2;
  TestAlloc alloc2 = counter2.allocator();
  TestProtocol p2{std::allocator_arg, alloc2, p1};

  using std::swap;
  EXPECT_DEATH(swap(p1, p2),
               "allocators must compare equal or propagate on swap");
}
#endif

// TEST(ProtocolTest, NarrowingCopyConstruction) {
//   unsigned allocs = 0;
//   unsigned deallocs = 0;
//   {
//     TestAlloc alloc1{&allocs, &deallocs};
//     xyz::protocol<IntLike, TestAlloc> p1{std::allocator_arg, alloc1,
//                                          Tester(25)};
//     // Blank is a subset of IntLike.
//     xyz::protocol<Blank, TestAlloc> p2{p1};
//     // This is a deep copy still, so space must be allocated once for
//     // p1 and once for p2.
//     EXPECT_EQ(allocs, 2);
//     EXPECT_EQ(deallocs, 0);
//   }
//   EXPECT_EQ(deallocs, 2);
// }

// TEST(ProtocolTest, NarrowingCopyConstructionUnequal) {
//   unsigned allocs1 = 0;
//   unsigned deallocs1 = 0;

//   unsigned allocs2 = 0;
//   unsigned deallocs2 = 0;

//   {
//     TestAlloc alloc1{&allocs1, &deallocs1};
//     TestAlloc alloc2{&allocs2, &deallocs2};

//     xyz::protocol<IntLike, TestAlloc> p1{std::allocator_arg, alloc1,
//                                          Tester(25)};
//     xyz::protocol<Blank, TestAlloc> p2{std::allocator_arg, alloc2, p1};
//     EXPECT_EQ(allocs1, 1);  // Allocated p1.
//     EXPECT_EQ(allocs2, 1);  // Allocated p2.
//   }
//   EXPECT_EQ(deallocs1, 1);
//   EXPECT_EQ(deallocs2, 1);
// }

// TEST(ProtocolTest, NarrowingMoveConstruction) {
//   // Narrowing move construction should always be noexcept.
//   static_assert(
//       std::is_nothrow_constructible<xyz::protocol<IntLike, TestAlloc>,
//                                     xyz::protocol<Blank, TestAlloc>&&>);

//   unsigned allocs = 0;
//   unsigned deallocs = 0;
//   {
//     TestAlloc alloc1{&allocs, &deallocs};
//     xyz::protocol<IntLike, TestAlloc> p1{std::allocator_arg, alloc1,
//                                          Tester(25)};
//     xyz::protocol<Blank, TestAlloc> p2{std::move(p1)};
//     // Even though the interfaces are different, the allocators are the
//     // same. Move construction is a pointer swap.
//     EXPECT_EQ(allocs, 1);
//     EXPECT_EQ(deallocs, 0);
//   }
//   EXPECT_EQ(deallocs, 1);
// }

// TEST(ProtocolTest, NarrowingMoveConstructionEqual) {
//   // TestAllocs are not always equal, so allocator-aware narrowing move
//   // construction can potentially throw.
//   static_assert(
//       not std::is_nothrow_constructible<xyz::protocol<IntLike, TestAlloc>,
//                                         std::allocator_arg_t, TestAlloc,
//                                         xyz::protocol<Blank, TestAlloc>&&>);

//   unsigned allocs = 0;
//   unsigned deallocs = 0;

//   {
//     TestAlloc alloc1{&allocs, &deallocs};
//     TestAlloc alloc2{&allocs, &deallocs};

//     xyz::protocol<IntLike, TestAlloc> p1{std::allocator_arg, alloc1,
//                                          Tester(25)};
//     xyz::protocol<Blank, TestAlloc> p2{std::allocator_arg, alloc2,
//                                        std::move(p1)};
//     // Even though we explicitly provide an allocator, they both
//     // compare equal, so move construction is still a pointer swap.
//     EXPECT_EQ(allocs, 1);
//   }
//   EXPECT_EQ(deallocs, 1);
// }

// TEST(ProtocolTest, NarrowingMoveConstructionUnequal) {
//   unsigned allocs1 = 0;
//   unsigned deallocs1 = 0;

//   unsigned allocs2 = 0;
//   unsigned deallocs2 = 0;

//   {
//     TestAlloc alloc1{&allocs1, &deallocs1};
//     TestAlloc alloc2{&allocs2, &deallocs2};

//     xyz::protocol<IntLike, TestAlloc> p1{std::allocator_arg, alloc1,
//                                          Tester(25)};
//     xyz::protocol<Blank, TestAlloc> p2{std::allocator_arg, alloc2,
//                                        std::move(p1)};
//     // alloc1 != alloc2, so we must perform a new allocation for p2
//     // and move the underlying data.
//     EXPECT_EQ(allocs1, 1);
//     EXPECT_EQ(allocs2, 1);
//   }
//   EXPECT_EQ(deallocs1, 1);
//   EXPECT_EQ(deallocs2, 1);
// }

// Extends TrackingAllocator with POCCA set to true.
template <typename T>
struct PoccaAllocator : xyz::tests::TrackingAllocator<T> {
  using xyz::tests::TrackingAllocator<T>::TrackingAllocator;
  using propagate_on_container_copy_assignment = std::true_type;

  template <typename Other>
  struct rebind {
    using other = PoccaAllocator<Other>;
  };
};

TEST(ProtocolTest, CopyAssignmentUnequalPocca) {
  AllocationCounter counter1;

  AllocationCounter counter2;

  {
    auto alloc1 = counter1.allocator<PoccaAllocator<std::byte>>();
    xyz::protocol<IntLike, PoccaAllocator<std::byte>> p1{std::allocator_arg,
                                                         alloc1, Tester(0)};

    auto alloc2 = counter2.allocator<PoccaAllocator<std::byte>>();
    xyz::protocol<IntLike, PoccaAllocator<std::byte>> p2{std::allocator_arg,
                                                         alloc2, Tester(0)};

    // p1 and p2 are both constructed with different allocators.
    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter2.allocs, 1);

    // POCCA is true: p1 should now take p2's allocator instead of keeping its
    // own.
    p1 = p2;
    EXPECT_EQ(p1.get_allocator(), alloc2);

    EXPECT_EQ(counter1.allocs, 1);  // alloc1 only allocated once for p1.
    // alloc2 allocated once for p2, and again when copying into p1.
    EXPECT_EQ(counter2.allocs, 2);

    // p1 was deallocated when it got assigned to.
    EXPECT_EQ(counter1.deallocs, 1);
    EXPECT_EQ(counter2.deallocs, 0);
  }
  // p2 and p1 have both been deallocated with alloc2.
  EXPECT_EQ(counter2.deallocs, 2);
}

// Extends TrackingAllocator with POCMA set to true.
template <typename T>
struct PocmaAllocator : xyz::tests::TrackingAllocator<T> {
  using xyz::tests::TrackingAllocator<T>::TrackingAllocator;
  using propagate_on_container_move_assignment = std::true_type;

  template <typename Other>
  struct rebind {
    using other = PocmaAllocator<Other>;
  };
};

TEST(ProtocolTest, MoveAssignmentUnequalPocma) {
  // Now that POCMA is true, move assignment should be noexcept.
  static_assert(std::is_nothrow_move_assignable_v<
                xyz::protocol<IntLike, PocmaAllocator<std::byte>>>);

  AllocationCounter counter1;

  AllocationCounter counter2;

  {
    auto alloc1 = counter1.allocator<PocmaAllocator<std::byte>>();
    xyz::protocol<IntLike, PocmaAllocator<std::byte>> p1{std::allocator_arg,
                                                         alloc1, Tester(0)};

    auto alloc2 = counter2.allocator<PocmaAllocator<std::byte>>();
    xyz::protocol<IntLike, PocmaAllocator<std::byte>> p2{std::allocator_arg,
                                                         alloc2, Tester(10)};

    // p1 and p2 are both constructed with different allocators.
    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter2.allocs, 1);

    // POCMA is true: p1 takes p2's allocator. Even though alloc1 != alloc2,
    // p1 can just steal p2's pointer now, because it will have alloc2
    // henceforth.
    p1 = std::move(p2);
    EXPECT_EQ(counter1.allocs, 1);    // Still only the one original allocation.
    EXPECT_EQ(counter1.deallocs, 1);  // p1's original state was deallocated.

    // No new allocations since it was just a pointer swap.
    EXPECT_EQ(counter2.allocs, 1);
    EXPECT_EQ(counter2.deallocs, 0);
  }

  EXPECT_EQ(counter2.deallocs, 1);
}

// Extends TrackingAllocator with POCS set to true.
template <typename T>
struct PocsAllocator : xyz::tests::TrackingAllocator<T> {
  using xyz::tests::TrackingAllocator<T>::TrackingAllocator;
  using propagate_on_container_swap = std::true_type;

  template <typename Other>
  struct rebind {
    using other = PocsAllocator<Other>;
  };
};

TEST(ProtocolTest, SwapUnequalPocs) {
  // Even for unequal allocators, swapping should be noexcept when POCS is true.
  static_assert(std::is_nothrow_swappable_v<
                xyz::protocol<IntLike, PocsAllocator<std::byte>>>);

  AllocationCounter counter1;

  AllocationCounter counter2;
  {
    auto alloc1 = counter1.allocator<PocsAllocator<std::byte>>();
    xyz::protocol<IntLike, PocsAllocator<std::byte>> p1{std::allocator_arg,
                                                        alloc1, Tester(0)};

    auto alloc2 = counter2.allocator<PocsAllocator<std::byte>>();
    xyz::protocol<IntLike, PocsAllocator<std::byte>> p2{std::allocator_arg,
                                                        alloc2, Tester(10)};

    // p1 and p2 were constructed with different allocators.
    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter2.allocs, 1);

    // p1 and p2 now swap both their underlying types AND their allocators.
    using std::swap;
    swap(p1, p2);

    // Allocators are now swapped.
    EXPECT_EQ(p1.get_allocator(), alloc2);
    EXPECT_EQ(p2.get_allocator(), alloc1);

    // No new allocations were performed.
    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter2.allocs, 1);
  }

  EXPECT_EQ(counter1.deallocs, 1);
  EXPECT_EQ(counter2.deallocs, 1);
}

TEST(ProtocolTest, GetAllocatorReturnsACopy) {
  using PocsProtocol = xyz::protocol<IntLike, PocsAllocator<std::byte>>;
  static_assert(std::is_same_v<
                decltype(std::declval<const PocsProtocol&>().get_allocator()),
                PocsAllocator<std::byte>>);
  static_assert(noexcept(std::declval<const PocsProtocol&>().get_allocator()));

  AllocationCounter counter1;
  AllocationCounter counter2;
  auto alloc1 = counter1.allocator<PocsAllocator<std::byte>>();
  auto alloc2 = counter2.allocator<PocsAllocator<std::byte>>();
  PocsProtocol p1{std::allocator_arg, alloc1, Tester(0)};
  PocsProtocol p2{std::allocator_arg, alloc2, Tester(10)};

  const auto& allocator = p1.get_allocator();
  using std::swap;
  swap(p1, p2);

  // Swapping propagated the allocators but not into the earlier result.
  EXPECT_EQ(allocator, alloc1);
  EXPECT_EQ(p1.get_allocator(), alloc2);
}

// A simple exception to test catching.
struct TestException : std::bad_alloc {};

// An extension of tracking allocator that holds a pointer to
// a flag indicating whether or not it should throw upon allocation.
// Tests can pass in should_throw and change its value to exercise exception
// safety.
template <typename T>
struct ThrowingAllocator : xyz::tests::TrackingAllocator<T> {
  const bool* should_throw_;

  template <typename Other>
  struct rebind {
    using other = ThrowingAllocator<Other>;
  };

  // NOLINTBEGIN(readability-non-const-parameter): the TrackingAllocator base
  // stores the counters as pointers to non-const and increments through
  // them; the check cannot see that in this uninstantiated template.
  ThrowingAllocator(unsigned* allocs, unsigned* deallocs,
                    const bool* should_throw)
      : xyz::tests::TrackingAllocator<T>(allocs, deallocs),
        should_throw_(should_throw) {}

  // NOLINTEND(readability-non-const-parameter)

  T* allocate(std::size_t count) {
    if (*should_throw_) {
      throw TestException{};
    }
    return xyz::tests::TrackingAllocator<T>::allocate(count);
  }

  template <typename U>
  ThrowingAllocator(const ThrowingAllocator<U>& other) noexcept
      : xyz::tests::TrackingAllocator<T>(other),
        should_throw_(other.should_throw_) {}
};

using ThrowingAlloc = ThrowingAllocator<std::byte>;

using ThrowingProtocol = xyz::protocol<IntLike, ThrowingAlloc>;

TEST(ProtocolTest, ConstructionException) {
  AllocationCounter counter;
  bool should_throw{true};

  auto alloc = counter.allocator<ThrowingAlloc>(&should_throw);
  EXPECT_THROW((ThrowingProtocol{std::allocator_arg, alloc, Tester(0)}),
               TestException);
  // alloc threw before any allocations were performed.
  EXPECT_EQ(counter.allocs, 0);
  EXPECT_EQ(counter.deallocs, 0);
}

// A conforming type whose copy constructor throws, so that in-place
// construction fails after the owning allocation succeeded. The move
// constructor is defaulted rather than deleted or throwing: the vtable's
// move entry requires the stored type to be constructible from an rvalue,
// and move constructors must not throw.
class ThrowingCopyTester {
  int val_{0};

  [[maybe_unused]] TooLargeForSmallBuffer padding_{};

 public:
  explicit ThrowingCopyTester(int value) noexcept : val_(value) {}

  ThrowingCopyTester(const ThrowingCopyTester&) { throw TestException{}; }

  ThrowingCopyTester(ThrowingCopyTester&&) noexcept = default;
  ThrowingCopyTester& operator=(const ThrowingCopyTester&) = delete;
  ThrowingCopyTester& operator=(ThrowingCopyTester&&) = delete;
  ~ThrowingCopyTester() = default;

  int value() const noexcept { return val_; }
};

TEST(ProtocolTest, ValueConstructionExceptionReleasesTheAllocation) {
  AllocationCounter counter;
  bool should_throw{false};

  auto alloc = counter.allocator<ThrowingAlloc>(&should_throw);
  ThrowingCopyTester original(5);

  // The allocation succeeds, then copying `original` into it throws;
  // protocol's construction path must release the allocation and rethrow.
  EXPECT_THROW((xyz::protocol<IntLike, ThrowingAlloc>{std::allocator_arg, alloc,
                                                      original}),
               TestException);
  EXPECT_EQ(counter.allocs, 1);
  EXPECT_EQ(counter.deallocs, 1);
}

// As `ThrowingCopyTester`, but small enough for protocol's small buffer.
class SmallThrowingCopyTester {
  int val_{0};

 public:
  explicit SmallThrowingCopyTester(int value) noexcept : val_(value) {}

  SmallThrowingCopyTester(const SmallThrowingCopyTester&) {
    throw TestException{};
  }

  SmallThrowingCopyTester(SmallThrowingCopyTester&&) noexcept = default;
  SmallThrowingCopyTester& operator=(const SmallThrowingCopyTester&) = delete;
  SmallThrowingCopyTester& operator=(SmallThrowingCopyTester&&) = delete;
  ~SmallThrowingCopyTester() = default;

  int value() const noexcept { return val_; }
};

static_assert(xyz::detail::fits_in_small_buffer_v<SmallThrowingCopyTester,
                                                  ThrowingAlloc>);

TEST(ProtocolTest, BufferedValueConstructionExceptionAllocatesNothing) {
  AllocationCounter counter;
  bool should_throw{false};

  auto alloc = counter.allocator<ThrowingAlloc>(&should_throw);
  SmallThrowingCopyTester original(5);

  // Copying `original` into the small buffer throws; nothing was allocated,
  // so protocol's construction path only has to rethrow.
  EXPECT_THROW((xyz::protocol<IntLike, ThrowingAlloc>{std::allocator_arg, alloc,
                                                      original}),
               TestException);
  EXPECT_EQ(counter.allocs, 0);
  EXPECT_EQ(counter.deallocs, 0);
}

TEST(ProtocolTest, CopyConstructionException) {
  AllocationCounter counter;

  {
    bool should_throw{false};

    auto alloc = counter.allocator<ThrowingAlloc>(&should_throw);
    ThrowingProtocol p1{std::allocator_arg, alloc, Tester(10)};
    // p1 was allocated safely.
    EXPECT_EQ(counter.allocs, 1);

    should_throw = true;
    // We attempt to copy p1, and now throw during allocation.
    EXPECT_THROW(ThrowingProtocol{p1}, TestException);
    // p1 should be unchanged.
    EXPECT_EQ(p1.value(), 10);
  }

  EXPECT_EQ(counter.deallocs, 1);
}

TEST(ProtocolTest, CopyConstructionExceptionFromTheObject) {
  xyz::protocol<IntLike> original{std::in_place_type<ThrowingCopyTester>, 10};

  // The copy has its vtable pointer by the time copying the object throws,
  // and holds no object for it to destroy.
  EXPECT_THROW(xyz::protocol<IntLike>{original}, TestException);
  EXPECT_EQ(original.value(), 10);
}

TEST(ProtocolTest, CopyAssignmentException) {
  AllocationCounter counter;

  {
    bool should_throw{false};

    // p1 and p2 are both constructed without issue.
    auto alloc = counter.allocator<ThrowingAlloc>(&should_throw);
    ThrowingProtocol p1{std::allocator_arg, alloc, Tester(10)};
    ThrowingProtocol p2{std::allocator_arg, alloc, Tester(20)};

    EXPECT_EQ(counter.allocs, 2);
    EXPECT_EQ(counter.deallocs, 0);

    // Copy assignment triggers an allocation and throws an exception.
    should_throw = true;
    EXPECT_THROW(p2 = p1, TestException);

    // Both values are left in their original states. This is the strong
    // exception guarantee.
    EXPECT_EQ(p1.value(), 10);
    EXPECT_EQ(p2.value(), 20);
  }
  EXPECT_EQ(counter.deallocs, 2);
}

// Extends ThrowingAllocator with POCCA set to true.
template <typename T>
struct ThrowingPoccaAllocator : ThrowingAllocator<T> {
  using ThrowingAllocator<T>::ThrowingAllocator;
  using propagate_on_container_copy_assignment = std::true_type;

  template <typename Other>
  struct rebind {
    using other = ThrowingPoccaAllocator<Other>;
  };
};

TEST(ProtocolTest, CopyAssignmentExceptionPocca) {
  using Alloc = ThrowingPoccaAllocator<std::byte>;
  using Protocol = xyz::protocol<IntLike, Alloc>;

  AllocationCounter counter1;

  AllocationCounter counter2;

  {
    bool should_throw1{false};
    bool should_throw2{false};

    auto alloc1 = counter1.allocator<Alloc>(&should_throw1);
    Protocol p1{std::allocator_arg, alloc1, Tester(10)};

    auto alloc2 = counter2.allocator<Alloc>(&should_throw2);
    Protocol p2{std::allocator_arg, alloc2, Tester(20)};

    // POCCA is true, so copy assignment allocates with p1's allocator, which
    // now throws.
    should_throw1 = true;
    EXPECT_THROW(p2 = p1, TestException);

    // Strong exception guarantee: p2 keeps its value and its allocator.
    EXPECT_EQ(p1.value(), 10);
    EXPECT_EQ(p2.value(), 20);
    EXPECT_EQ(p2.get_allocator(), alloc2);
    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter2.deallocs, 0);
  }
  EXPECT_EQ(counter1.deallocs, 1);
  EXPECT_EQ(counter2.deallocs, 1);
}

TEST(ProtocolTest, EqualMoveConstructionNoException) {
  AllocationCounter counter;

  bool should_throw{false};

  auto alloc = counter.allocator<ThrowingAlloc>(&should_throw);
  ThrowingProtocol p1{std::allocator_arg, alloc, Tester(15)};
  EXPECT_EQ(counter.allocs, 1);

  should_throw = true;
  // Even though allocation will throw, moving from p1 should
  // not require any allocation and therefore not throw.
  EXPECT_NO_THROW(ThrowingProtocol{std::move(p1)});
  EXPECT_EQ(counter.allocs, 1);
  EXPECT_EQ(counter.deallocs, 1);
}

TEST(ProtocolTest, UnequalMoveConstructionException) {
  AllocationCounter counter1;

  AllocationCounter counter2;

  {
    bool should_throw{false};

    auto alloc1 = counter1.allocator<ThrowingAlloc>(&should_throw);
    ThrowingProtocol p1{std::allocator_arg, alloc1, Tester(25)};

    should_throw = true;
    auto alloc2 = counter2.allocator<ThrowingAlloc>(&should_throw);

    // We now construct with an alloc2, which is not equal to alloc1. This
    // requires us to allocate space and then move from p1, which triggers an
    // exception.
    EXPECT_THROW((ThrowingProtocol{std::allocator_arg, alloc2, std::move(p1)}),
                 TestException);

    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter1.deallocs, 0);
    EXPECT_EQ(counter2.allocs, 0);

    // p1 should be unmodified.
    // NOLINTBEGIN(bugprone-use-after-move,hicpp-invalid-access-moved): the
    // move never happened because the allocation threw first.
    ASSERT_FALSE(valueless_after_move(p1));
    EXPECT_EQ(p1.value(), 25);
    // NOLINTEND(bugprone-use-after-move,hicpp-invalid-access-moved)
  }

  EXPECT_EQ(counter1.deallocs, 1);
}

TEST(ProtocolTest, EqualMoveAssignmentNoException) {
  AllocationCounter counter;

  {
    bool should_throw{false};

    auto alloc = counter.allocator<ThrowingAlloc>(&should_throw);
    ThrowingProtocol p1{std::allocator_arg, alloc, Tester(15)};
    ThrowingProtocol p2{std::allocator_arg, alloc, Tester(35)};
    EXPECT_EQ(counter.allocs, 2);

    // When p1 and p2 have equal allocators, move assignment should
    // not throw.
    should_throw = true;
    p1 = std::move(p2);
    EXPECT_EQ(counter.allocs, 2);
    EXPECT_EQ(counter.deallocs, 1);
  }

  EXPECT_EQ(counter.deallocs, 2);
}

TEST(ProtocolTest, UnequalMoveAssignmentException) {
  AllocationCounter counter1;

  AllocationCounter counter2;

  {
    bool should_throw1{false};
    bool should_throw2{false};

    auto alloc1 = counter1.allocator<ThrowingAlloc>(&should_throw1);
    ThrowingProtocol p1{std::allocator_arg, alloc1, Tester(25)};

    auto alloc2 = counter2.allocator<ThrowingAlloc>(&should_throw2);
    ThrowingProtocol p2{std::allocator_arg, alloc2, Tester(55)};

    EXPECT_EQ(counter1.allocs, 1);
    EXPECT_EQ(counter2.allocs, 1);

    // Move assignment with unequal allocators requires new allocation.
    // This results in an exception being thrown.
    should_throw1 = true;
    EXPECT_THROW(p1 = std::move(p2), TestException);
    EXPECT_EQ(counter2.deallocs, 0);

    // p1 should be valid after the exception is caught.
    EXPECT_EQ(p1.value(), 25);

    // p2 should not have been destroyed.
    // NOLINTBEGIN(bugprone-use-after-move,hicpp-invalid-access-moved): the
    // move never happened because the allocation threw first.
    EXPECT_FALSE(valueless_after_move(p2));
    EXPECT_EQ(p2.value(), 55);
    // NOLINTEND(bugprone-use-after-move,hicpp-invalid-access-moved)
  }

  EXPECT_EQ(counter1.deallocs, 1);
  EXPECT_EQ(counter2.deallocs, 1);
}

TEST(ProtocolTest, UnequalMoveConstruction) {
  AllocationCounter counter1;

  AllocationCounter counter2;

  bool should_throw{false};

  {
    auto alloc1 = counter1.allocator<ThrowingAlloc>(&should_throw);
    ThrowingProtocol p1{std::allocator_arg, alloc1, Tester(25)};

    // Move construction with an unequal allocator cannot steal the pointer:
    // it allocates with the new allocator, moves the object across and
    // releases the source's storage.
    auto alloc2 = counter2.allocator<ThrowingAlloc>(&should_throw);
    ThrowingProtocol p2{std::allocator_arg, alloc2, std::move(p1)};

    EXPECT_EQ(counter2.allocs, 1);
    EXPECT_EQ(counter1.deallocs, 1);
    // NOLINTBEGIN(bugprone-use-after-move,hicpp-invalid-access-moved): the
    // test exercises the moved-from state on purpose.
    EXPECT_TRUE(valueless_after_move(p1));
    // NOLINTEND(bugprone-use-after-move,hicpp-invalid-access-moved)
    EXPECT_EQ(p2.value(), 25);
  }

  EXPECT_EQ(counter2.deallocs, 1);
}

TEST(ProtocolTest, UnequalMoveAssignment) {
  AllocationCounter counter1;

  AllocationCounter counter2;

  bool should_throw{false};

  {
    auto alloc1 = counter1.allocator<ThrowingAlloc>(&should_throw);
    ThrowingProtocol p1{std::allocator_arg, alloc1, Tester(25)};

    auto alloc2 = counter2.allocator<ThrowingAlloc>(&should_throw);
    ThrowingProtocol p2{std::allocator_arg, alloc2, Tester(55)};

    // Move assignment with unequal, non-propagating allocators takes the
    // slow path: allocate with p1's allocator, move the object across and
    // release both old objects.
    p1 = std::move(p2);

    EXPECT_EQ(counter1.allocs, 2);
    EXPECT_EQ(counter1.deallocs, 1);
    EXPECT_EQ(counter2.deallocs, 1);
    EXPECT_EQ(p1.value(), 55);
    // NOLINTBEGIN(bugprone-use-after-move,hicpp-invalid-access-moved): the
    // test exercises the moved-from state on purpose.
    EXPECT_TRUE(valueless_after_move(p2));
    // NOLINTEND(bugprone-use-after-move,hicpp-invalid-access-moved)
  }

  EXPECT_EQ(counter1.deallocs, 2);
}

}  // namespace
}  // namespace xyz::tests
