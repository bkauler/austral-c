# Your own types: records, unions and case

This tutorial follows [Capabilities](16-capabilities.md). It needs no
libraries, and you only need [Hello World](01-hello-world.md) to start.

## 1. The ideas

| You want | Use | Think of |
|---|---|---|
| several values kept together | `record` | a form with several boxes |
| one of several possibilities | `union` | a multiple-choice answer |
| to find out which one you have | `case` | "if it is this one, then..." |

## 2. Records

A point on a screen has two numbers which belong together. Save this as
`Point.aum`:

<!-- file: Point.aum -->
```ada
record Point: Free
    x: Int32
    y: Int32
end Point

function moveRight(point: Point, steps: Int32): Point
    return Point(x => point.x + steps, y => point.y)
end moveRight

function main(): ExitCode
    let start: Point := Point(x => 2, y => 5)
    var now: Point := moveRight(start, 10)
    now.y := 0
    print("start: ")
    print(start.x)
    print(", ")
    printLn(start.y)
    print("now: ")
    print(now.x)
    print(", ")
    printLn(now.y)
    return ExitSuccess()
end main
```

Run it from the `austral-c` directory:

    ./austral-c compile Point.aum --entrypoint=Point:main --output=point
    ./point

Output:

    start: 2, 5
    now: 12, 0

* `record Point: Free` declares the type. Each line inside is a **field**, with a
  name and a type. `Free` means it can be copied and ignored like a number.
* `Point(x => 2, y => 5)` makes one. Every field must be given.
* `point.x` reads a field.
* `now.y := 0` changes a field. This needs `var`.
* `moveRight` was given a copy, so `start` is unchanged.

## 3. Unions

A shape is a square, **or** a rectangle, **or** nothing at all. Each choice is
called a **case**, and each can carry its own fields. Save this as `Shape.aum`:

<!-- file: Shape.aum -->
```ada
union Shape: Free
    case Square
        side: Int32
    case Rectangle
        width: Int32
        height: Int32
    case Nothing
end Shape

function area(shape: Shape): Int32
    case shape of
        when Square(side: Int32) do
            return side * side
        when Rectangle(width: Int32, height: Int32) do
            return width * height
        when Nothing do
            return 0
    end case
end area

function main(): ExitCode
    printLn(area(Square(side => 3)))
    printLn(area(Rectangle(width => 4, height => 5)))
    printLn(area(Nothing()))
    return ExitSuccess()
end main
```

    ./austral-c compile Shape.aum --entrypoint=Shape:main --output=shape
    ./shape

Output:

    9
    20
    0

* `Square(side => 3)` makes a `Shape`. A case with no fields still needs
  brackets: `Nothing()`.
* `case shape of` looks at which one it is. Each `when` names a case and its
  fields, with their types.
* The fields of a case can only be reached inside its `when`. So you cannot ask
  a square for its height by mistake.

The compiler insists that every case has a `when`. Delete the two lines for
`Nothing`:

    `case` is not exhaustive.

This is a great help later. Add a new shape to the union, and the compiler shows
you each `case` which must now deal with it.

## 4. Maybe there is no answer: Option

What is 20 divided by 0? There is no answer. Austral has a ready-made union for
this, `Option`, with two cases: `Some`, carrying a value, and `None`, carrying
nothing. Save this as `Divide.aum`:

<!-- file: Divide.aum -->
```ada
function divide(top: Int32, bottom: Int32): Option[Int32]
    if bottom = 0 then
        return None()
    end if
    return Some(value => top / bottom)
end divide

function show(answer: Option[Int32]): Unit
    case answer of
        when Some(value: Int32) do
            printLn(value)
        when None do
            printLn("You cannot divide by zero.")
    end case
    return nil
end show

function main(): ExitCode
    show(divide(20, 4))
    show(divide(20, 0))
    return ExitSuccess()
end main
```

    ./austral-c compile Divide.aum --entrypoint=Divide:main --output=divide
    ./divide

Output:

    5
    You cannot divide by zero.

`Option[Int32]` means "perhaps an `Int32`". You cannot use it as a number by
accident: writing `divide(20, 4) + 1` gives

    Arithmetic needs numbers, not Option[Int32].

You have to use `case`, and so you have to say what happens when there is
nothing.

## 5. Why not: Either

`None` does not say what went wrong. `Either` has two cases, `Left` and `Right`,
which both carry a value. By custom `Left` is the problem and `Right` is the
good answer. Save this as `Seat.aum`:

<!-- file: Seat.aum -->
```ada
union Booking: Free
    case Seat
        number: Int32
    case Refused
        reason: Span[Nat8, Static]
end Booking

function book(wanted: Int32): Either[Span[Nat8, Static], Int32]
    if wanted > 100 then
        return Left(left => "No such seat.")
    end if
    return Right(right => wanted)
end book

function main(): ExitCode
    case book(7) of
        when Left(left as why: Span[Nat8, Static]) do
            printLn(why)
        when Right(right as seat: Int32) do
            printLn(seat)
    end case
    case book(700) of
        when Left(left as why: Span[Nat8, Static]) do
            printLn(why)
        when Right(right as seat: Int32) do
            printLn(seat)
    end case
    return ExitSuccess()
end main
```

    ./austral-c compile Seat.aum --entrypoint=Seat:main --output=seat
    ./seat

Output:

    7
    No such seat.

`Left(left as why: ...)` takes the field called `left` and gives it the name
`why`. Use `as` whenever a clearer name helps, or when the field's name is
already taken.

## 6. Try breaking it

Make one change to `Point.aum` at a time.

| Change | Message |
|---|---|
| Write `now.z := 0` | `` `Point` has no field named `z`. `` |
| Make a `Point` with only `x => 1` | `` `Point` expects 2 arguments, got 1. `` |
| Write `let now` instead of `var now` | ``Cannot borrow the immutable variable `now` mutably.`` |

The last message means "you are trying to change something declared with `let`".

## 7. Records and unions which are linear

The examples here are `Free`. If a record or a union holds a linear value, it
must be `Linear` too, and then it must be used exactly once. See
[Linear types, gently](15-linear-types.md).

Next: [Handling errors](18-errors.md).
