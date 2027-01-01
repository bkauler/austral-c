# Regular expressions

This tutorial follows [Lookup tables](07-tables.md). It uses the standard
library module `Standard.Regex`. It is written entirely in Austral, and its
pattern syntax follows [tiny-regex-c](https://github.com/kokke/tiny-regex-c).

## 1. The ideas

A glob (see [Working with text](06-text.md)) is enough for file names. A
regular expression can say more, such as "one or more digits".

| Pattern | Matches |
|---|---|
| `.` | any byte |
| `[abc]`, `[a-z]` | one byte from the set or range |
| `[^abc]` | one byte not in the set |
| `\d`, `\w`, `\s` | a digit; a letter, digit or `_`; a blank |
| `\D`, `\W`, `\S` | the opposites |
| `x?`, `x*`, `x+` | zero or one, zero or more, one or more of `x` |
| `^`, `$` | the start and end of the text |
| `\.` | a real `.`, and the same for other punctuation |

Three things to know:

* **A pattern is compiled first.** `compileRegex` returns `None` if the pattern
  is not valid.
* **A compiled pattern is linear.** Destroy it with `destroyRegex`. You can use
  it as often as you like before that.
* **In a string literal, type each `\` twice.** The pattern `\d+` is written
  `"\\d+"`.

Unlike a glob, a pattern may match **any part** of the text. Use `^` and `$`,
or `fullMatch`, when it must be the whole of it.

## 2. How to build the examples

In the `austral-c` directory:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/Text.aui,$S/Text.aum
          $S/Regex.aui,$S/Regex.aum"

Then, for a program saved as `Check.aum`:

    ./austral-c compile $LIBS Check.aum --entrypoint=Check:main --output=check
    ./check

## 3. Is it a match?

This program checks whether each argument looks like a date, such as
`2027-01-31`. Save as `Check.aum`.

<!-- file: Check.aum -->
```ada
import Standard.Regex (Regex, compileRegex, destroyRegex, fullMatch)

function main(): ExitCode
    case compileRegex("\\d\\d\\d\\d-\\d\\d-\\d\\d") of
        when Some(value as date: Regex) do
            var i: Index := 1
            while i < argumentCount() do
                print(nthArgument(i))
                if fullMatch(&date, nthArgument(i)) then
                    printLn(" is a date")
                else
                    printLn(" is not a date")
                end if
                i := i + 1
            end while
            destroyRegex(date)
            return ExitSuccess()
        when None do
            printLn("bad pattern")
            return ExitFailure()
    end case
end main
```

`./check 2027-01-31 31/01/2027 2027-1-3` prints:

    2027-01-31 is a date
    31/01/2027 is not a date
    2027-1-3 is not a date

There is no `{4}` for "four times", so write the item four times. The pattern
checks only the shape: `9999-99-99` would pass.

## 4. Find a match

`search` returns a `Match` with two positions: `start`, and `stop`, which is
one past the last byte. Those are just what `slice` wants. Save as
`Find.aum`.

<!-- file: Find.aum -->
```ada
import Standard.Regex (Regex, Match, compileRegex, destroyRegex, search)
import Standard.Text (slice)
import Standard.ByteString (ByteString, destroyByteString, asSpan)

function main(): ExitCode
    let text: Span[Nat8, Static] := "Order 4071 has 12 items"

    case compileRegex("\\d+") of
        when Some(value as number: Regex) do
            case search(&number, text) of
                when Some(value as m: Match) do
                    let found: ByteString := slice(text, m.start, m.stop)
                    print("found ")
                    print(asSpan(&found))
                    print(" at position ")
                    print(m.start)
                    printLn("")
                    destroyByteString(found)
                when None do
                    printLn("no number")
            end case
            destroyRegex(number)
        when None do
            printLn("bad pattern")
    end case
    return ExitSuccess()
end main
```

Output:

    found 4071 at position 6

`search` gives the match that starts first and, if several start there, the
longest. So `\d+` finds all of `4071`, not just `4`.

## 5. Find every match

`searchFrom` starts looking at a given position. Start each search where the
last match stopped. Save as `All.aum`.

<!-- file: All.aum -->
```ada
import Standard.Regex (Regex, Match, compileRegex, destroyRegex, searchFrom)
import Standard.Text (slice)
import Standard.ByteString (ByteString, destroyByteString, asSpan)

function main(): ExitCode
    let text: Span[Nat8, Static] := "mail ann@example.com or bob@test.org today"

    case compileRegex("\\w+@\\w+\\.\\w+") of
        when Some(value as address: Regex) do
            var at: Index := 0
            var searching: Bool := true
            while searching do
                case searchFrom(&address, text, at) of
                    when Some(value as m: Match) do
                        let found: ByteString := slice(text, m.start, m.stop)
                        printLn(asSpan(&found))
                        destroyByteString(found)
                        at := m.stop
                    when None do
                        searching := false
                end case
            end while
            destroyRegex(address)
        when None do
            printLn("bad pattern")
    end case
    return ExitSuccess()
end main
```

Output:

    ann@example.com
    bob@test.org

That pattern is only for illustration: real mail addresses can hold other
characters, such as `.` and `-` before the `@`.

A pattern such as `x*` can match nothing at all. In a loop like this one,
`stop` would then equal `start` and the same match would be found for ever. Use
a pattern that needs at least one byte, or add one to `at` when the match is
empty.

## 6. A small grep

This program prints the lines of a file that match a pattern, with their line
numbers. Make a file to try it on:

    printf 'apple 3\nbanana\n# a comment\ncherry 12\n' > fruit.txt

It reads a file, so use this `LIBS`:

    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/Regex.aui,$S/Regex.aum
          $S/IO/IO.aui,$S/IO/IO.aum
          $S/IO/File.aui,$S/IO/File.aum"

Save as `Grep.aum`.

<!-- file: Grep.aum -->
```ada
import Standard.Regex (Regex, compileRegex, destroyRegex, hasMatch)
import Standard.ByteString (ByteString, destroyByteString, asSpan)
import Standard.IO.File (
    FilesystemCapability,
    InputFile,
    acquireFilesystem,
    releaseFilesystem,
    openRead,
    closeInput,
    readLine
)

generic [R: Region, F: Region]
function grep(regex: &[Regex, R], file: &![InputFile, F]): Unit
    var number: Index := 0
    var reading: Bool := true
    while reading do
        case readLine(&~file) of
            when Some(value as line: ByteString) do
                number := number + 1
                if hasMatch(regex, asSpan(&line)) then
                    print(number)
                    print(": ")
                    printLn(asSpan(&line))
                end if
                destroyByteString(line)
            when None do
                reading := false
        end case
    end while
    return nil
end grep

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var fs: FilesystemCapability := acquireFilesystem(&!myRoot)
    var ok: Bool := false

    if argumentCount() = 3 then
        case compileRegex(nthArgument(1)) of
            when Some(value as regex: Regex) do
                case openRead(&!fs, nthArgument(2)) of
                    when Some(value as opened: InputFile) do
                        var file: InputFile := opened
                        grep(&regex, &!file)
                        ok := closeInput(file)
                    when None do
                        printLn("cannot open the file")
                end case
                destroyRegex(regex)
            when None do
                printLn("bad pattern")
        end case
    else
        printLn("usage: grep PATTERN FILE")
    end if

    releaseFilesystem(fs)
    surrenderRoot(myRoot)
    if ok then
        return ExitSuccess()
    else
        return ExitFailure()
    end if
end main
```

`./grep '\d+$' fruit.txt` prints:

    1: apple 3
    4: cherry 12

and `./grep '^[^#]' fruit.txt`, which skips comment lines, prints:

    1: apple 3
    2: banana
    4: cherry 12

A pattern typed on the command line needs only a single `\`, because it is not
a string literal. The quotes stop the shell from changing it.

## 7. Try breaking it

* In `Find.aum`, delete `destroyRegex(number)`. The program will not compile.
* Run `./grep '(apple|banana)' fruit.txt`. It prints `bad pattern`.

## 8. What the module cannot do yet

There are no groups, no alternatives (`|`), no counts such as `{4}`, and no
replacing. It works on bytes, so `.` matches one byte of a UTF-8 character, not
the whole character.
