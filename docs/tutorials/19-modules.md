# Writing your own module

This tutorial follows [Handling errors](18-errors.md). It needs no libraries.

## 1. Why

When a program grows, one long file is hard to find your way around. A
**module** is a part of a program in its own file, which other parts can use.
You have been importing modules since the early tutorials. Now you will write
one.

A module has up to two files:

| File | Called | Holds |
|---|---|---|
| `Name.aui` | interface | what other code may use |
| `Name.aum` | body | how it works |

## 2. A module about temperature

The interface is a list of what is on offer. A function here has its first line
only, with no code. Save this as `Temperature.aui`:

<!-- file: Temperature.aui -->
```ada
module Temperature
    constant Boiling: Int32

    function toFahrenheit(celsius: Int32): Int32

    function describe(celsius: Int32): Span[Nat8, Static]
end module
```

Now the body, `Temperature.aum`:

<!-- file: Temperature.aum -->
```ada
module Temperature
    constant Boiling: Int32 := 100

    -- Not in Temperature.aui, so private.
    constant Freezing: Int32 := 0

    function toFahrenheit(celsius: Int32): Int32
        return ((celsius * 9) / 5) + 32
    end toFahrenheit

    function describe(celsius: Int32): Span[Nat8, Static]
        if celsius <= Freezing then
            return "ice"
        else if celsius >= Boiling then
            return "steam"
        end if
        return "water"
    end describe
end module
```

And a program which uses it, `Weather.aum`:

<!-- file: Weather.aum -->
```ada
import Temperature (Boiling, toFahrenheit, describe)

function report(celsius: Int32): Unit
    print(celsius)
    print(" C is ")
    print(toFahrenheit(celsius))
    print(" F: ")
    printLn(describe(celsius))
    return nil
end report

function main(): ExitCode
    report(20)
    report(Boiling)
    return ExitSuccess()
end main
```

Give the compiler the two files of the module joined by a comma, **before** the
program which imports it:

    ./austral-c compile Temperature.aui,Temperature.aum Weather.aum \
        --entrypoint=Weather:main --output=weather
    ./weather

Output:

    20 C is 68 F: water
    100 C is 212 F: steam

Things to notice:

* `module Temperature ... end module` wraps each file.
* `constant Boiling: Int32` in the interface has no value. The value is in the
  body.
* Austral wants brackets when you mix operators: `((celsius * 9) / 5) + 32`.
* `import Temperature (...)` names just what you want.

## 3. Public and private

`Freezing` is in the body and not in the interface, so it is **private**. Try to
import it in `Weather.aum`:

    `Freezing` is private and cannot be imported.

This lets you change the inside of a module without breaking the programs which
use it.

The interface is optional. With only `Temperature.aum`, everything in it is
public.

## 4. Private types

Records and unions can be public or private inside as well. Write `type` and the
name in the interface, and other code can hold the value but cannot see into it.

`Tally.aui`:

<!-- file: Tally.aui -->
```ada
module Tally
    -- The name is public. What is inside is not.
    type Counter: Linear

    function start(): Counter

    generic [R: Region]
    function add(counter: &![Counter, R]): Unit

    function finish(counter: Counter): Int32
end module
```

`Tally.aum`:

<!-- file: Tally.aum -->
```ada
module Tally
    record Counter: Linear
        total: Int32
    end Counter

    function start(): Counter
        return Counter(total => 0)
    end start

    generic [R: Region]
    function add(counter: &![Counter, R]): Unit
        counter->total := counter->total + 1
        return nil
    end add

    function finish(counter: Counter): Int32
        let { total: Int32 } := counter
        return total
    end finish
end module
```

`Votes.aum`:

<!-- file: Votes.aum -->
```ada
import Tally (Counter, start, add, finish)

function main(): ExitCode
    var yes: Counter := start()
    add(&!yes)
    add(&!yes)
    add(&!yes)
    printLn(finish(yes))
    return ExitSuccess()
end main
```

    ./austral-c compile Tally.aui,Tally.aum Votes.aum --entrypoint=Votes:main --output=votes
    ./votes

Output:

    3

`Votes.aum` can only do what the three functions allow. It cannot cheat:

| You write in `Votes.aum` | Message |
|---|---|
| `printLn(yes.total)` | ``The fields of `Counter` are not public.`` |
| `Counter(total => 100)` instead of `start()` | `` `Counter` can only be made by the module which defines it.`` |

And because `Counter` is linear, the votes cannot be forgotten: you must call
`finish`.

If you put the whole `record` in the interface instead, its fields are public.

## 5. Common mistakes

**Wrong order.** If the program comes before the module on the command line:

    Unknown module: Temperature (modules must be listed after their imports).

**The two files disagree.** If a function's first line is different in the
interface, for example `degrees` instead of `celsius`:

    `toFahrenheit`: interface and body have different parameters.

Change both together.

## 6. A shorter form

The `module` and `end module` lines may be left out. The name then comes from
the file name, so `Temperature.aui` and `Temperature.aum` are module
`Temperature`.

Next: [Generics and type classes](20-generics.md).
