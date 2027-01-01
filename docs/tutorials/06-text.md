# Working with text

This tutorial follows [Working with files](05-files.md). It uses the standard
library module `Standard.Text` to compare, search, match, split and change text, and
to turn text into numbers.

## 1. The ideas

| In bash | In `Standard.Text` |
|---|---|
| `[ "$a" = "$b" ]` | `equal` |
| `[[ $a < $b ]]` | `compare` |
| `[[ $a == pre* ]]`, `*suf` | `startsWith`, `endsWith` |
| `[[ $a == *word* ]]` | `contains`, `find`, `findFrom` |
| `[[ $a == *.txt ]]` | `matches` |
| `cut -d, -f2` | `field`, `fieldCount` |
| `${a:1:3}` | `slice` |
| `${a//old/new}` | `replace` |
| `$(( a + 1 ))` | `parseInt`, `formatInt` |

Two rules cover everything here.

**What you can pass in.** A function that reads text takes a *span*: a view of
some bytes. A literal such as `"abc"` is already a span. For a `ByteString`
called `s`, write `asSpan(&s)`.

**What you get back.** A function that makes new text (`slice`, `trim`,
`field`, `replace`, `formatInt`) returns a new `ByteString`. It is linear, so
you must call `destroyByteString` on it, exactly once.

Positions count bytes from zero. A letter such as `é` takes two bytes in UTF-8.

## 2. How to build the examples

In the `austral-c` directory, set this once in your terminal:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/Text.aui,$S/Text.aum"

Then, for a program saved as `Compare.aum`:

    ./austral-c compile $LIBS Compare.aum --entrypoint=Compare:main --output=compare
    ./compare

## 3. Compare

Save as `Compare.aum`.

<!-- file: Compare.aum -->
```ada
import Standard.Text (equal, compare, startsWith, endsWith)

function main(): ExitCode
    let name: Span[Nat8, Static] := "report.txt"

    if equal(name, "report.txt") then
        printLn("same name")
    end if
    if startsWith(name, "rep") then
        printLn("starts with rep")
    end if
    if endsWith(name, ".txt") then
        printLn("is a text file")
    end if

    -- -1 means the first sorts before the second, 0 same, 1 after.
    if compare("apple", "banana") = -1 then
        printLn("apple comes before banana")
    end if
    if compare("Zebra", "apple") = -1 then
        printLn("Zebra comes before apple")
    end if
    return ExitSuccess()
end main
```

Output:

    same name
    starts with rep
    is a text file
    apple comes before banana
    Zebra comes before apple

`compare` goes by byte value, so all capital letters sort before all small
ones.

## 4. Find

`find` returns an `Option`: `Some` with the position, or `None`. `findFrom`
starts looking at a given position, which lets a loop visit every match.
Save as `Find.aum`.

<!-- file: Find.aum -->
```ada
import Standard.Text (contains, findFrom)

function main(): ExitCode
    let line: Span[Nat8, Static] := "one fish, two fish, red fish"

    if contains(line, "red") then
        printLn("there is something red")
    end if

    var start: Index := 0
    var searching: Bool := true
    while searching do
        case findFrom(line, "fish", start) of
            when Some(value as position: Index) do
                print("fish at ")
                print(position)
                printLn("")
                start := position + 1
            when None do
                searching := false
        end case
    end while
    return ExitSuccess()
end main
```

Output:

    there is something red
    fish at 4
    fish at 14
    fish at 24

## 5. Patterns

`matches(text, pattern)` is true if the **whole** text fits a glob pattern, as
used for file names in the shell.

| Pattern | Matches |
|---|---|
| `*` | any run of bytes, including none |
| `?` | exactly one byte |
| `[abc]`, `[a-z]` | one byte from the set or range |
| `[!0-9]` | one byte not in the set |
| `\*` | a real `*` |

This program shows which of its arguments are C source or header files.
Save as `Glob.aum`.

<!-- file: Glob.aum -->
```ada
import Standard.Text (matches)

function main(): ExitCode
    var i: Index := 1
    while i < argumentCount() do
        let name: Span[Nat8, Static] := nthArgument(i)
        if matches(name, "*.[ch]") then
            printLn(name)
        end if
        i := i + 1
    end while
    return ExitSuccess()
end main
```

`./glob main.c notes.txt gen.h c.py` prints:

    main.c
    gen.h

The shell expands `*` before your program sees it, so put quotes around a
pattern that you type as an argument.

Unlike file name expansion in the shell, `matches` treats `/` and a leading `.`
like any other byte, and it does not look for files. To write a `\` in a
string literal, type it twice: the pattern `\*` is written `"\\*"`.

## 6. Split

`field(text, separator, n)` copies field number `n`, counting from zero, or
returns `None` if there is no such field. `fieldCount` says how many there
are. Two separators together make an empty field. Save as `Split.aum`.

<!-- file: Split.aum -->
```ada
import Standard.ByteString (ByteString, destroyByteString, asSpan)
import Standard.Text (field, fieldCount, trim)

function main(): ExitCode
    let line: Span[Nat8, Static] := "apple, banana ,,cherry"
    let count: Index := fieldCount(line, ",")

    var i: Index := 0
    while i < count do
        case field(line, ",", i) of
            when Some(value as raw: ByteString) do
                let tidy: ByteString := trim(asSpan(&raw))
                print("[")
                print(asSpan(&tidy))
                printLn("]")
                destroyByteString(tidy)
                destroyByteString(raw)
            when None do
                printLn("no such field")
        end case
        i := i + 1
    end while
    return ExitSuccess()
end main
```

Output:

    [apple]
    [banana]
    []
    [cherry]

`field` keeps the spaces. `trim` makes a copy without the spaces, tabs and line
endings at either end. That is a second `ByteString`, so there are two to
destroy.

## 7. Slice and replace

`slice(text, start, stop)` copies from `start` up to, but **not including**,
`stop`. It stops the program if either is past the end. `replace` changes every
occurrence. Save as `Change.aum`.

<!-- file: Change.aum -->
```ada
import Standard.ByteString (ByteString, destroyByteString, asSpan)
import Standard.Text (slice, replace, find)

-- Print a new string, then destroy it.
function show(text: ByteString): Unit
    printLn(asSpan(&text))
    destroyByteString(text)
    return nil
end show

function main(): ExitCode
    let text: Span[Nat8, Static] := "colour=blue"

    show(slice(text, 0, 6))
    show(replace(text, "blue", "dark green"))
    show(replace(text, "o", ""))

    -- Everything after the "=".
    case find(text, "=") of
        when Some(value as position: Index) do
            show(slice(text, position + 1, spanLength(text)))
        when None do
            printLn("there is no =")
    end case
    return ExitSuccess()
end main
```

Output:

    colour
    colour=dark green
    clur=blue
    blue

Passing a `ByteString` to `show` hands it over, so `main` has nothing left to
destroy.

## 8. Numbers

`parseInt` returns `None` unless the whole text is a number that fits in an
`Int64`. `formatInt` goes the other way. This program adds up its arguments.
Save as `Sum.aum`.

<!-- file: Sum.aum -->
```ada
import Standard.ByteString (ByteString, destroyByteString, asSpan)
import Standard.Text (parseInt, formatInt)

function main(): ExitCode
    var total: Int64 := 0
    var i: Index := 1
    while i < argumentCount() do
        case parseInt(nthArgument(i)) of
            when Some(value as number: Int64) do
                total := total + number
            when None do
                print("not a number: ")
                printLn(nthArgument(i))
                return ExitFailure()
        end case
        i := i + 1
    end while

    let result: ByteString := formatInt(total)
    print("total: ")
    printLn(asSpan(&result))
    destroyByteString(result)
    return ExitSuccess()
end main
```

`./sum 10 20 -3` prints:

    total: 27

and `./sum 10 ten` prints:

    not a number: ten

Spaces are not allowed, so `" 5"` is not a number. Use `trim` first if the text
came from a person or a file.

## 9. Putting it together: a shopping bill

Each line of `prices.csv` is an item, a quantity and a price in cents. Make the
file:

    printf 'apple,3,50\nbread,1,420\ncoffee,two,900\nmilk,2,180\n' > prices.csv

This program needs the file module too, so use this `LIBS`:

    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/Text.aui,$S/Text.aum
          $S/IO/IO.aui,$S/IO/IO.aum
          $S/IO/File.aui,$S/IO/File.aum"

Save as `Bill.aum`.

<!-- file: Bill.aum -->
```ada
import Standard.IO.File (
    FilesystemCapability,
    InputFile,
    acquireFilesystem,
    releaseFilesystem,
    openRead,
    closeInput,
    readLine
)
import Standard.ByteString (ByteString, destroyByteString, asSpan)
import Standard.Text (field, trim, parseInt)

-- Field `n` of a line, as a number.
generic [R: Region]
function numberField(line: Span[Nat8, R], n: Index): Option[Int64]
    case field(line, ",", n) of
        when Some(value as raw: ByteString) do
            let tidy: ByteString := trim(asSpan(&raw))
            let number: Option[Int64] := parseInt(asSpan(&tidy))
            destroyByteString(tidy)
            destroyByteString(raw)
            return number
        when None do
            return None()
    end case
end numberField

-- The quantity times the price, or 0 for a line that cannot be read.
generic [R: Region]
function cost(line: Span[Nat8, R]): Int64
    case numberField(line, 1) of
        when Some(value as quantity: Int64) do
            case numberField(line, 2) of
                when Some(value as price: Int64) do
                    return quantity * price
                when None do
                    skip
            end case
        when None do
            skip
    end case
    print("skipped: ")
    printLn(line)
    return 0
end cost

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var fs: FilesystemCapability := acquireFilesystem(&!myRoot)
    var ok: Bool := false

    case openRead(&!fs, "prices.csv") of
        when Some(value as opened: InputFile) do
            var file: InputFile := opened
            var total: Int64 := 0
            var reading: Bool := true
            while reading do
                case readLine(&!file) of
                    when Some(value as line: ByteString) do
                        total := total + cost(asSpan(&line))
                        destroyByteString(line)
                    when None do
                        reading := false
                end case
            end while
            ok := closeInput(file)
            print("total cents: ")
            print(total)
            printLn("")
        when None do
            printLn("cannot open prices.csv")
    end case

    releaseFilesystem(fs)
    surrenderRoot(myRoot)
    if ok then
        return ExitSuccess()
    else
        return ExitFailure()
    end if
end main
```

Output:

    skipped: coffee,two,900
    total cents: 930

## 10. Try breaking it

* In `Split.aum`, delete `destroyByteString(tidy)`. The program will not
  compile.
* In `Change.aum`, change `slice(text, 0, 6)` to `slice(text, 0, 60)`. It
  compiles, then stops with a message when run.

## 11. What the module cannot do yet

There are no regular expressions, no changing between capital and small
letters, and no numbers with a decimal point. Text is treated as bytes, not as
Unicode characters.
