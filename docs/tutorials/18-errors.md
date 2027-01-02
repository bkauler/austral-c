# Handling errors

This tutorial follows [Your own types](17-records-unions.md). It uses linear
types, so read [Linear types, gently](15-linear-types.md) first. It needs no
libraries.

## 1. No exceptions

Python and many other languages have **exceptions**: something goes wrong, and
the program jumps out of the function to a handler somewhere else.

Austral has none, and linear types are one reason. A linear value must be used
exactly once. If any line could jump away, the lines which were going to use up
your ticket, or close your file, might never run.

So in Austral you can see every way out of a function. There are two kinds of
trouble, and each has its own answer:

| Kind | Examples | What to do |
|---|---|---|
| Something which can happen to a correct program | no such seat, file not found | return it: `Option` or `Either` |
| A mistake in the program itself | negative number of children, overflow | stop the program |

## 2. The rule to remember

**Every path through a function must use up every linear value it holds.** An
error is just another path.

## 3. Check first, or use if and else

Here a ticket must be handed in whether or not the visitor is old enough. Save
this as `Early.aum`:

<!-- file: Early.aum -->
```ada
record Ticket: Linear
    seat: Int32
end Ticket

function handIn(ticket: Ticket): Unit
    let { seat: Int32 } := ticket
    print("Handed in ticket for seat ")
    printLn(seat)
    return nil
end handIn

function enter(age: Int32): Unit
    let ticket: Ticket := Ticket(seat => 12)
    if age < 15 then
        printLn("Too young for this film.")
        handIn(ticket)
    else
        printLn("Enjoy the film.")
        handIn(ticket)
    end if
    return nil
end enter

function main(): ExitCode
    enter(10)
    enter(30)
    return ExitSuccess()
end main
```

    ./austral-c compile Early.aum --entrypoint=Early:main --output=early
    ./early

Output:

    Too young for this film.
    Handed in ticket for seat 12
    Enjoy the film.
    Handed in ticket for seat 12

Both branches hand in the ticket. Delete the first `handIn(ticket)`:

    `ticket` is used inconsistently between branches.

In other languages you might write `return nil` inside the first branch and
leave out the `else`. austral-c refuses that while a linear value is still in
use:

```ada
    if age < 15 then
        handIn(ticket)
        return nil
    end if
    handIn(ticket)
```

It gives the same message.

So either use `else`, or do your checks **before** you create the linear value.
A `return` at that point is no trouble, because there is nothing to use up yet.

## 4. Returning the problem

This is the most common shape. The function returns `Either`: a reason in
`Left`, or the thing you asked for in `Right`. Save this as `Buy.aum`:

<!-- file: Buy.aum -->
```ada
record Ticket: Linear
    seat: Int32
end Ticket

function handIn(ticket: Ticket): Unit
    let { seat: Int32 } := ticket
    print("Handed in ticket for seat ")
    printLn(seat)
    return nil
end handIn

function buy(seat: Int32): Either[Span[Nat8, Static], Ticket]
    if seat > 100 then
        return Left(left => "No such seat.")
    end if
    return Right(right => Ticket(seat => seat))
end buy

function attempt(seat: Int32): Unit
    case buy(seat) of
        when Left(left as why: Span[Nat8, Static]) do
            printLn(why)
        when Right(right as ticket: Ticket) do
            handIn(ticket)
    end case
    return nil
end attempt

function main(): ExitCode
    attempt(7)
    attempt(700)
    return ExitSuccess()
end main
```

    ./austral-c compile Buy.aum --entrypoint=Buy:main --output=buy
    ./buy

Output:

    Handed in ticket for seat 7
    No such seat.

When `buy` fails, no ticket is made, so the `Left` branch has nothing to use up.
The `Right` branch holds a ticket, and must use it.

The whole `Either` is linear, because it might hold a ticket. You cannot ignore
it. Writing `buy(7)` on a line by itself gives:

    Cannot discard a value of the linear type Either[Span[Nat8, Static], Ticket].

So you cannot forget to look for the error.

## 5. Two things, and the second one fails

You have one ticket, and the second cannot be had. The first is still yours, and
you must deal with it. Save this as `Pair.aum`:

<!-- file: Pair.aum -->
```ada
record Ticket: Linear
    seat: Int32
end Ticket

function handIn(ticket: Ticket): Unit
    let { seat: Int32 } := ticket
    print("Handed in ticket for seat ")
    printLn(seat)
    return nil
end handIn

function buy(seat: Int32): Either[Span[Nat8, Static], Ticket]
    if seat > 100 then
        return Left(left => "No such seat.")
    end if
    return Right(right => Ticket(seat => seat))
end buy

-- Two seats together, or none at all.
function buyPair(first: Int32): Unit
    case buy(first) of
        when Left(left as why: Span[Nat8, Static]) do
            printLn(why)
        when Right(right as one: Ticket) do
            case buy(first + 1) of
                when Left(left as why: Span[Nat8, Static]) do
                    printLn(why)
                    printLn("So the first seat goes back.")
                    handIn(one)
                when Right(right as two: Ticket) do
                    handIn(one)
                    handIn(two)
            end case
    end case
    return nil
end buyPair

function main(): ExitCode
    buyPair(7)
    buyPair(100)
    return ExitSuccess()
end main
```

    ./austral-c compile Pair.aum --entrypoint=Pair:main --output=pair
    ./pair

Output:

    Handed in ticket for seat 7
    Handed in ticket for seat 8
    No such seat.
    So the first seat goes back.
    Handed in ticket for seat 100

The nesting follows what you own: inside the first `Right` you hold `one`, so
every branch below it must use `one` up.

## 6. Giving it back

Sometimes a function is handed a linear value and cannot do its job. It must not
just lose the value. It can return it to the caller. Save this as `Back.aum`:

<!-- file: Back.aum -->
```ada
record Ticket: Linear
    seat: Int32
end Ticket

function handIn(ticket: Ticket): Unit
    let { seat: Int32 } := ticket
    print("Handed in ticket for seat ")
    printLn(seat)
    return nil
end handIn

-- Only a front row ticket can be upgraded. If it cannot, the caller gets the
-- old ticket back in Left.
function upgrade(ticket: Ticket): Either[Ticket, Ticket]
    let { seat: Int32 } := ticket
    if seat > 10 then
        return Left(left => Ticket(seat => seat))
    end if
    return Right(right => Ticket(seat => 1))
end upgrade

function attempt(seat: Int32): Unit
    case upgrade(Ticket(seat => seat)) of
        when Left(left as old: Ticket) do
            printLn("No upgrade.")
            handIn(old)
        when Right(right as new: Ticket) do
            printLn("Upgraded!")
            handIn(new)
    end case
    return nil
end attempt

function main(): ExitCode
    attempt(5)
    attempt(50)
    return ExitSuccess()
end main
```

    ./austral-c compile Back.aum --entrypoint=Back:main --output=back
    ./back

Output:

    Upgraded!
    Handed in ticket for seat 1
    No upgrade.
    Handed in ticket for seat 50

If a function only needs to *look* at a value, or change it, lend it instead
(`&` or `&!`). Then you keep it, whatever happens, and none of this is needed.

## 7. Stopping the program

Some things should never happen. If they do, the program is wrong, and carrying
on could do harm. `abort` prints a message and stops at once. Save this as
`Stop.aum`:

<!-- file: Stop.aum -->
```ada
function share(sweets: Int32, children: Int32): Int32
    if children < 0 then
        abort("A number of children cannot be negative.")
    end if
    if children = 0 then
        return 0
    end if
    return sweets / children
end share

function main(): ExitCode
    printLn(share(12, 4))
    printLn(share(12, -1))
    printLn("This line is never reached.")
    return ExitSuccess()
end main
```

    ./austral-c compile Stop.aum --entrypoint=Stop:main --output=stop
    ./stop

Output:

    3
    A number of children cannot be negative.

Nothing else runs after `abort`, so a branch which ends in it does not have to
use up linear values. Anything not yet closed or saved may be lost. If you send
the output to a file or pipe, what was printed just before may be lost too.

## 8. Overflow

An `Int32` holds numbers up to about two thousand million. Going past that is a
mistake, and `+`, `-` and `*` stop the program when it happens. If you really
want the number to wrap around, as it does in C, say so with `modularAdd`. Save
this as `Over.aum`:

<!-- file: Over.aum -->
```ada
function main(): ExitCode
    var big: Int32 := 2000000000
    printLn(modularAdd(big, big))
    printLn(big + big)
    return ExitSuccess()
end main
```

    ./austral-c compile Over.aum --entrypoint=Over:main --output=over
    ./over

Output:

    -294967296
    Overflow in trappingAdd (Int32)

Dividing by zero, and reading past the end of a span, also stop the program.

## 9. Which to choose

* Could this happen although your code is right? Return `Either`, or `Option` if
  there is nothing useful to say about why.
* Can it only happen because of a bug? `abort`.
* In doubt, return it. The caller can still choose to stop.

Some functions in the standard library return `Bool`, such as `closeOutput`.
Check it: a full disk may only be noticed when the file is closed.
