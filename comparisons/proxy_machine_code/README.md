# Machine code generated for `protocol` and `proxy`

This compares the x86-64 code GCC generates for `xyz::protocol` and
`xyz::protocol_view` with the code it generates for `pro::proxy` and
`pro::proxy_view` from [proxy](https://github.com/ngcpp/proxy) 4.1.0, the
implementation of P3086.

[protocol_cases.cc](protocol_cases.cc) and [proxy_cases.cc](proxy_cases.cc)
define the same functions over the same interface and the same conforming
types from [shapes.h](shapes.h). Both builds compile them and run
[cases_test.cc](cases_test.cc) against each.

[machine_code.md](machine_code.md) lists the code of every function and the
size of every symbol, as GCC 16 from Ubuntu 26.04 generates them with
`-std=c++26 -O2 -DNDEBUG -march=x86-64-v3`, the level of x86-64 that has AVX2.
GCC trunk (17.0.0 20260906) generates the same code, and `-O3` changes only
the order of a few instructions. The excerpts below follow that listing.
[Compiler Explorer](https://godbolt.org/z/vbW6GPaEe) shows both side by side
with a newer GCC trunk, whose code for `protocol` differs in one register move
and the order of a few instructions.

## Summary

| Case                                    | Verdict                | Cause                     |
| --------------------------------------- | ---------------------- | ------------------------- |
| Call through an owner                   | Same                   |                           |
| Call through a view passed by value     | Different              | Design                    |
| Call through a view passed by reference | Same                   |                           |
| Call with the concrete type visible     | Same                   |                           |
| `noexcept` members                      | Same                   |                           |
| Construction                            | Same                   |                           |
| Copy and destruction                    | Same                   |                           |
| Move                                    | Different              | Design                    |
| Cast to the stored type                 | Different              | Implementation            |
| The stored type                         | Same                   |                           |
| Object and vtable sizes                 | Different              | Design and implementation |

The two libraries dispatch in the same way: the wrapper holds a pointer to a
vtable, a static table of function pointers with one table for each conforming
type, and each entry is a small function that finds the object and calls the
member. Where the generated code differs, it is because `proxy` moves by
copying bytes, because `proxy_view` is a `proxy`, because `proxy` casts with a
call through its vtable, and because `protocol` keeps more in its vtable.

## The interface and the types

```c++
struct Shape {                       // protocol
  double area() const;
  void scale(double factor);
  int sides() const noexcept;
};

struct Shape : pro::facade_builder   // proxy
    ::add_convention<MemArea, double() const>
    ::add_convention<MemScale, void(double factor)>
    ::add_convention<MemSides, int() const noexcept>
    ::support_copy<pro::constraint_level::nontrivial>
    ::build {};
```

`Circle` is one `double` and defines its members inline; both libraries store
it inside the wrapper. `Polygon` is six `double`s with members defined in
another translation unit; both libraries allocate it.

A `proxy` knows the type it stores only when its facade adds
`pro::skills::rtti`, so the cases of [The stored type](#the-stored-type) have
a facade of their own. Every other case, and every size below, is of `Shape`.

```c++
using TypedOwner = Owner;            // protocol

struct TypedShape : pro::facade_builder   // proxy
    ::add_facade<Shape>
    ::add_skill<pro::skills::rtti>
    ::build {};
using TypedOwner = pro::proxy<TypedShape>;
```

## Call through an owner

The concrete type is hidden: the function takes the wrapper by reference.

```c++
double owner_area(const Owner& owner) { return owner.area(); }
```

```asm
; protocol
mov  rax, QWORD PTR [rdi+24]     ; vtable
jmp  QWORD PTR [rax+8]           ; entry for area

; proxy
mov  rax, QWORD PTR [rdi]        ; vtable
jmp  QWORD PTR [rax+16]          ; entry for area
```

The entry for `Circle::area`, whose body is visible, contains the body:

```asm
; protocol
vmovsd  xmm1, QWORD PTR [rdi]    ; radius, at the start of the storage
vmulsd  xmm0, xmm1, QWORD PTR .LC0[rip]
vmulsd  xmm0, xmm0, xmm1
ret

; proxy
vmovsd  xmm1, QWORD PTR [rdi+8]  ; radius, after the vtable pointer
vmulsd  xmm0, xmm1, QWORD PTR .LC0[rip]
vmulsd  xmm0, xmm0, xmm1
ret
```

The entry for `Polygon::area`, whose body is hidden, loads the heap pointer
and tail-calls the member:

```asm
; protocol
mov  rdi, QWORD PTR [rdi]
jmp  Polygon::area() const

; proxy
mov  rdi, QWORD PTR [rdi+8]
jmp  Polygon::area() const
```

**Same.** Each makes two dependent loads and an indirect tail call, and each
knows from the stored type alone whether the object is inline or allocated, so
neither branches. Each passes the entry the address it was called with: for
`proxy` that is the whole `proxy`, and for `protocol` it is the storage,
which is its first member.

## Call through a view

```c++
double view_area(View view) { return view.area(); }
double view_reference_area(const View& view) { return view.area(); }
```

Both views are two pointers, passed in two registers.

```asm
; protocol, by value
jmp  QWORD PTR [rsi+8]           ; rdi already holds the object's address

; proxy, by value
sub   rsp, 24
xchg  rsi, rdi
mov   QWORD PTR [rsp+8], rdi     ; spill the view
mov   rdi, rsp
mov   QWORD PTR [rsp], rsi
call  QWORD PTR [rsi]            ; pass the entry the view's address
add   rsp, 24
ret
```

```asm
; protocol, by reference
mov  rax, QWORD PTR [rdi+8]      ; vtable
mov  rdx, QWORD PTR [rdi]        ; object
mov  rax, QWORD PTR [rax+8]
mov  rdi, rdx
jmp  rax

; proxy, by reference
mov  rax, QWORD PTR [rdi]        ; vtable
jmp  QWORD PTR [rax]             ; the entry loads the object pointer
```

**Different by value, the same by reference.** `proxy_view<F>` is
`proxy<observer_facade<F>>`, so its entries take the address of the `proxy`
like any other. A view passed in registers has to be written to the stack
first, and the call cannot be a tail call. `protocol_view` has its own vtable
whose entries take the object's address, so a view in registers is called with
one load. The cost is a second vtable and a second set of entries for every
type a `protocol` stores. By reference each makes three loads.

## Call with the concrete type visible

```c++
double visible_owner_area(double radius) {
  Owner owner(Circle{radius});
  return owner.area();
}
double visible_view_area(Circle& circle) {
  View view(circle);
  return view.area();
}
```

**Same.** In both libraries the call is devirtualised and `Circle::area` is
inlined. Neither owner is removed: each still stores its vtable pointer and
calls its destroy entry, now directly. With `Polygon` the call becomes a
direct `call Polygon::area() const` in both. Both views disappear completely:

```asm
; protocol and proxy
vmovsd  xmm1, QWORD PTR [rdi]
vmulsd  xmm0, xmm1, QWORD PTR .LC0[rip]
vmulsd  xmm0, xmm0, xmm1
ret
```

## `noexcept` members

```c++
double guarded_area(const Owner& owner) { Guard guard; return owner.area(); }
int guarded_sides(const Owner& owner) { Guard guard; return owner.sides(); }
```

**Same.** Both carry `noexcept` into the type of the vtable entry. The call to
`area` gets a landing pad that destroys `guard` and resumes unwinding; the
call to `sides` gets none. No entry has unwinding code of its own.

## Construction, copy and destruction

```asm
; protocol, make_circle
mov     QWORD PTR [rdi+24], OFFSET owning_vtable_for<Shape, Circle>
mov     rax, rdi
vmovsd  QWORD PTR [rdi], xmm0
ret

; proxy, make_circle
mov     QWORD PTR [rdi], OFFSET vtable of Shape for Circle
mov     rax, rdi
vmovsd  QWORD PTR [rdi+8], xmm0
ret
```

**Same.** Each stores the vtable pointer and the radius. Constructing a
`Polygon` is `operator new`, the copy, and two stores in both.

Copy is one indirect call through the vtable in both, and destruction is one
indirect tail call. `proxy` tests for an empty `proxy` first. `protocol` does
not test: a valueless `protocol` points to a vtable whose entries have
nothing to copy or destroy.

## Move

```c++
Owner move(Owner&& owner) { return std::move(owner); }
```

```asm
; protocol
push     rbp
mov      rdx, rdi
mov      rbp, rdi
push     rbx
mov      rbx, rsi
sub      rsp, 8
mov      rax, QWORD PTR [rsi+24]
mov      QWORD PTR [rdi+24], rax
mov      rdi, rsi
call     QWORD PTR [rax+56]          ; relocate entry for the stored type
mov      QWORD PTR [rbx+24], OFFSET null_owning_vtable<Shape>
add      rsp, 8
mov      rax, rbp
pop      rbx
pop      rbp
ret

; proxy
mov      rax, rdi
cmp      QWORD PTR [rsi], 0
je       .empty
vmovdqu  xmm0, XMMWORD PTR [rsi+8]   ; copy the stored bytes
vmovdqu  XMMWORD PTR [rdi+8], xmm0
mov      rdx, QWORD PTR [rsi]
mov      QWORD PTR [rdi], rdx
mov      QWORD PTR [rsi], 0
ret
.empty:
mov      QWORD PTR [rdi], 0
ret
```

**Different.** A facade states how a `proxy` relocates, and the default is
trivially: a `proxy` then holds only what can be moved by copying its bytes,
and `make_proxy` allocates any type that cannot. A move needs no call.
`protocol` stores in its buffer any type that fits and has a non-throwing
move constructor, so a move has to run that constructor through the vtable.

## The stored type

```c++
const std::type_info& stored_type(const TypedOwner& owner) {
  return target_type(owner);              // proxy: proxy_typeid(*owner)
}
Circle* cast_to_circle(TypedOwner& owner) {
  return protocol_cast<Circle>(&owner);   // proxy: proxy_cast<Circle>(&*owner)
}
```

```asm
; protocol, stored_type
mov  rax, QWORD PTR [rdi+24]     ; vtable
mov  rax, QWORD PTR [rax]        ; type_info of the stored type
ret

; proxy, stored_type
mov  rax, QWORD PTR [rdi]        ; vtable
mov  rax, QWORD PTR [rax+64]     ; type_info of the stored type
ret
```

**Same.** Each vtable holds a pointer to the `type_info`.

```asm
; protocol, cast_to_circle
mov  rax, QWORD PTR [rdi+24]     ; vtable
mov  rdx, rdi
mov  rax, QWORD PTR [rax]        ; type_info of the stored type
mov  rdi, QWORD PTR [rax+8]      ; its name
cmp  rdi, OFFSET typeinfo name for Circle
je   .same
...                              ; otherwise compare the names with strcmp
.same:
mov  rax, rdx                    ; the storage, which holds the Circle
ret

; proxy, cast_to_circle
sub      rsp, 56
mov      rdx, QWORD PTR [rdi]              ; vtable
mov      QWORD PTR [rsp+8], 0              ; the result
lea      rax, [rsp+8]
sub      rsp, 32
mov      QWORD PTR [rsp+48], OFFSET typeinfo for Circle
mov      QWORD PTR [rsp+56], 1             ; by address, and not to const
mov      QWORD PTR [rsp+64], rax
vmovdqa  xmm0, XMMWORD PTR [rsp+48]
mov      QWORD PTR [rsp+16], rax
vmovdqu  XMMWORD PTR [rsp], xmm0           ; pass what the cast asks for
call     QWORD PTR [rdx+40]                ; cast entry for the stored type
mov      rax, QWORD PTR [rsp+40]
add      rsp, 88
ret
```

**Different.** A cast has to find out whether the object is a `Circle`, and
both libraries do it by comparing the `type_info` of the stored type with
`typeid(Circle)`. `protocol` makes the comparison in `cast_to_circle` itself:
it loads the `type_info` from the vtable and compares, with no call through
the vtable. On a match the object is a `Circle`, which is stored in the
buffer, so the cast returns the address of the storage. For `proxy` a cast
is a member of the facade like any other, which is what `pro::skills::rtti`
adds, so `cast_to_circle` makes an indirect call to a function emitted for
each stored type. That function is passed `typeid(Circle)`, compares it with
the `typeid` of its own stored type, and writes the object's address through a
pointer. One entry serves casts to a reference, to a pointer and to a value,
so the call passes a description of the cast on the stack.

`target_type` and `protocol_cast` work with every interface, so `protocol`
emits what they need for every type it stores: the `type_info` of the type,
and a pointer to that `type_info` in each of the type's two vtables. A stored
type has one vtable that a `protocol` points to and one that a
`protocol_view` points to, for the reason given in
[Object and vtable sizes](#object-and-vtable-sizes). `proxy` emits the
equivalent only for a facade that adds `pro::skills::rtti`. For a stored
type, the vtable of `TypedShape` is 72 bytes where the vtable of `Shape` is
40: it adds three cast entries, for an lvalue, a const lvalue and an rvalue,
and a pointer to the `type_info`. Each stored type emits a function for each
of the three cast entries.

## Object and vtable sizes

|                                   | `protocol` | `proxy` |
| --------------------------------- | ---------- | ------- |
| `sizeof` owner                    | 32         | 24      |
| `sizeof` view                     | 16         | 16      |
| Vtable for a stored type, bytes   | 80 + 32    | 40      |
| Vtable for a viewed type, bytes   | 32         | 24      |
| Functions for a stored type       | 10         | 5       |
| Functions for a viewed type       | 3          | 3       |
| Code for `Circle`, bytes          | 79         | 88      |
| Code for `Polygon`, bytes         | 114        | 106     |

**Different.** Each cause is listed below with the reason for it and what the
alternative would cost. #537 tracks the ones that are choices of this
implementation.

The sizes above are of `Shape`. The totals under "Sizes" in
[machine_code.md](machine_code.md) count everything each library emits, which
for `proxy` includes the vtables and functions of `TypedShape`.

By design:

- A facade states what a `proxy` supports, and its vtable holds nothing else.
  `Shape` asks for copy, so the vtable has five entries: copy, destroy and the
  three members. A facade has to ask for run-time type information, and can
  ask for a buffer of another size than two pointers. `protocol` has nowhere
  to state any of this.
- `protocol` has nowhere to state how a stored type relocates either, and it
  stores in its buffer any type that fits and has a non-throwing move
  constructor. Its vtable therefore has an entry that runs the move
  constructor of an object in the buffer.
- `protocol` is allocator-aware. An allocated object cannot change owner
  between two allocators that compare unequal, so moving it means allocating
  again and running its move constructor, which is another entry.
- A `protocol_view` can be made from any `protocol`, whose stored type is not
  known where the view is made, so a `protocol` emits what a view needs for
  every type it stores. `proxy` emits it only for a type that is viewed.
  `Circle` is viewed in these cases and `Polygon` is not, which is part of
  the difference in code size.

By implementation, for something in return:

- The buffer of `protocol` is three pointers, which the proposal leaves open.
  The owner is one pointer larger for it. In return a type of three pointers,
  such as a `std::vector`, is stored without an allocation.
- Both vtables hold the `type_info` of the type, for `target_type` and
  `protocol_cast`, which are not in [DRAFT.md](../../DRAFT.md). Every stored
  type emits its `typeinfo` for it. Taking the entry out means taking the two
  functions out, or making them something an interface asks for.
- What a view needs is a second vtable with entries of its own, which take
  the address of the object instead of the address of the storage. In return
  a view passed by value is called with one load and a tail call. With one
  set of entries, either a view would pass the address of something that
  holds the object's address, as a `proxy_view` does, or every call through
  an owner would first find the object. For a type stored in the buffer the
  two sets of entries are the same instructions, because the storage and the
  object have the same address, but they are still two sets of functions.
- The owning vtable records where the object is stored: in the buffer,
  allocated, or nowhere. Making a view from a `protocol` reads it to find the
  object without knowing its type. `valueless_after_move` reads it too.
  Comparing the vtable pointer with the address of the valueless vtable would
  save that load, but a shared library built with hidden visibility has its
  own copy of that vtable.
- A valueless `protocol` points to vtables of its own, emitted once for each
  interface, whose entries do nothing. In return copy, move and destroy do
  not test for a valueless `protocol`. An empty `proxy` holds a null pointer,
  and `proxy` tests for it.

By implementation, for nothing in return:

- The move entry is there for every allocator. An allocator that is always
  equal, such as the default, takes the object and never calls it, so its
  function for every stored type is only a trap instruction.
- The copy entry is there whatever the interface supports. An interface that
  cannot be copied still gets a function for every stored type, which
  nothing calls.

By the implementation of `proxy`:

- `proxy` holds a vtable of one or two entries inside the `proxy` instead of
  pointing to it, which saves a load on each call. `Shape` has too many
  entries for that.

## With assertions enabled

Without `-DNDEBUG`, a call through a `protocol` tests the entry it has
loaded, which is null in the vtable of a valueless `protocol`, and a call
through a `proxy` tests the vtable pointer it has loaded. A call through a
`proxy_view` has the same test. A call through a `protocol_view` has none
(#284).

## Reproducing

The CMake build compiles the two files with `-O2 -DNDEBUG -march=x86-64-v3`,
whatever the build type, and writes the listing to
`comparisons/proxy_machine_code/machine_code.md` in the build directory. It
does so on x86-64 Linux with GCC.

```bash
./scripts/cmake.sh build
```

The "Machine code listing" workflow does the same with GCC 16 from Ubuntu
26.04 and fails when the result differs from [machine_code.md](machine_code.md).
It is not a required status check. When the generated code changes, replace
the checked-in listing and update the text above where it describes that
code. A failed run uploads its listing as an artifact; on Ubuntu 26.04 with
`g++-16` installed, this writes the same file:

```bash
CXX=g++-16 CC=gcc-16 ./scripts/cmake.sh build -B machine-code-listing
cp build/machine-code-listing/comparisons/proxy_machine_code/machine_code.md \
  comparisons/proxy_machine_code/
```

The Compiler Explorer link is updated by hand. Compiler Explorer does not have
`protocol`, so one pane holds `protocol_cases.cc` with every `#include "..."`
replaced by the file it names. The other holds `proxy_cases.cc`, treated the
same way, and takes proxy as a library. Both add `-std=c++26` to the flags
above, and the `protocol` pane adds `-freflection`.

`MODULE.bazel` and `CMakeLists.txt` pin the version of proxy.
