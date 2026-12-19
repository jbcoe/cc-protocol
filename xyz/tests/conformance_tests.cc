// Tests for is_protocol_conformant.

#include <gtest/gtest.h>

#include <algorithm>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "xyz/protocol.hh"

namespace xyz::tests {
namespace {

// ---------------------------------------------------------------------------
// Conformance check tests.
// ---------------------------------------------------------------------------

// Returns `true` if checking conformance of `Candidate` against `Interface`
// throws during constant evaluation, as it does for an explicit-object
// interface member function. Observing the rejection means catching the
// exception at constant evaluation time (P3068 constexpr exceptions), which
// GCC trunk implements but the clang-p2996 fork used for clang-tidy does
// not; the rejection itself does not depend on P3068.
#ifdef __cpp_constexpr_exceptions
template <typename Interface, typename Candidate>
consteval bool conformance_check_rejects() {
  try {
    (void)is_protocol_conformant<Interface, Candidate>();
  } catch (const std::runtime_error&) {
    return true;
  }
  return false;
}

// Returns `true` if checking conformance of `Candidate` against `Interface`
// throws during constant evaluation with a message that contains `text`.
// A display string is implementation-defined, so tests look for the parts
// of a member's declaration that set it apart from its neighbours.
template <typename Interface, typename Candidate>
consteval bool conformance_rejection_message_contains(std::string_view text) {
  try {
    (void)is_protocol_conformant<Interface, Candidate>();
  } catch (const std::runtime_error& error) {
    return std::string_view(error.what()).contains(text);
  }
  return false;
}
#endif  // __cpp_constexpr_exceptions

TEST(ConformsToTest, EmptyInterfaceIsAlwaysSatisfied) {
  struct EmptyInterface {};

  struct Candidate {};

  static_assert(is_protocol_conformant<EmptyInterface, Candidate>());
}

TEST(ConformsToTest, CandidateTypeConformsWhenAllMethodsMatch) {
  struct Interface {
    std::string_view name() const noexcept;
    int count();
  };

  struct Candidate {
    std::string_view name() const noexcept;
    int count();
  };

  static_assert(is_protocol_conformant<Interface, Candidate>());
}

TEST(ConformsToTest, CandidateTypeConformsWithExtraMethodsPresent) {
  struct Interface {
    void process();
  };

  struct CandidateWithExtra {
    void process();
    void extra_method();
    int another() const;
  };

  static_assert(is_protocol_conformant<Interface, CandidateWithExtra>());
}

TEST(ConformsToTest, CandidateTypeMissingMethodDoesNotConform) {
  struct Interface {
    void foo();
    void bar();
  };

  struct MissingBar {
    void foo();
  };

  static_assert(!is_protocol_conformant<Interface, MissingBar>());
}

TEST(ConformsToTest, WrongConstnessDoesNotConform) {
  struct Interface {
    int value() const;
  };

  struct NonConst {
    int value();  // not const — does not match the interface
  };

  static_assert(!is_protocol_conformant<Interface, NonConst>());
}

TEST(ConformsToTest, WrongReturnTypeDoesNotConform) {
  struct Interface {
    int compute();
  };

  struct WrongReturn {
    double compute();
  };

  static_assert(!is_protocol_conformant<Interface, WrongReturn>());
}

TEST(ConformsToTest, WrongParameterTypeDoesNotConform) {
  struct Interface {
    void process(int value);
  };

  struct WrongParam {
    void process(double value);
  };

  static_assert(!is_protocol_conformant<Interface, WrongParam>());
}

TEST(ConformsToTest, WrongParameterCountDoesNotConform) {
  struct Interface {
    void process(int a, int b);
  };

  struct WrongArity {
    void process(int a);
  };

  static_assert(!is_protocol_conformant<Interface, WrongArity>());
}

TEST(ConformsToTest, MultipleParametersMatchCorrectly) {
  struct Interface {
    void write(int length, double value);
  };

  struct Candidate {
    void write(int length, double value);
  };

  static_assert(is_protocol_conformant<Interface, Candidate>());
}

TEST(ConformsToTest, CandidateTypeConformsForTypicalInterfaceB) {
  struct InterfaceB {
    void process(const std::string& input);
    std::vector<int> get_results() const;
    bool is_ready() const;
  };

  struct CandidateB {
    void process(const std::string& input);
    std::vector<int> get_results() const;
    bool is_ready() const;
  };

  static_assert(is_protocol_conformant<InterfaceB, CandidateB>());
}

TEST(ConformsToTest, NoexceptInterfaceRequiresNoexceptCandidate) {
  struct Interface {
    void f() noexcept;
  };

  struct Conforming {
    void f() noexcept;
  };

  struct NonNoexcept {
    void f();
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
  static_assert(!is_protocol_conformant<Interface, NonNoexcept>());
}

TEST(ConformsToTest, NonNoexceptInterfaceAcceptsNoexceptCandidate) {
  struct Interface {
    void f();
  };

  struct NoexceptCandidate {
    void f() noexcept;
  };

  static_assert(is_protocol_conformant<Interface, NoexceptCandidate>());
}

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, UnsupportedOperatorsAreRejected) {
  struct EqualsInterface {
    EqualsInterface& operator=(int);
  };

  struct CoAwaitInterface {
    int operator co_await();
  };

  struct Candidate {};

  static_assert(conformance_check_rejects<EqualsInterface, Candidate>());
  static_assert(conformance_check_rejects<CoAwaitInterface, Candidate>());
}
#endif  // __cpp_constexpr_exceptions

// A local class cannot define a friend function, so the types with hidden
// friends for the tests below live at namespace scope. Nothing calls the
// friends, hence `[[maybe_unused]]`.
struct HiddenFriendCandidate {
  [[maybe_unused]] friend bool operator==(const HiddenFriendCandidate&, int) {
    return true;
  }
};

TEST(ConformsToTest, ComparisonOperatorsAreRequiredOfCandidates) {
  struct Interface {
    bool operator==(int rhs) const;
  };

  struct MemberCandidate {
    bool operator==(int rhs) const;
  };

  struct EmptyCandidate {};

  static_assert(is_protocol_conformant<Interface, MemberCandidate>());
  static_assert(!is_protocol_conformant<Interface, HiddenFriendCandidate>());
  static_assert(!is_protocol_conformant<Interface, EmptyCandidate>());

  struct SpaceshipInterface {
    std::strong_ordering operator<=>(int rhs) const;
  };

  struct MemberSpaceshipCandidate {
    std::strong_ordering operator<=>(int rhs) const;
  };

  static_assert(
      is_protocol_conformant<SpaceshipInterface, MemberSpaceshipCandidate>());
  static_assert(!is_protocol_conformant<SpaceshipInterface, EmptyCandidate>());
}

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, ComparisonWithInterfaceTypeOperandIsRejected) {
  struct ReferenceOperandInterface {
    bool operator==(const ReferenceOperandInterface& rhs) const;
  };

  struct ValueOperandInterface {
    std::strong_ordering operator<=>(ValueOperandInterface rhs) const;
  };

  struct Candidate {
    bool operator==(const ReferenceOperandInterface& rhs) const;
    std::strong_ordering operator<=>(ValueOperandInterface rhs) const;
  };

  static_assert(
      conformance_check_rejects<ReferenceOperandInterface, Candidate>());
  static_assert(conformance_check_rejects<ValueOperandInterface, Candidate>());
}
#endif  // __cpp_constexpr_exceptions

struct HiddenFriendComparisonInterface {
  int f() const;

  [[maybe_unused]] friend bool operator==(
      const HiddenFriendComparisonInterface&,
      const HiddenFriendComparisonInterface&) {
    return true;
  }
};

TEST(ConformsToTest, HiddenFriendComparisonOnInterfaceIsIgnored) {
  struct Candidate {
    int f() const;
  };

  static_assert(
      is_protocol_conformant<HiddenFriendComparisonInterface, Candidate>());
}

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, DefaultedComparisonOperatorsAreRejected) {
  struct DefaultedEqualsInterface {
    int f() const;
    bool operator==(const DefaultedEqualsInterface&) const = default;
  };

  struct DefaultedSpaceshipInterface {
    int f() const;
    auto operator<=>(const DefaultedSpaceshipInterface&) const = default;
  };

  struct Candidate {
    int f() const;
  };

  static_assert(
      conformance_check_rejects<DefaultedEqualsInterface, Candidate>());
  static_assert(
      conformance_check_rejects<DefaultedSpaceshipInterface, Candidate>());
}
#endif  // __cpp_constexpr_exceptions

TEST(ConformsToTest, UnaryAmpersandInterfaceMemberIsRejected) {
  struct UnaryAmpersandInterface {
    // NOLINTBEGIN(google-runtime-operator): the rejection is what's under
    // test.
    int* operator&();
    // NOLINTEND(google-runtime-operator)
  };

  struct BinaryAmpersandInterface {
    int operator&(int rhs);
  };

  struct Candidate {
    int operator&(int rhs) { return rhs; }
  };

#ifdef __cpp_constexpr_exceptions
  static_assert(
      conformance_check_rejects<UnaryAmpersandInterface, Candidate>());
#endif  // __cpp_constexpr_exceptions
  static_assert(is_protocol_conformant<BinaryAmpersandInterface, Candidate>());
}

TEST(ConformsToTest, MissingConversionFunctionIsRejected) {
  struct BoolConvertibleInterface {
    int f() const;
    explicit operator bool() const;
  };

  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(!is_protocol_conformant<BoolConvertibleInterface, Candidate>());
}

TEST(ConformsToTest, ConversionFunctionExplicitnessMustMatch) {
  struct ExplicitInterface {
    explicit operator bool() const;
  };

  struct NonExplicitInterface {
    operator bool() const;
  };

  struct ExplicitCandidate {
    explicit operator bool() const { return true; }
  };

  struct NonExplicitCandidate {
    operator bool() const { return true; }
  };

  static_assert(is_protocol_conformant<ExplicitInterface, ExplicitCandidate>());
  static_assert(
      !is_protocol_conformant<ExplicitInterface, NonExplicitCandidate>());
  static_assert(
      is_protocol_conformant<NonExplicitInterface, NonExplicitCandidate>());
  static_assert(
      !is_protocol_conformant<NonExplicitInterface, ExplicitCandidate>());
}

// A local class can't have a member template, so this candidate for
// `TemplatedConversionFunctionsAreIgnored` lives at namespace scope.
struct CandidateWithTemplatedConversion {
  template <typename T>
  explicit operator T() const;

  explicit operator bool() const { return true; }
};

TEST(ConformsToTest, TemplatedConversionFunctionsAreIgnored) {
  struct BoolConvertibleInterface {
    explicit operator bool() const;
  };

  static_assert(is_protocol_conformant<BoolConvertibleInterface,
                                       CandidateWithTemplatedConversion>());
}

// A local class can't have a member template, so the interfaces for
// `InterfaceMemberFunctionTemplatesAreRejected` and
// `InterfaceConstructorAndStaticTemplatesAreIgnored` live at namespace scope.
struct InterfaceWithMemberFunctionTemplate {
  int f() const;

  template <typename T>
  void g(T) const;
};

struct InterfaceWithOperatorTemplate {
  int f() const;

  template <typename T>
  int operator+(T) const;
};

struct InterfaceWithConversionFunctionTemplate {
  int f() const;

  template <typename T>
  explicit operator T() const;
};

struct InterfaceWithConstructorAndStaticTemplates {
  template <typename T>
  explicit InterfaceWithConstructorAndStaticTemplates(T);

  template <typename T>
  static void make(T);

  int f() const;
};

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, InterfaceMemberFunctionTemplatesAreRejected) {
  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(conformance_check_rejects<InterfaceWithMemberFunctionTemplate,
                                          Candidate>());
  static_assert(
      conformance_check_rejects<InterfaceWithOperatorTemplate, Candidate>());
  static_assert(
      conformance_check_rejects<InterfaceWithConversionFunctionTemplate,
                                Candidate>());
  // A candidate with the same templates is rejected too: the interface is at
  // fault, not the candidate.
  static_assert(
      conformance_check_rejects<InterfaceWithMemberFunctionTemplate,
                                InterfaceWithMemberFunctionTemplate>());
}
#endif  // __cpp_constexpr_exceptions

TEST(ConformsToTest, InterfaceConstructorAndStaticTemplatesAreIgnored) {
  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(
      is_protocol_conformant<InterfaceWithConstructorAndStaticTemplates,
                             Candidate>());
}

TEST(ConformsToTest, InterfaceAllocationOperatorsAreIgnored) {
  // Allocation and deallocation functions are static without being declared
  // so, and are ignored as any other static member of an interface is. Static
  // members of a candidate are not ignored: see
  // StaticCandidateConformsToNonConstMember.
  struct Interface {
    int f() const;

    void* operator new(std::size_t);
    void operator delete(void*) noexcept;
    void* operator new[](std::size_t);
    void operator delete[](void*) noexcept;
  };

  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(is_protocol_conformant<Interface, Candidate>());
  static_assert(
      xyz::detail::protocol_interface_function_infos<^^Interface>().size() ==
      1);
}

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, PlaceholderConversionFunctionsOnAnInterfaceAreRejected) {
  struct AutoInterface {
    int f() const;
    operator auto() const;
  };

  struct DecltypeAutoInterface {
    int f() const;
    explicit operator decltype(auto)();
  };

  struct Candidate {
    int f() const { return 0; }

    operator int() const { return 1; }
  };

  static_assert(conformance_check_rejects<AutoInterface, Candidate>());
  static_assert(conformance_check_rejects<DecltypeAutoInterface, Candidate>());
  // A candidate with the same function is rejected too: the interface is at
  // fault, not the candidate.
  static_assert(conformance_check_rejects<AutoInterface, AutoInterface>());
  static_assert(
      conformance_rejection_message_contains<AutoInterface, Candidate>(
          "conversion function with a placeholder return type '"));
  static_assert(
      conformance_rejection_message_contains<AutoInterface, Candidate>(
          "operator auto"));
  static_assert(
      conformance_rejection_message_contains<DecltypeAutoInterface, Candidate>(
          "operator decltype(auto)"));
}
#endif  // __cpp_constexpr_exceptions

TEST(ConformsToTest, PrivatePlaceholderConversionFunctionIsIgnored) {
  class Interface {
    operator auto() const;

   public:
    int f() const;
  };

  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(is_protocol_conformant<Interface, Candidate>());
}

TEST(ConformsToTest, DeducedPlaceholderConversionFunctionIsAnOrdinaryMember) {
  // A body deduces the return type, so this is `operator int() const`.
  struct Interface {
    operator auto() const { return 0; }
  };

  struct IntInterface {
    operator int() const;
  };

  struct IntCandidate {
    operator int() const { return 1; }
  };

  struct AutoCandidate {
    operator auto() const { return 1; }
  };

  struct Empty {};

  static_assert(is_protocol_conformant<Interface, IntCandidate>());
  static_assert(is_protocol_conformant<Interface, AutoCandidate>());
  static_assert(is_protocol_conformant<IntInterface, AutoCandidate>());
  static_assert(!is_protocol_conformant<Interface, Empty>());
}

TEST(ConformsToTest, OtherPlaceholderFunctionsWithoutABodyAreLost) {
  // `members_of` does not return a function whose return type is not yet
  // deduced, and only `operator auto` and `operator decltype(auto)` can be
  // found by name, so these members are neither forwarded nor rejected.
  struct Interface {
    int f() const;
    auto g() const;
    operator const auto&() const;
  };

  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(is_protocol_conformant<Interface, Candidate>());
}

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, ExplicitObjectInterfaceMembersAreRejected) {
  struct ExplicitObjectInterface {
    int f(this const ExplicitObjectInterface&);
  };

  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(
      conformance_check_rejects<ExplicitObjectInterface, Candidate>());
}
#endif  // __cpp_constexpr_exceptions

struct FirstOperand {};

struct SecondOperand {};

// At namespace scope because a local class cannot declare a member template.
struct InterfaceWithNamedMemberFunctionTemplate {
  template <typename T>
  void named_template(T);
};

// At namespace scope because a local class cannot declare a static data
// member. `[[maybe_unused]]` because Clang warns about an unused variable with
// internal linkage.
struct InterfaceWithReservedStaticDataMember {
  [[maybe_unused]] static const int get_allocator;
};

// At namespace scope because a local class cannot declare a member template.
struct InterfaceWithReservedStaticMemberFunctionTemplate {
  template <typename T>
  static void swap(T&, T&);
};

namespace outside {

// NOLINTBEGIN(cppcoreguidelines-use-enum-class): an unscoped enumeration is
// what's under test.
enum Enumeration : std::uint8_t { swap };

// NOLINTEND(cppcoreguidelines-use-enum-class)

}  // namespace outside

// The next three are at namespace scope because GCC warns about an unused
// type alias in a local class.
struct InterfaceWithReservedTypeAlias {
  using allocator_type = int;
  int f() const;
};

struct InterfaceWithReservedClassNameTypeAlias {
  using protocol_view = int;
  int f() const;
};

// The enumerators of an enumeration declared elsewhere are not members.
struct InterfaceWithEnumerationAlias {
  using Kind = outside::Enumeration;
  int f() const;
};

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, ReservedMemberNamesAreRejected) {
  struct SwapInterface {
    void swap(SwapInterface&) noexcept;
  };

  struct GetAllocatorInterface {
    int get_allocator() const;
  };

  struct AllocatorTypeInterface {
    int allocator_type() const;
  };

  struct Candidate {
    void swap(SwapInterface&) noexcept {}

    int get_allocator() const { return 0; }

    int allocator_type() const { return 0; }
  };

  static_assert(conformance_check_rejects<SwapInterface, Candidate>());
  static_assert(conformance_check_rejects<GetAllocatorInterface, Candidate>());
  static_assert(conformance_check_rejects<AllocatorTypeInterface, Candidate>());
  static_assert(
      conformance_rejection_message_contains<GetAllocatorInterface, Candidate>(
          "reserved member name 'get_allocator'"));
}
#endif  // __cpp_constexpr_exceptions

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, ReservedClassNamesAreRejected) {
  struct ProtocolInterface {
    int protocol() const;
  };

  struct ProtocolViewInterface {
    int protocol_view() const;
  };

  struct Candidate {
    int protocol() const { return 0; }

    int protocol_view() const { return 0; }
  };

  static_assert(conformance_check_rejects<ProtocolInterface, Candidate>());
  static_assert(conformance_check_rejects<ProtocolViewInterface, Candidate>());
  static_assert(
      conformance_rejection_message_contains<ProtocolViewInterface, Candidate>(
          "reserved member name 'protocol_view'"));
}
#endif  // __cpp_constexpr_exceptions

// An interface's inherited member functions would be ignored, so an interface
// with a base class is rejected.
#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, InterfaceWithBaseClassIsRejected) {
  struct Base {
    void f();
  };

  struct OtherBase {
    void g();
  };

  struct EmptyBase {};

  struct SingleBaseInterface : Base {};

  struct MultipleBaseInterface : Base, OtherBase {};

  struct BaseAndMemberInterface : Base {
    void h();
  };

  struct EmptyBaseInterface : EmptyBase {
    void h();
  };

  class PrivateBaseInterface : Base {
   public:
    void h();
  };

  struct Candidate {
    void f();
    void g();
    void h();
  };

  static_assert(conformance_check_rejects<SingleBaseInterface, Candidate>());
  static_assert(conformance_check_rejects<MultipleBaseInterface, Candidate>());
  static_assert(conformance_check_rejects<BaseAndMemberInterface, Candidate>());
  static_assert(conformance_check_rejects<EmptyBaseInterface, Candidate>());
  static_assert(conformance_check_rejects<PrivateBaseInterface, Candidate>());
  // The first base class is the one reported.
  static_assert(
      conformance_rejection_message_contains<MultipleBaseInterface, Candidate>(
          "base class 'Base'"));
  static_assert(
      !conformance_rejection_message_contains<MultipleBaseInterface, Candidate>(
          "OtherBase"));
}
#endif  // __cpp_constexpr_exceptions

TEST(ConformsToTest, CandidateWithBaseClassIsNotRejected) {
  struct Interface {
    void f();
  };

  struct Base {};

  struct Candidate : Base {
    void f();
  };

  static_assert(is_protocol_conformant_v<Interface, Candidate>);
}

// Only a non-static member function would be hidden, but the rule does not
// depend on the kind of member.
#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, ReservedNameIsRejectedWhateverTheMemberKind) {
  struct StaticMemberFunctionInterface {
    static void swap(StaticMemberFunctionInterface&,
                     StaticMemberFunctionInterface&) noexcept;
    int f() const;
  };

  struct DataMemberInterface {
    int swap;
    int f() const;
  };

  struct NestedClassInterface {
    struct get_allocator {};

    int f() const;
  };

  struct ScopedEnumerationInterface {
    enum class swap : std::uint8_t {};
    int f() const;
  };

  // NOLINTBEGIN(cppcoreguidelines-use-enum-class): an unscoped enumeration is
  // what's under test.
  struct EnumeratorInterface {
    enum : std::uint8_t { first, swap };

    int f() const;
  };

  // NOLINTEND(cppcoreguidelines-use-enum-class)

  struct AnonymousUnionInterface {
    union {
      int first;
      int swap;
    };

    int f() const;
  };

  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(
      conformance_check_rejects<StaticMemberFunctionInterface, Candidate>());
  static_assert(conformance_check_rejects<DataMemberInterface, Candidate>());
  static_assert(
      conformance_check_rejects<InterfaceWithReservedTypeAlias, Candidate>());
  static_assert(conformance_check_rejects<NestedClassInterface, Candidate>());
  static_assert(
      conformance_check_rejects<ScopedEnumerationInterface, Candidate>());
  static_assert(conformance_check_rejects<EnumeratorInterface, Candidate>());
  static_assert(
      conformance_check_rejects<AnonymousUnionInterface, Candidate>());
  static_assert(
      conformance_check_rejects<InterfaceWithReservedClassNameTypeAlias,
                                Candidate>());
  static_assert(conformance_check_rejects<InterfaceWithReservedStaticDataMember,
                                          Candidate>());
  static_assert(
      conformance_check_rejects<
          InterfaceWithReservedStaticMemberFunctionTemplate, Candidate>());
  static_assert(
      conformance_rejection_message_contains<InterfaceWithReservedTypeAlias,
                                             Candidate>(
          "reserved member name 'allocator_type'"));
  static_assert(
      conformance_rejection_message_contains<EnumeratorInterface, Candidate>(
          "reserved member name 'swap'"));
  static_assert(conformance_rejection_message_contains<AnonymousUnionInterface,
                                                       Candidate>(
      "reserved member name 'swap'"));
}
#endif  // __cpp_constexpr_exceptions

// A reserved name that is not the name of a public member of the interface
// is not rejected.
TEST(ConformsToTest, ReservedNameThatIsNotAPublicMemberNameIsNotRejected) {
  class PrivateMemberInterface {
    static void swap(PrivateMemberInterface&, PrivateMemberInterface&) noexcept;
    int get_allocator() const;

   public:
    int f() const;
  };

  struct ScopedEnumeratorInterface {
    enum class Kind : std::uint8_t { swap };
    int f() const;
  };

  // A union with a name is not anonymous, so its members are not members of
  // the interface.
  struct NamedUnionInterface {
    union {
      int swap;
    } storage;

    int f() const;
  };

  struct BitFieldInterface {
    int flag : 1;
    int : 3;
    int f() const;
  };

  struct Candidate {
    int f() const { return 0; }
  };

  static_assert(is_protocol_conformant<PrivateMemberInterface, Candidate>());
  static_assert(is_protocol_conformant<ScopedEnumeratorInterface, Candidate>());
  static_assert(
      is_protocol_conformant<InterfaceWithEnumerationAlias, Candidate>());
  static_assert(is_protocol_conformant<NamedUnionInterface, Candidate>());
  static_assert(is_protocol_conformant<BitFieldInterface, Candidate>());
}

// clang-p2996 Workaround: the fork's `members_of` returns private type
// aliases through an unprivileged access context and its `is_public` is
// `false` for public ones, so the public members of a class cannot be
// enumerated there.
#ifndef __clang__
// Returns `true` if the identifiers of the public members of `type` are
// exactly `expected`.
consteval bool public_member_names_are(
    std::meta::info type, std::span<const std::string_view> expected) {
  std::vector<std::string_view> names;
  for (std::meta::info member :
       members_of(type, std::meta::access_context::unprivileged())) {
    if (has_identifier(member)) names.push_back(identifier_of(member));
  }
  std::ranges::sort(names);
  names.erase(std::ranges::unique(names).begin(), names.end());
  std::vector<std::string_view> sorted_expected(expected.begin(),
                                                expected.end());
  std::ranges::sort(sorted_expected);
  return names == sorted_expected;
}
#endif  // __clang__

// A public member added to `protocol` or `protocol_view` hides an interface
// member function of the same name, so it has to be added to
// `reserved_member_names` too; prefer a hidden friend, which reserves no name.
TEST(ConformsToTest, ReservedMemberNamesAreThePublicMembersOfProtocol) {
  struct Interface {
    int f() const;
  };

#ifndef __clang__
  static_assert(public_member_names_are(^^xyz::protocol<Interface>,
                                        xyz::detail::reserved_member_names));
  static_assert(public_member_names_are(^^xyz::protocol_view<Interface>, {
                                                                         }));
  static_assert(
      public_member_names_are(^^xyz::protocol_view<const Interface>, {
                                                                     }));
#endif  // __clang__
}

#ifndef __clang__
// Returns `true` if every name member lookup on `type` can find that does not
// come from the interface carries the `xyz_protocol_` prefix: its non-public
// members and the names of the classes in its base hierarchy. The class's own
// name, `top`, is in `reserved_class_names` instead.
consteval bool internal_names_are_prefixed(std::meta::info type,
                                           std::meta::info top) {
  std::meta::info named =
      has_template_arguments(type) ? template_of(type) : type;
  if (type != top && has_identifier(named) &&
      !identifier_of(named).starts_with("xyz_protocol_")) {
    return false;
  }
  // GCC 16 Workaround: iterating the vectors as range-for temporaries in this
  // recursion reads them outside their lifetime during constant evaluation.
  std::vector<std::meta::info> members =
      members_of(type, std::meta::access_context::unchecked());
  for (std::meta::info member : members) {
    if (has_identifier(member) && !is_public(member) &&
        !identifier_of(member).starts_with("xyz_protocol_")) {
      return false;
    }
  }
  std::vector<std::meta::info> bases =
      bases_of(type, std::meta::access_context::unchecked());
  for (std::meta::info base : bases) {
    if (!internal_names_are_prefixed(type_of(base), top)) return false;
  }
  return true;
}

template <typename T>
consteval bool internal_names_are_prefixed() {
  return internal_names_are_prefixed(dealias(^^T), dealias(^^T));
}
#endif  // __clang__

// Any name `protocol` or `protocol_view` declares, private ones included, or
// that names a class among their bases hides an interface member function of
// the same name. Such names are prefixed `xyz_protocol_`, as a standard
// library would use reserved identifiers.
TEST(ConformsToTest, InternalNamesOfProtocolArePrefixed) {
  struct Interface {
    int f() const;
    int g() const;
    void operator+=(int);
    explicit operator bool() const;
  };

#ifndef __clang__
  static_assert(internal_names_are_prefixed<xyz::protocol<Interface>>());
  static_assert(internal_names_are_prefixed<xyz::protocol_view<Interface>>());
  static_assert(
      internal_names_are_prefixed<xyz::protocol_view<const Interface>>());
#endif  // __clang__
}

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, RejectionMessageNamesTheMember) {
  struct ExplicitObjectInterface {
    void named_function(this ExplicitObjectInterface&);
  };

  struct AddressOfInterface {
    // NOLINTBEGIN(google-runtime-operator): the rejection is what's under
    // test.
    int* operator&();
    // NOLINTEND(google-runtime-operator)
  };

  struct CoAwaitInterface {
    int operator co_await();
  };

  struct Candidate {};

  static_assert(conformance_rejection_message_contains<ExplicitObjectInterface,
                                                       Candidate>(
      "explicit-object member function 'named_function'"));
  static_assert(conformance_rejection_message_contains<
                InterfaceWithNamedMemberFunctionTemplate, Candidate>(
      "member function template 'named_template'"));
  static_assert(
      conformance_rejection_message_contains<AddressOfInterface, Candidate>(
          "address-of operator '"));
  static_assert(
      conformance_rejection_message_contains<AddressOfInterface, Candidate>(
          "operator&"));
  static_assert(
      conformance_rejection_message_contains<CoAwaitInterface, Candidate>(
          "operator co_await"));
}
#endif  // __cpp_constexpr_exceptions

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, RejectionMessageNamesTheOverload) {
  struct Interface {
    Interface& operator=(const FirstOperand&);
    Interface& operator=(const SecondOperand&);
  };

  struct Candidate {};

  // The first rejected overload is the one reported.
  static_assert(conformance_rejection_message_contains<Interface, Candidate>(
      "operator '"));
  static_assert(conformance_rejection_message_contains<Interface, Candidate>(
      "operator="));
  static_assert(conformance_rejection_message_contains<Interface, Candidate>(
      "FirstOperand"));
  static_assert(!conformance_rejection_message_contains<Interface, Candidate>(
      "SecondOperand"));
}
#endif  // __cpp_constexpr_exceptions

#ifdef __cpp_constexpr_exceptions
TEST(ConformsToTest, RejectedOperatorIsNamedTheSameWayByEveryCheck) {
  struct Interface {
    bool operator==(this const Interface&, const FirstOperand&);
  };

  struct Candidate {};

  static_assert(conformance_rejection_message_contains<Interface, Candidate>(
      "explicit-object member function '"));
  static_assert(conformance_rejection_message_contains<Interface, Candidate>(
      "operator=="));
  static_assert(conformance_rejection_message_contains<Interface, Candidate>(
      "FirstOperand"));
}
#endif  // __cpp_constexpr_exceptions

TEST(ConformsToTest, RefQualifiedInterfaceMembersConform) {
  struct LvalueRefInterface {
    void f() &;
  };

  struct ConstLvalueRefInterface {
    void f() const&;
  };

  struct RvalueRefInterface {
    void f() &&;
  };

  struct ConstRvalueRefInterface {
    void f() const&&;
  };

  struct LvalueCandidate {
    void f() &;
  };

  struct ConstLvalueCandidate {
    void f() const&;
  };

  struct RvalueCandidate {
    void f() &&;
  };

  struct ConstRvalueCandidate {
    void f() const&&;
  };

  struct UnqualifiedCandidate {
    void f();
  };

  static_assert(is_protocol_conformant<LvalueRefInterface, LvalueCandidate>());
  static_assert(
      !is_protocol_conformant<LvalueRefInterface, ConstLvalueCandidate>());
  static_assert(!is_protocol_conformant<LvalueRefInterface, RvalueCandidate>());
  static_assert(
      !is_protocol_conformant<LvalueRefInterface, UnqualifiedCandidate>());

  static_assert(
      is_protocol_conformant<ConstLvalueRefInterface, ConstLvalueCandidate>());
  static_assert(
      !is_protocol_conformant<ConstLvalueRefInterface, LvalueCandidate>());
  static_assert(
      !is_protocol_conformant<ConstLvalueRefInterface, ConstRvalueCandidate>());

  static_assert(is_protocol_conformant<RvalueRefInterface, RvalueCandidate>());
  static_assert(!is_protocol_conformant<RvalueRefInterface, LvalueCandidate>());
  static_assert(
      !is_protocol_conformant<RvalueRefInterface, ConstRvalueCandidate>());
  static_assert(
      !is_protocol_conformant<RvalueRefInterface, UnqualifiedCandidate>());

  static_assert(
      is_protocol_conformant<ConstRvalueRefInterface, ConstRvalueCandidate>());
  static_assert(
      !is_protocol_conformant<ConstRvalueRefInterface, RvalueCandidate>());
  static_assert(
      !is_protocol_conformant<ConstRvalueRefInterface, ConstLvalueCandidate>());
}

TEST(ConformsToTest, StaticCandidateConformsToRefQualifiedInterfaceMember) {
  struct Interface {
    int take() &&;
  };

  struct Conforming {
    static int take();
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
}

TEST(ConformsToTest, ExplicitObjectCandidateRefQualificationConformance) {
  struct UnqualifiedInterface {
    int f();
  };

  struct LvalueInterface {
    int f() &;
  };

  struct ConstLvalueInterface {
    int f() const&;
  };

  struct RvalueInterface {
    int f() &&;
  };

  struct ConstRvalueInterface {
    int f() const&&;
  };

  struct LvalueCandidate {
    int f(this LvalueCandidate&) { return 1; }
  };

  struct ConstLvalueCandidate {
    int f(this const ConstLvalueCandidate&) { return 2; }
  };

  struct RvalueCandidate {
    // NOLINTBEGIN(cppcoreguidelines-rvalue-reference-param-not-moved): the
    // test needs a `&&` object parameter, not a move.
    int f(this RvalueCandidate&&) {
      // NOLINTEND(cppcoreguidelines-rvalue-reference-param-not-moved)
      return 3;
    }
  };

  struct ConstRvalueCandidate {
    int f(this const ConstRvalueCandidate&&) { return 4; }
  };

  static_assert(
      is_protocol_conformant<UnqualifiedInterface, LvalueCandidate>());
  static_assert(
      !is_protocol_conformant<UnqualifiedInterface, RvalueCandidate>());

  static_assert(is_protocol_conformant<LvalueInterface, LvalueCandidate>());
  static_assert(!is_protocol_conformant<LvalueInterface, RvalueCandidate>());

  static_assert(
      is_protocol_conformant<ConstLvalueInterface, ConstLvalueCandidate>());
  static_assert(
      !is_protocol_conformant<ConstLvalueInterface, ConstRvalueCandidate>());

  static_assert(is_protocol_conformant<RvalueInterface, RvalueCandidate>());
  static_assert(!is_protocol_conformant<RvalueInterface, LvalueCandidate>());

  static_assert(
      is_protocol_conformant<ConstRvalueInterface, ConstRvalueCandidate>());
  static_assert(
      !is_protocol_conformant<ConstRvalueInterface, ConstLvalueCandidate>());
}

TEST(ConformsToTest, MemberQualifiersOfMatchesAllQualifiers) {
  struct Qualifiers {
    void unqualified();
    void const_qualified() const;
    void lvalue_qualified() &;
    void const_lvalue_qualified() const&;
    void rvalue_qualified() &&;
    void const_rvalue_qualified() const&&;
  };

  using xyz::detail::member_qualifiers;

  static_assert(xyz::detail::member_qualifiers_of(^^Qualifiers::unqualified) ==
                member_qualifiers::unqualified);
  static_assert(
      xyz::detail::member_qualifiers_of(^^Qualifiers::const_qualified) ==
      member_qualifiers::const_qualified);
  static_assert(
      xyz::detail::member_qualifiers_of(^^Qualifiers::lvalue_qualified) ==
      member_qualifiers::lvalue_qualified);
  static_assert(
      xyz::detail::member_qualifiers_of(^^Qualifiers::const_lvalue_qualified) ==
      member_qualifiers::const_lvalue_qualified);
  static_assert(
      xyz::detail::member_qualifiers_of(^^Qualifiers::rvalue_qualified) ==
      member_qualifiers::rvalue_qualified);
  static_assert(
      xyz::detail::member_qualifiers_of(^^Qualifiers::const_rvalue_qualified) ==
      member_qualifiers::const_rvalue_qualified);
}

TEST(ConformsToTest, UnqualifiedInterfaceDoesNotMatchRefQualifiedCandidate) {
  struct Interface {
    void f();
  };

  struct LvalueRefCandidate {
    void f() &;
  };

  struct RvalueRefCandidate {
    void f() &&;
  };

  static_assert(!is_protocol_conformant<Interface, LvalueRefCandidate>());
  static_assert(!is_protocol_conformant<Interface, RvalueRefCandidate>());
}

TEST(ConformsToTest, OverloadedMemberFunctionsConform) {
  struct Interface {
    int compute(int value);
    double compute(double value);
    std::string compute(const std::string& value) const;
  };

  struct Conforming {
    int compute(int value) { return value; }

    double compute(double value) { return value; }

    std::string compute(const std::string& value) const { return value; }
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
}

TEST(ConformsToTest, CandidateMissingOverloadDoesNotConform) {
  struct Interface {
    int compute(int value);
    double compute(double value);
    std::string compute(const std::string& value) const;
  };

  struct MissingOverloads {
    int compute(int value) { return value; }
  };

  static_assert(!is_protocol_conformant<Interface, MissingOverloads>());
}

TEST(ConformsToTest, CandidateWithExtraOverloadsConforms) {
  struct Interface {
    int compute(int value);
  };

  struct CandidateWithExtraOverload {
    int compute(int value) { return value; }

    double compute(double value) { return value; }
  };

  static_assert(
      is_protocol_conformant<Interface, CandidateWithExtraOverload>());
}

TEST(ConformsToTest, OverloadsByArityConform) {
  struct Interface {
    int f(int a);
    int f(int a, int b);
  };

  struct Conforming {
    int f(int a) { return a; }

    int f(int a, int b) { return a + b; }
  };

  struct MissingUnaryOverload {
    int f(int a, int b) { return a + b; }
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
  static_assert(!is_protocol_conformant<Interface, MissingUnaryOverload>());
}

TEST(ConformsToTest, ConstAndNonConstOverloadPairConforms) {
  struct Interface {
    int f() const;
    int f();
  };

  struct Conforming {
    int f() const { return 1; }

    int f() { return 2; }
  };

  struct ConstOnly {
    int f() const { return 1; }
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
  static_assert(!is_protocol_conformant<Interface, ConstOnly>());
}

TEST(ConformsToTest, CallOperatorConforms) {
  struct Interface {
    int operator()(int x) const;
  };

  struct Conforming {
    int operator()(int x) const { return x + 1; }
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());

  auto lambda = [](int x) { return x + 1; };
  static_assert(is_protocol_conformant<Interface, decltype(lambda)>());
}

TEST(ConformsToTest, CallOperatorWithWrongSignatureDoesNotConform) {
  struct Interface {
    int operator()(int x) const;
  };

  struct WrongParam {
    int operator()(double x) const { return static_cast<int>(x); }
  };

  struct NonConst {
    int operator()(int x) { return x; }
  };

  static_assert(!is_protocol_conformant<Interface, WrongParam>());
  static_assert(!is_protocol_conformant<Interface, NonConst>());
}

TEST(ConformsToTest, MutableLambdaConformsToNonConstCallOperator) {
  struct Interface {
    int operator()(int x);
  };

  auto mutable_lambda = [](int x) mutable { return x + 1; };
  auto const_lambda = [](int x) { return x + 1; };

  static_assert(is_protocol_conformant<Interface, decltype(mutable_lambda)>());
  static_assert(!is_protocol_conformant<Interface, decltype(const_lambda)>());
}

TEST(ConformsToTest, OverloadedCallOperatorsConform) {
  struct Interface {
    int operator()(int x);
    double operator()(double x);
    std::string operator()(const std::string& x) const;
  };

  struct Conforming {
    int operator()(int x) { return x * 2; }

    double operator()(double x) { return x * 3.0; }

    std::string operator()(const std::string& x) const { return x + x; }
  };

  struct MissingOverloads {
    int operator()(int x) { return x * 2; }
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
  static_assert(!is_protocol_conformant<Interface, MissingOverloads>());
}

TEST(ConformsToTest, StaticCandidateConformsToConstMember) {
  struct Interface {
    int value() const;
  };

  struct Conforming {
    static int value();
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
}

TEST(ConformsToTest, StaticCandidateConformsToNonConstMember) {
  struct Interface {
    int next();
  };

  struct Conforming {
    static int next();
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
}

TEST(ConformsToTest, StaticCandidateWithWrongSignatureDoesNotConform) {
  struct Interface {
    int value(int x) const;
  };

  struct WrongParam {
    static int value(double x);
  };

  struct WrongReturn {
    static double value(int x);
  };

  static_assert(!is_protocol_conformant<Interface, WrongParam>());
  static_assert(!is_protocol_conformant<Interface, WrongReturn>());
}

TEST(ConformsToTest, NoexceptInterfaceRequiresNoexceptStaticCandidate) {
  struct Interface {
    int value() const noexcept;
  };

  struct Conforming {
    static int value() noexcept;
  };

  struct NonNoexcept {
    static int value();
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
  static_assert(!is_protocol_conformant<Interface, NonNoexcept>());
}

TEST(ConformsToTest, InterfaceStaticMembersAreIgnored) {
  struct Interface {
    static int helper();
    int value() const;
  };

  struct Conforming {
    int value() const { return 1; }
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
}

TEST(ConformsToTest, StaticCallOperatorConforms) {
  struct Interface {
    int operator()(int x) const;
  };

  struct Conforming {
    static int operator()(int x) { return x + 1; }
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
}

TEST(ConformsToTest, StaticOverloadConformsAlongsideNonStatic) {
  struct Interface {
    int f(int x) const;
    int f(double x) const;
  };

  struct Conforming {
    int f(int x) const { return x; }

    static int f(double x) { return static_cast<int>(x); }
  };

  static_assert(is_protocol_conformant<Interface, Conforming>());
}

}  // namespace
}  // namespace xyz::tests
