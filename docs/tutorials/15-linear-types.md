# Linear types, gently

This tutorial follows [Windows with GTK](14-gui-gtk.md), but you can read it at
any time after [Hello World](01-hello-world.md). [Tutorial 2](02-greet.md) met
linear types quickly. This one takes them one small step at a time, and needs no
libraries.

## 1. A library book

You borrow a book from the library. Sooner or later you must return it, and you
can only return it once. Programs borrow things too: memory, open files, the
keyboard. The usual mistakes are:

* you forget to give it back,
* you give it back twice,
* you give it back and then carry on using it.

Austral has a kind of value which stops all three. A **linear** value must be
**used exactly once**. The compiler checks this before your program can run.

## 2. Your first linear value

We will use a cinema ticket. Save this as `First.aum`:

<!-- file: First.aum -->
```ada
record Ticket: Linear
    seat: Span[Nat8, Static]
end Ticket

-- Handing in a ticket uses it up.
function handIn(ticket: Ticket): Unit
    let { seat: Span[Nat8, Static] } := ticket
    print("Seat taken: ")
    printLn(seat)
    return nil
end handIn

function main(): ExitCode
    let ticket: Ticket := Ticket(seat => "A1")
    handIn(ticket)
    return ExitSuccess()
end main
```

Compile and run it from the `austral-c` directory:

    ./austral-c compile First.aum --entrypoint=First:main --output=first
    ./first

Output:

    Seat taken: A1

Line by line:

* `record Ticket: Linear` describes a new kind of value with one part, its
  `seat`. The word `Linear` puts it under the "exactly once" rule.
* `Ticket(seat => "A1")` makes one. Now `main` is holding it.
* `handIn(ticket)` passes it on. `main` no longer has it.
* `let { seat: Span[Nat8, Static] } := ticket` takes the ticket apart. The
  seat comes out, and the ticket is gone. (`Span[Nat8, Static]` is the type of
  text written in the program.)

Using up a value like this is called **consuming** it.

## 3. Three mistakes

Change `main` in each of these ways, compile, and change it back.

**Forget it.** Delete the line `handIn(ticket)`:

    `ticket` is not consumed before this return.

**Use it twice.** Write `handIn(ticket)` two times:

    `ticket` was already consumed.

**Use it only sometimes.** Replace `handIn(ticket)` with this:

```ada
    if argumentCount() > 1 then
        handIn(ticket)
    end if
```

    `ticket` is used inconsistently between branches.

The compiler does not guess whether the `if` will happen. Every path through the
program must consume the ticket once. This is accepted:

```ada
    if argumentCount() > 1 then
        print("Early. ")
        handIn(ticket)
    else
        handIn(ticket)
    end if
```

When you see one of these messages, take the named value and follow it down the
function, along each path. Somewhere it is used no times, or more than once.

## 4. Looking without using up

You can show your ticket to a friend without handing it in. This is called
**borrowing**.

| You write | It means |
|---|---|
| `ticket` | "take it, it is yours now" |
| `&ticket` | "you may look" |
| `&!ticket` | "you may look and change" |

Save this as `Borrow.aum`:

<!-- file: Borrow.aum -->
```ada
record Ticket: Linear
    seat: Span[Nat8, Static]
end Ticket

-- Handing in a ticket uses it up.
function handIn(ticket: Ticket): Unit
    let { seat: Span[Nat8, Static] } := ticket
    print("Seat taken: ")
    printLn(seat)
    return nil
end handIn

generic [R: Region]
function look(ticket: &[Ticket, R]): Unit
    print("This ticket is for seat ")
    printLn(ticket->seat)
    return nil
end look

generic [R: Region]
function move(ticket: &![Ticket, R], seat: Span[Nat8, Static]): Unit
    ticket->seat := seat
    return nil
end move

function main(): ExitCode
    var ticket: Ticket := Ticket(seat => "A1")
    look(&ticket)
    move(&!ticket, "B7")
    look(&ticket)
    handIn(ticket)
    return ExitSuccess()
end main
```

Output:

    This ticket is for seat A1
    This ticket is for seat B7
    Seat taken: B7

* `var`, not `let`, because the ticket is going to change.
* A function which borrows says so in its type: `&[Ticket, R]` to look,
  `&![Ticket, R]` to change.
* `R` stands for "how long the loan lasts". Write `generic [R: Region]` above
  the function and the compiler works out the rest.
* `ticket->seat` reaches a part of a borrowed value.

A borrower cannot hand in your ticket, because all it has is the loan.

## 5. Handing it on and getting it back

A function can take a value and give one back. Save this as `Upgrade.aum`:

<!-- file: Upgrade.aum -->
```ada
record Ticket: Linear
    seat: Span[Nat8, Static]
end Ticket

-- Handing in a ticket uses it up.
function handIn(ticket: Ticket): Unit
    let { seat: Span[Nat8, Static] } := ticket
    print("Seat taken: ")
    printLn(seat)
    return nil
end handIn

-- Takes the ticket, and gives one back.
function upgrade(ticket: Ticket): Ticket
    let { seat: Span[Nat8, Static] } := ticket
    print("Leaving seat ")
    printLn(seat)
    return Ticket(seat => "Front row")
end upgrade

function main(): ExitCode
    var ticket: Ticket := Ticket(seat => "A1")
    ticket := upgrade(ticket)
    handIn(ticket)
    return ExitSuccess()
end main
```

Output:

    Leaving seat A1
    Seat taken: Front row

After `upgrade(ticket)` the old ticket has been consumed, so `ticket` is free to
hold the new one.

Two more mistakes are refused here:

| You write | Message |
|---|---|
| `upgrade(ticket)` on its own line, ignoring what comes back | `Cannot discard a value of the linear type Ticket.` |
| `ticket := Ticket(seat => "A2")` while `ticket` still holds one | ``Assigning to `ticket` would forget its linear value.`` |

## 6. Free and linear

Most values are **free**: numbers, `Bool`, text written in the program. Copy
them and ignore them as you like.

A box which holds a linear thing must itself be linear, or you could lose the
thing by losing the box. Try to declare `record Wallet: Free` with a `Ticket`
inside:

    `Wallet` is declared Free but field `ticket` is Linear.

## 7. Where you will meet this

Many things in the standard library are linear. Each has its own way of being
used up:

| Value | Used up by |
|---|---|
| `ByteString`, some text | `destroyByteString` |
| `OutputFile`, a file being written | `closeOutput` |
| `Buffer`, a growable list | `destroyFree` |
| `Answer`, from gtkdialog | `destroyAnswer` |

So if the compiler says something "is not consumed", look for the matching
function. It is your reminder to close the file or free the memory.

## 8. What linear types do not do

They do not check that your program does the right thing, only that each linear
value is used once. A program can still print the wrong seat.

Next: [Capabilities](16-capabilities.md).
