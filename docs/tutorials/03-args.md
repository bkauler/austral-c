# Austral and the command line

This is the third tutorial, after [Hello World](TUTORIAL.md) and
[Greet](TUTORIAL-greet.md). You will write programs that read what was typed
after their name, such as:

    ./hail --times 3 Barry

## 1. The two functions

| C | Austral | Gives you |
|---|---|---|
| `argc` | `argumentCount()` | How many arguments there are |
| `argv[i]` | `nthArgument(i)` | Argument number `i`, counting from 0 |

Both are built into the compiler, like `printLn`. There is nothing to import,
no library files to list, and no capability is needed. `main` takes no
parameters.

## 2. List the arguments

Save this as `args.aum`:

```ada
module body Args is
    function main(): ExitCode is
        let count: Index := argumentCount();
        for i from 0 to count - 1 do
            print(i);
            print(": ");
            printLn(nthArgument(i));
        end for;
        return ExitSuccess();
    end;
end module body.
```

Compile and run:

    ./austral-c compile args.aum --entrypoint=Args:main --output=args
    ./args one "two words" -v

Output:

    0: ./args
    1: one
    2: two words
    3: -v

As in C, argument 0 is the name of the program, so the first one the user typed
is number 1. The shell splits the line into arguments before your program
starts, which is why the quotes keep `two words` together.

* `Index` is the type for counts and positions. It cannot be negative.
* `for i from 0 to count - 1` includes both ends.

Asking for an argument that does not exist, such as `nthArgument(10)` here,
stops the program:

    Command line argument access out of bounds.

C would carry on with whatever happened to be in memory. In Austral, check
`argumentCount()` first.

## 3. What is a span?

`nthArgument` returns a `Span[Nat8, Static]`. Taking that apart:

| Part | Meaning |
|---|---|
| `Span` | A view of a run of items in memory: where it starts and how many |
| `Nat8` | Each item is a byte, a whole number from 0 to 255 |
| `Static` | The bytes stay put for as long as the program runs |

A string in double quotes, such as `"--help"`, has this same type.

| You write | You get |
|---|---|
| `spanLength(s)` | The number of bytes |
| `s[i]` | The byte at position `i`, counting from 0 |

A span is `Free`, not `Linear`: it does not own the bytes, so you have nothing
to give back.

## 4. Comparing text

You cannot compare two spans with `=`, and there is no built-in equivalent of
C's `strcmp`. So we write one:

```ada
    generic [R: Region]
    function same(a: Span[Nat8, R], b: Span[Nat8, Static]): Bool is
        if spanLength(a) /= spanLength(b) then
            return false;
        end if;
        var i: Index := 0;
        while i < spanLength(a) do
            if a[i] /= b[i] then
                return false;
            end if;
            i := i + 1;
        end while;
        return true;
    end;
```

It says: texts of different lengths are different. Otherwise, walk along both,
and stop at the first byte that differs.

* `/=` means "not equal" (`!=` in C).
* `generic [R: Region]` lets `a` be a span from anywhere, including part of a
  `ByteString` as in the Greet tutorial.

## 5. Turning text into a number

`--times 3` gives you the *text* `3`, not the number. C has `atoi` for this.
Here is our own:

```ada
    function parseNumber(s: Span[Nat8, Static]): Option[Index] is
        if spanLength(s) = 0 then
            return None();
        end if;
        var total: Index := 0;
        var i: Index := 0;
        while i < spanLength(s) do
            let byte: Nat8 := s[i];
            if (byte < '0') or (byte > '9') then
                return None();
            end if;
            case toIndex(byte - '0') of
                when Some(value as digit: Index) do
                    total := (total * 10) + digit;
                when None do
                    return None();
            end case;
            i := i + 1;
        end while;
        return Some(value => total);
    end;
```

### `Option`: an answer that might not exist

The text might be `banana`. `atoi` returns 0 then, so you cannot tell it from a
real `0`. Our function returns an `Option[Index]`, which is one of two things:

| Value | Meaning |
|---|---|
| `Some(value => n)` | It worked, and here is the number |
| `None()` | There is no number |

To get the number out you use `case`, and the compiler insists that you handle
both possibilities. You cannot forget the failure.

### The arithmetic

`'0'` in single quotes is the byte value of the character `0`. The digits are
numbered in order, so `'7' - '0'` is 7. `toIndex` converts that `Nat8` to an
`Index`; conversions return an `Option` too, hence the inner `case`.

Austral does not mix number types or guess an order of operations for you,
which is why there are brackets in `(total * 10) + digit`.

A huge number such as `99999999999999999999` does not wrap round to a wrong
value: the program stops with an overflow error.

## 6. Put it together

This program accepts `--help`, `--times N` and a name. Save it as `hail.aum`.

```ada
module body Hail is
    generic [R: Region]
    function same(a: Span[Nat8, R], b: Span[Nat8, Static]): Bool is
        if spanLength(a) /= spanLength(b) then
            return false;
        end if;
        var i: Index := 0;
        while i < spanLength(a) do
            if a[i] /= b[i] then
                return false;
            end if;
            i := i + 1;
        end while;
        return true;
    end;

    function parseNumber(s: Span[Nat8, Static]): Option[Index] is
        if spanLength(s) = 0 then
            return None();
        end if;
        var total: Index := 0;
        var i: Index := 0;
        while i < spanLength(s) do
            let byte: Nat8 := s[i];
            if (byte < '0') or (byte > '9') then
                return None();
            end if;
            case toIndex(byte - '0') of
                when Some(value as digit: Index) do
                    total := (total * 10) + digit;
                when None do
                    return None();
            end case;
            i := i + 1;
        end while;
        return Some(value => total);
    end;

    function usage(): Unit is
        printLn("usage: hail [--help] [--times N] [NAME]");
        return nil;
    end;

    function main(): ExitCode is
        var times: Index := 1;
        var name: Span[Nat8, Static] := "world";
        var i: Index := 1;

        while i < argumentCount() do
            let arg: Span[Nat8, Static] := nthArgument(i);
            if same(arg, "--help") then
                usage();
                return ExitSuccess();
            else if same(arg, "--times") then
                i := i + 1;
                if i = argumentCount() then
                    usage();
                    return ExitFailure();
                end if;
                case parseNumber(nthArgument(i)) of
                    when Some(value as n: Index) do
                        times := n;
                    when None do
                        usage();
                        return ExitFailure();
                end case;
            else
                name := arg;
            end if;
            i := i + 1;
        end while;

        var done: Index := 0;
        while done < times do
            print("Hello, ");
            print(name);
            printLn("!");
            done := done + 1;
        end while;

        return ExitSuccess();
    end;
end module body.
```

Compile it:

    ./austral-c compile hail.aum --entrypoint=Hail:main --output=hail

Try it:

| Command | Output |
|---|---|
| `./hail` | `Hello, world!` |
| `./hail Barry` | `Hello, Barry!` |
| `./hail --times 2 Barry` | `Hello, Barry!` twice |
| `./hail --times banana` | The usage line, exit status 1 |
| `./hail --times` | The usage line, exit status 1 |

### How `main` works

* The settings start with **default values**, which the arguments may replace.
* We use `while`, not `for`, because `--times` uses up two arguments, so we
  sometimes need to move `i` on an extra step.
* We check that something follows `--times` before asking for it.
* `else if` continues the same `if`, so there is only one `end if;` for the
  chain. It is like `elif` in Python.
* We count `done < times` rather than `for n from 1 to times`, so that
  `--times 0` simply prints nothing.

## 7. Try it yourself

1. Accept `-h` as well as `--help`. (Join two tests with `or`.)
2. Add `--shout`, which ends the greeting with `!!!`. Use a `var` of type
   `Bool`.
3. Make the program refuse an unknown option, meaning any argument that starts
   with `-`. Remember to check the length before looking at `arg[0]`.
