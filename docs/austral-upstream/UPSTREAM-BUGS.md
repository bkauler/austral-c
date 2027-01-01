# Bugs found in the original Austral compiler (commit 0962d2a8)

Items 1-4 and 6-9 were reproduced with the OCaml compiler built from that
commit, running the result under AddressSanitizer. Not checked against the
project's issue tracker.

## 1. A safe program can return a reference to a dead local
test/reject/Dangle.aum. No unsafe module. Result: stack-use-after-return.
Borrow regions are not held apart from a function's region parameters.

## 2. A safe program can turn an integer into a reference
test/reject/Forge.aum: a `U` is returned where a `T` is declared.
Result: read of address 0x1337, the number written in the source.
In TypeMatch.ml, `match_type_var` binds one type variable to a different one
instead of reporting a mismatch.

## 3. Instance methods are not checked against the typeclass
test/reject/Inst2.aum: the class says a method returns `&[T, R]`, the instance
returns Int64. Result: read of address 0x1337.
test/reject/Miss.aum (an instance that omits a method) stops the original with
an internal error instead of a type error.

## 4. Use-after-free in the standard library
standard/src/Buffer.aum, `bump`: after `resizeArray` (realloc), `memcpy` reads
the old pointer. The library's own tests fail with heap-use-after-free.
Fix: delete the `memcpy`; realloc already keeps the contents. Fixed in this
project's copy.

## 5. Copy-paste slip in the built-in Pervasive module
`instance Printable(Unit)` has no `printSpan`, and `instance Printable(Bool)`
declares it with `Span[Unit, R]`. The port's embedded copy corrects both.

## 6. A variable can be used in its own initialiser
test/reject/Self.aum: `let r: &[Int32, Static] := r;` compiles.
Result: read through an uninitialised pointer.

## 7. A borrowed variable can be overwritten
test/reject/Overwrite.aum: a union is replaced while a `case` holds a
reference into its old contents. Result: read of address 0x1337.

## 8. A safe module can contain raw C
test/reject/Safe_embed.aum: `@embed(Unit, "puts(\"raw\")")` compiles without
`pragma Unsafe_Module;` and the C is copied into the output. `Foreign_Import`
is checked, but `@embed` is not, so any safe module can do anything C can.
The test test-programs/suites/001-trivial/005-hello-world relies on this.

## 9. The type written in a borrow statement is ignored
test/reject/Borrow_type.aum: `borrow r: &[Bool, R] := &x` compiles when `x` is
an `Int32`. Not a memory-safety hole, but the text misleads the reader. Wrong
types of this kind are in standard/src/StringBuilder.aum (`writeString`) and
test-programs/suites/007-borrowing/016-borrow-free. The specification also
still shows the syntax from before commit bf1f8d57.

## 10. Empty input aborts in the standard library
`writeString` (StringBuilder.aum) and `fill` (Buffer.aum) loop to `size - 1`
without checking for zero, so `Index` subtraction overflows and the program
aborts. Fixed in this project's copy.

## 11. Buffer overflow after `initialize` in the standard library
Buffer.aum: `initialize(n, x)` with n >= 16 made a buffer whose capacity
equalled its size, but `insert` only grows when size + 1 equals capacity, so
the next `insertBack` wrote past the end. Found with AddressSanitizer in this
project's copy; the code came from upstream, but it was not run against the
original compiler. Fixed here.

## 12. `Index` does not convert to `Int8`, `Int16` or `Int64`
`toInt8`, `toInt16` and `toInt64` of an `Index` always returned `None`. The
lower bound was checked by comparing the unsigned value with a negative
constant, which C converts to a huge unsigned number. The text came from the
original compiler's built-in module (not run against that compiler). Fixed
here: only the upper bound is checked. test/suites/012-numbers covers it.
