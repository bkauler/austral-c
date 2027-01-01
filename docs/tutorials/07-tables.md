# Lookup tables

This tutorial follows [Working with text](06-text.md). It uses the standard
library module `Standard.Table`: a hashtable, like an associative array in
bash or `Table` in Nim.

## 1. The ideas

| In bash | In `Standard.Table` |
|---|---|
| `declare -A t` | `makeTable` |
| `t[apple]=3` | `put` |
| `${t[apple]}` | `get`, `getOr` |
| `[[ -v t[apple] ]]` | `hasKey` |
| `unset 't[apple]'` | `remove` |
| `${#t[@]}` | `entryCount` |
| `for k in "${!t[@]}"` | `keyAt`, `valueAt` |

* **Keys are text**: any span of bytes, as in the text tutorial. The table
  keeps its own copy, so you may destroy yours.
* **Values can be any one type**, which you state when declaring the table:
  `Table[Int64]` holds numbers.
* **A table is linear.** You must destroy it, exactly once.
* **To change a table, pass `&!t`**. To only read it, pass `&t`.

## 2. How to build the examples

In the `austral-c` directory:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/Text.aui,$S/Text.aum
          $S/Table.aui,$S/Table.aum"

Then, for a program saved as `Stock.aum`:

    ./austral-c compile $LIBS Stock.aum --entrypoint=Stock:main --output=stock
    ./stock

## 3. Put and get

Save as `Stock.aum`.

<!-- file: Stock.aum -->
```ada
import Standard.Table (Table, makeTable, destroyTable, put, get, getOr, hasKey, entryCount)

function main(): ExitCode
    var stock: Table[Int64] := makeTable()
    put(&!stock, "apple", 3)
    put(&!stock, "bread", 1)
    put(&!stock, "apple", 5)

    case get(&stock, "apple") of
        when Some(value as n: Int64) do
            print("apples: ")
            print(n)
            printLn("")
        when None do
            printLn("no apples")
    end case

    print("milk: ")
    print(getOr(&stock, "milk", 0))
    printLn("")

    if hasKey(&stock, "bread") then
        printLn("we have bread")
    end if

    print("entries: ")
    print(entryCount(&stock))
    printLn("")

    destroyTable(stock)
    return ExitSuccess()
end main
```

Output:

    apples: 5
    milk: 0
    we have bread
    entries: 2

Putting `apple` a second time replaced its value. A key might be missing, so
`get` returns an `Option`. When there is a sensible default, `getOr` is
shorter.

## 4. Count words

A table is a natural way to count things. To go through it, ask for entry 0, 1,
2 and so on, up to `entryCount`. Save as `Count.aum`.

<!-- file: Count.aum -->
```ada
import Standard.Table (Table, makeTable, destroyTable, put, getOr, entryCount, keyAt, valueAt)
import Standard.ByteString (ByteString, destroyByteString, asSpan)

function main(): ExitCode
    var counts: Table[Int64] := makeTable()

    var i: Index := 1
    while i < argumentCount() do
        let word: Span[Nat8, Static] := nthArgument(i)
        let before: Int64 := getOr(&counts, word, 0)
        put(&!counts, word, before + 1)
        i := i + 1
    end while

    var n: Index := 0
    while n < entryCount(&counts) do
        let word: ByteString := keyAt(&counts, n)
        print(asSpan(&word))
        print(": ")
        print(valueAt(&counts, n))
        printLn("")
        destroyByteString(word)
        n := n + 1
    end while

    destroyTable(counts)
    return ExitSuccess()
end main
```

`./count the cat saw the other cat the end` prints:

    the: 3
    cat: 2
    saw: 1
    other: 1
    end: 1

Entries come out in the order their keys were first added. `keyAt` returns a
new `ByteString`, so destroy it.

## 5. Remove

`remove` takes a key out and returns its value, or `None` if the key was not
there. Save as `Remove.aum`.

<!-- file: Remove.aum -->
```ada
import Standard.Table (Table, makeTable, destroyTable, put, remove, entryCount, keyAt)
import Standard.ByteString (ByteString, destroyByteString, asSpan)

generic [R: Region]
function list(table: &[Table[Int64], R]): Unit
    var n: Index := 0
    while n < entryCount(table) do
        let key: ByteString := keyAt(table, n)
        print(asSpan(&key))
        print(" ")
        destroyByteString(key)
        n := n + 1
    end while
    printLn("")
    return nil
end list

function main(): ExitCode
    var ages: Table[Int64] := makeTable()
    put(&!ages, "ann", 31)
    put(&!ages, "bob", 44)
    put(&!ages, "cat", 7)
    put(&!ages, "dan", 60)
    list(&ages)

    case remove(&!ages, "ann") of
        when Some(value as age: Int64) do
            print("removed ann, aged ")
            print(age)
            printLn("")
        when None do
            printLn("there is no ann")
    end case
    list(&ages)

    destroyTable(ages)
    return ExitSuccess()
end main
```

Output:

    ann bob cat dan
    removed ann, aged 31
    dan bob cat

Removing moves the last entry into the gap, so the order changes. When removing
inside a loop over the entries, go **backwards**, from `entryCount - 1` down,
so that no entry is skipped.

## 6. Linear values

A value can itself be linear, such as a `ByteString`. The table then will not
copy or silently throw away a value:

* Use `insert` instead of `put`. It returns the old value, if there was one,
  and you destroy it.
* `get`, `getOr` and `valueAt` are not available, because they make copies.
  To look at a value, `remove` it, use it, and `insert` it again.
* Empty the table with `remove`, then call `destroyEmptyTable`.

Save as `Colours.aum`.

<!-- file: Colours.aum -->
```ada
import Standard.Table (
    Table,
    makeTable,
    destroyEmptyTable,
    insert,
    remove,
    entryCount,
    keyAt
)
import Standard.ByteString (ByteString, destroyByteString, asSpan, fromLiteral)

-- Destroy a value that came out of the table, if there was one.
function discard(old: Option[ByteString]): Unit
    case old of
        when Some(value as text: ByteString) do
            destroyByteString(text)
        when None do
            skip
    end case
    return nil
end discard

function main(): ExitCode
    var colours: Table[ByteString] := makeTable()
    discard(insert(&!colours, "sky", fromLiteral("grey")))
    discard(insert(&!colours, "sky", fromLiteral("blue")))
    discard(insert(&!colours, "grass", fromLiteral("green")))

    -- Take entries out from the end until none are left.
    while entryCount(&colours) > 0 do
        let key: ByteString := keyAt(&colours, entryCount(&colours) - 1)
        case remove(&!colours, asSpan(&key)) of
            when Some(value as colour: ByteString) do
                print(asSpan(&key))
                print(" is ")
                printLn(asSpan(&colour))
                destroyByteString(colour)
            when None do
                skip
        end case
        destroyByteString(key)
    end while

    destroyEmptyTable(colours)
    return ExitSuccess()
end main
```

Output:

    grass is green
    sky is blue

## 7. Try breaking it

* In `Stock.aum`, delete `destroyTable(stock)`. The program will not compile.
* In `Colours.aum`, write `insert(...)` without `discard` around it. It will
  not compile either, because the old value would be lost.

## 8. What the module cannot do yet

Keys can only be text. There is no sorting of keys, and no way to change a
linear value where it sits.
