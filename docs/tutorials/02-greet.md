# Austral "Greet": linear types and capabilities

This follows the Hello World tutorial (`TUTORIAL.md`). You will meet the two
ideas that make Austral different from C, Python and BASIC:

* **Linear types:** some values must be used up exactly once.
* **Capabilities:** code needs to be handed permission before it can do things
  such as reading the keyboard.

We take linear types first, with a small program that uses no libraries. Then
we use them to understand capabilities and the `greet` example.

---

# Part 1: Linear types

## The problem they solve

Many things in a program must be given back when you have finished with them:
memory, open files, network connections, locks. In C you do this by hand:

```c
char *p = malloc(100);
/* ... */
free(p);
```

Three mistakes are easy to make, and a C compiler will usually accept all of
them:

| Mistake | What you wrote | What can happen |
|---|---|---|
| Leak | Forgot `free(p)` | The program holds more and more memory |
| Double free | Called `free(p)` twice | Crash, or a security hole |
| Use after free | Used `p` after `free(p)` | Garbage, crash, or a security hole |

Python and many other languages have a **garbage collector**, which frees
memory for you while the program runs. It does less well with files and
connections: you still have to remember `close()` or `with`.

Austral takes a third path. The **compiler** checks, before the program ever
runs, that each such value is given back once and only once.

## The rule

Every Austral type belongs to one of two groups:

| Group | Meaning | Examples |
|---|---|---|
| `Free` | Copy it, ignore it, use it as often as you like | `Int32`, `Bool`, `Index` |
| `Linear` | Must be used **exactly once** | `ByteString`, `RootCapability` |

Using a linear value up is called **consuming** it. You consume a value by
handing it to someone else (passing it to a function, or returning it) or by
taking it apart. After that, its name is dead.

## An experiment: tickets

Think of a cinema ticket. You may look at it as often as you like, but you can
hand it in only once. Save this as `tickets.aum`:

```ada
module body Tickets is
    record Ticket: Linear is
        number: Int32;
    end;

    generic [R: Region]
    function look(ticket: &[Ticket, R]): Unit is
        print("Looking at ticket ");
        printLn(ticket->number);
        return nil;
    end;

    function redeem(ticket: Ticket): Unit is
        let { number: Int32 } := ticket;
        print("Redeemed ticket ");
        printLn(number);
        return nil;
    end;

    function main(): ExitCode is
        let t: Ticket := Ticket(number => 7);
        look(&t);
        look(&t);
        redeem(t);
        return ExitSuccess();
    end;
end module body.
```

Build and run it:

    ./austral-c compile tickets.aum --entrypoint=Tickets:main --output=tickets
    ./tickets

Output:

    Looking at ticket 7
    Looking at ticket 7
    Redeemed ticket 7

### What the new parts mean

* `record Ticket: Linear is ... end;` defines a new type with one **field**,
  `number`. It is like a `struct` in C. `: Linear` puts it under the
  "exactly once" rule.
* `Ticket(number => 7)` makes a ticket. `=>` says which field gets which value.
* `let { number: Int32 } := ticket;` takes the ticket **apart**. The number
  comes out as an ordinary value and the ticket no longer exists. This is how a
  linear value finally ends its life.
* `look(&t)` **lends** the ticket. This is explained next.

## Borrowing: looking without using up

If every use consumed a value, you could not even read a ticket without losing
it. **Borrowing** solves this. You lend a **reference** to the value, and you
still own the value afterwards.

| You write | Name | The borrower may | Type it receives |
|---|---|---|---|
| `t` | hand over | do anything, and must consume it | `Ticket` |
| `&t` | read borrow | look | `&[Ticket, R]` |
| `&!t` | write borrow | look and change | `&![Ticket, R]` |

A write borrow needs a `var`, not a `let`, because the value may change.

`R` is a **region**: a name for the stretch of time the loan lasts. The
compiler uses it to make sure no reference is kept after the loan is over.
`generic [R: Region]` means "this function works for a loan of any length".
You write it, and the compiler works out what `R` is at each call.

Inside `look`, `ticket->number` reads a field through a reference, much like
`->` in C.

## Break the rule on purpose

Make one change at a time to `main`, compile, then undo it.

| Change | Message |
|---|---|
| Delete `redeem(t);` | `` tickets.aum:24: `t` is not consumed before this return. `` |
| Write `redeem(t);` twice | `` tickets.aum:25: `t` was already consumed. `` |
| Move `look(&t);` below `redeem(t);` | `` tickets.aum:23: Cannot borrow `t`: it was already consumed. `` |
| Replace `redeem(t);` with `if true then redeem(t); end if;` | `` tickets.aum:24: `t` is used inconsistently between branches. `` |
| Replace `redeem(t);` with `for i from 1 to 3 do redeem(t); end for;` | `` tickets.aum:24: `t` is consumed in the loop without being reassigned. `` |

These are the leak, the double free and the use after free, all refused before
the program exists. The last two show that the compiler considers **every
path**. It does not care that `true` is always true. A value must be consumed
in all branches of an `if` or in none of them, and a loop cannot consume
something made outside it, because the loop might run more or less than once.

---

# Part 2: Capabilities

## The problem they solve

In C or Python, any code can do anything your program can do. You install a
library to format dates, and nothing in the language stops it reading your
files or using the network. To know that it does not, you must read all of it.

A **capability** is a value that stands for permission to do something. A
function that needs the keyboard asks for the capability as a parameter. If you
do not pass it one, it has no way to ask for the keyboard. So the first line of
a function tells you what it can touch.

## Why capabilities are linear

Think of a capability as a key. A key is only useful as a control if it cannot
be conjured from nothing, cannot be quietly copied, and can be handed back so
that it stops working. A linear value cannot be copied, and once you give it
away you no longer have it. So Austral needs no special machinery:
capabilities are ordinary linear values.

## The chain of permission

Every capability comes from a more powerful one. At the top is
`RootCapability`, which the system gives to `main`:

```
RootCapability              "may do anything"      given to main
  └─ TerminalCapability     "may use the terminal" made from root
       └─ StandardInput     "may read the keyboard" made from terminal
```

---

# Part 3: The greet program

Now for a program that asks for your name. Save this as `greet.aum`:

```ada
import Standard.IO (
    TerminalCapability,
    acquireTerminal,
    releaseTerminal
);
import Standard.IO.Terminal (
    StandardInput,
    acquireInput,
    releaseInput,
    readLine
);
import Standard.ByteString (
    ByteString,
    destroyByteString,
    getSpan,
    length
);

module body Greet is
    function main(root: RootCapability): ExitCode is
        var myRoot: RootCapability := root;
        var terminal: TerminalCapability := acquireTerminal(&!myRoot);
        var input: StandardInput := acquireInput(&!terminal);

        print("What is your name? ");
        let line: ByteString := readLine(&!input);
        let size: Index := length(&line);

        if size > 0 then
            print("Hello, ");
            print(getSpan(&line, 0, size - 1));
            printLn("!");
        else
            printLn("Hello, stranger!");
        end if;

        destroyByteString(line);
        releaseInput(input);
        releaseTerminal(terminal);
        surrenderRoot(myRoot);
        return ExitSuccess();
    end;
end module body.
```

## Compile it

Unlike Hello World, this needs the standard library, so the library files go on
the command line. A module must be listed **after** the modules it imports.
Typing them once into a shell variable saves effort:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/IO/IO.aui,$S/IO/IO.aum
          $S/IO/Terminal.aui,$S/IO/Terminal.aum"

    ./austral-c compile $LIBS greet.aum --entrypoint=Greet:main --output=greet
    ./greet

A session looks like this:

    What is your name? Barry
    Hello, Barry!

## Line by line

### The imports

`import Module (names);` brings in just the names you list. `length` comes from
`Standard.ByteString`. `print`, `printLn` and `surrenderRoot` are built in, so
they need no import.

### `function main(root: RootCapability): ExitCode is`

By asking for `root`, `main` receives all the authority the program has. It is
linear, so `main` is now obliged to consume it.

### `var myRoot: RootCapability := root;`

This moves the capability from `root` into `myRoot`; `root` is now dead. We do
it because we want to write-borrow it, which needs a `var`.

### The two `acquire` lines

`acquireTerminal(&!myRoot)` borrows the root capability as proof of authority
and returns a narrower one. `acquireInput(&!terminal)` does the same again.
Because these are borrows, we still own `myRoot` and `terminal`.

### Reading and greeting

`readLine(&!input)` borrows the input and returns a `ByteString`: the bytes you
typed, without the Enter. It lives in allocated memory, so it is linear.

`length(&line)` borrows it to count the bytes. `getSpan(&line, 0, size - 1)`
gives a **span**, a view of a run of bytes, which `print` understands.
Positions start at 0, and both ends are included, so five letters are positions
0 to 4.

The `if` matters. An `Index` cannot be negative, so with an empty line
`size - 1` would stop the program with an overflow error.

### Giving everything back

| Line | What it consumes |
|---|---|
| `destroyByteString(line);` | the string, freeing its memory |
| `releaseInput(input);` | permission to read the keyboard |
| `releaseTerminal(terminal);` | permission to use the terminal |
| `surrenderRoot(myRoot);` | all remaining authority |

We release in the reverse order of acquiring, which is a tidy habit. Every
linear value we created appears once in this list.

## Try breaking it

| Change | Message |
|---|---|
| Delete `destroyByteString(line);` | `` greet.aum:40: `line` is not consumed before this return. `` |
| Delete `releaseInput(input);` | `` greet.aum:40: `input` is not consumed before this return. `` |
| Delete `surrenderRoot(myRoot);` | `` greet.aum:40: `myRoot` is not consumed before this return. `` |
| Add a second `releaseTerminal(terminal);` | `` greet.aum:40: `terminal` was already consumed. `` |

## Passing permission to your own function

Add this function inside the module, above `main`:

```ada
    generic [R: Region]
    function askName(input: &![StandardInput, R]): ByteString is
        print("What is your name? ");
        return readLine(input);
    end;
```

Then, in `main`, replace the `print("What is your name? ");` and `readLine`
lines with:

```ada
        let line: ByteString := askName(&!input);
```

The heading of `askName` says what it gets: a loan of the keyboard, and nothing
else. It returns a `ByteString`, so whoever calls it now owns that string and
must destroy it.

---

# What capabilities do not protect

It is worth being exact about the limits:

* `print` and `printLn` are built in and need **no** capability. Any code can
  write to the screen.
* Modules marked `pragma Unsafe_Module;` may call C directly, and C is not
  bound by these rules. `Standard.IO.Terminal` is one: it wraps C's `fgetc` in
  an interface that requires a capability. To trust a program, you still have
  to check its unsafe modules.
* The checks in austral-c have not been proved or audited (see its README). A
  successful compile is not proof that a program is safe.

# Summary

| Idea | In one line |
|---|---|
| Linear value | Must be consumed exactly once |
| Consume | Pass it on, return it, or take it apart |
| Borrow `&x`, `&!x` | Lend it for a while and keep ownership |
| Capability | A linear value that stands for permission |
| `RootCapability` | Where all other capabilities come from |
