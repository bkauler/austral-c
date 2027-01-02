# Calling C

This tutorial follows [Generics and type classes](20-generics.md). It needs no
libraries. Knowing a little C helps.

## 1. The idea, and the price

austral-c turns your program into C, so it can call C functions. You might want
one which Austral and its library do not offer.

The price is safety. The compiler cannot look inside C. It cannot check linear
values, capabilities or array bounds there. So a module which calls C must say
so on its first line:

```ada
pragma Unsafe_Module
```

## 2. Two C functions

Write the C function's description as a comment, then the Austral one. Save this
as `Abs.aum`:

<!-- file: Abs.aum -->
```ada
pragma Unsafe_Module

-- int abs(int x);
pragma Foreign_Import(External_Name => "abs")
function cAbs(x: Int32): Int32
end cAbs

-- int puts(const char *s);
pragma Foreign_Import(External_Name => "puts")
function cPuts(text: Span[Nat8, Static]): Int32
end cPuts

function main(): ExitCode
    printLn(cAbs(-42))
    let result: Int32 := cPuts("Hello from C")
    return ExitSuccess()
end main
```

    ./austral-c compile Abs.aum --entrypoint=Abs:main --output=abs
    ./abs

Output:

    42
    Hello from C

* `pragma Foreign_Import` gives the C name. The Austral function can have
  another name.
* The function has no code: just `end`.
* Take out the first line, and the compiler says:
  `Can't declare a foreign function in a safe module.`

| C type | Austral type |
|---|---|
| `int` | `Int32` |
| `size_t` | `Index` |
| `double` | `Float64` |
| `char *` you pass in | `Span[Nat8, ...]` |
| `char *` you get back | `Address[Nat8]` |

**You must get these right.** The compiler believes you. A wrong type can give a
wrong answer or a crash.

## 3. Text

C expects text to end with a zero byte. Text written in your program, such as
`"Hello from C"`, does. A span taken from part of something else may not, and C
would carry on reading past it. Passing a span gives C only the address, not the
length.

## 4. Wrap it up

Keep the C in one small module, and give the rest of your program a safe
function. `Env.aui` is the safe face:

<!-- file: Env.aui -->
```ada
module Env
    -- Print the value of an environment variable. No "unsafe" is needed to use it.
    function show(name: Span[Nat8, Static]): Unit
end module
```

`Env.aum` does the unsafe work:

<!-- file: Env.aum -->
```ada
pragma Unsafe_Module

import Austral.Memory (
    Address,
    Pointer,
    nullCheck,
    positiveOffset,
    load
)

module Env
    -- char *getenv(const char *name);
    pragma Foreign_Import(External_Name => "getenv")
    function cGetenv(name: Span[Nat8, Static]): Address[Nat8]
    end cGetenv

    -- int putchar(int c);
    pragma Foreign_Import(External_Name => "putchar")
    function cPutchar(byte: Int32): Int32
    end cPutchar

    function show(name: Span[Nat8, Static]): Unit
        case nullCheck(cGetenv(name)) of
            when Some(value as start: Pointer[Nat8]) do
                var i: Index := 0
                var byte: Nat8 := load(start)
                while byte /= 0 do
                    printByte(byte)
                    i := i + 1
                    byte := load(positiveOffset(start, i))
                end while
                printLn("")
            when None do
                printLn("(not set)")
        end case
        return nil
    end show

    function printByte(byte: Nat8): Unit
        case toInt32(byte) of
            when Some(value as number: Int32) do
                let written: Int32 := cPutchar(number)
            when None do
                skip
        end case
        return nil
    end printByte
end module
```

`Home.aum` needs no `pragma`, and has no idea that C is involved:

<!-- file: Home.aum -->
```ada
import Env (show)

function main(): ExitCode
    show("HOME")
    show("NO_SUCH_THING")
    return ExitSuccess()
end main
```

    ./austral-c compile Env.aui,Env.aum Home.aum --entrypoint=Home:main --output=home
    ./home

The output is your home directory, then `(not set)`. For example:

    /root
    (not set)

* C may return "nothing" (`NULL`). `nullCheck` turns an `Address` into an
  `Option`, so you have to deal with that before you can read anything.
* `load` reads one byte, and `positiveOffset` moves along. Nothing checks that
  you stop, so the loop must look for the zero.

## 5. Other C libraries

The compiler links only the usual C library (and GTK, for `Standard.GUI.Gtk`).
For another one, have the compiler write the C, then build it yourself. To call
`cbrt` from the maths library, which needs `-lm` on many systems,
save this as `Root.aum`:

```ada
pragma Unsafe_Module

-- double cbrt(double x);
pragma Foreign_Import(External_Name => "cbrt")
function cCbrt(x: Float64): Float64
end cCbrt

function main(): ExitCode
    if cCbrt(27.0) = 3.0 then
        printLn("The cube root of 27 is 3.")
    end if
    return ExitSuccess()
end main
```

Then:

    ./austral-c compile Root.aum --entrypoint=Root:main \
        --target-type=c --output=root.c
    gcc -w root.c -o root -lm

## 6. Before you use C

* Look in the standard library first. It may already be there.
* Keep unsafe modules small, and check them carefully.
* Capabilities do not bind C. A safe face can ask for one, such as
  `FilesystemCapability`, so that callers can still see what it touches.
* If the C compiler complains about "conflicting types", the function is already
  declared differently somewhere else, and this declaration cannot be used as it
  stands.

When you use someone else's code, search it for `Unsafe_Module`. Those are the
parts you have to trust.

Next: [Borrowing and regions](22-borrowing.md).
