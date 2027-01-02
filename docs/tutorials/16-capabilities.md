# Capabilities: handing out keys

This tutorial follows [Linear types, gently](15-linear-types.md), which you
should read first. [Tutorial 2](02-greet.md) met capabilities quickly. This one
goes slowly, and shows how to limit what part of a program can do.

## 1. The problem

Suppose you add someone else's function to your program, to format a shopping
list. In most languages that function can also delete your files, and you would
have to read all of its code to know that it does not.

In Austral a function which is going to use files must be handed a **key** for
files. The key is called a **capability**. No key, no files.

## 2. Where keys come from

`main` is given the master key, the `RootCapability`. Every other key is made
from it:

    RootCapability              given to main
      └─ FilesystemCapability   made from the root, opens files
           └─ OutputFile        made with that key, writes one file

A key is a linear value. It cannot be copied, and you must give it back:
`releaseFilesystem` for the filesystem key, `surrenderRoot` for the master key.

## 3. How to build the examples

In the `austral-c` directory:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/IO/IO.aui,$S/IO/IO.aum
          $S/IO/File.aui,$S/IO/File.aum"

Then, for a program saved as `Note.aum`:

    ./austral-c compile $LIBS Note.aum --entrypoint=Note:main --output=note
    ./note

## 4. Using a key

This program writes `note.txt` in the current directory, replacing any file of
that name.

<!-- file: Note.aum -->
```ada
import Standard.IO.File (
    FilesystemCapability,
    OutputFile,
    acquireFilesystem,
    releaseFilesystem,
    openWrite,
    writeLine,
    closeOutput
)

-- Needs the key: it says so in the brackets.
generic [R: Region]
function saveNote(fs: &![FilesystemCapability, R]): Unit
    case openWrite(fs, "note.txt") of
        when Some(value as opened: OutputFile) do
            var file: OutputFile := opened
            writeLine(&!file, "Buy milk")
            if closeOutput(file) then
                printLn("Saved.")
            else
                printLn("Could not finish the file.")
            end if
        when None do
            printLn("Could not open the file.")
    end case
    return nil
end saveNote

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var fs: FilesystemCapability := acquireFilesystem(&!myRoot)
    saveNote(&!fs)
    releaseFilesystem(fs)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output:

    Saved.

Read `main` from top to bottom: take the master key, make a file key, **lend** it
to `saveNote`, take both back. Lending uses `&!`, as in the last tutorial, so
`main` still owns the key afterwards.

Now read only the first line of `saveNote`:

```ada
function saveNote(fs: &![FilesystemCapability, R]): Unit
```

It tells you that this function can use files. A function whose brackets hold no
key cannot open any.

## 5. Breaking the rules

| What you try | Message |
|---|---|
| Change `saveNote` so that it is not given `fs`, but still uses it | ``No variable named `fs`.`` |
| Call `releaseFilesystem(fs)` before `saveNote(&!fs)` | ``Cannot borrow `fs`: it was already consumed.`` |
| Delete `releaseFilesystem(fs)` | `` `fs` is not consumed before this return.`` |

So a key cannot be used after it is given back, and it cannot be forgotten.

## 6. Handing out less

The filesystem key opens *any* file. If a function only has to add to one list,
do not give it the key. Open the file yourself and lend it the file.

<!-- file: Less.aum -->
```ada
import Standard.IO.File (
    FilesystemCapability,
    OutputFile,
    acquireFilesystem,
    releaseFilesystem,
    openWrite,
    writeLine,
    closeOutput
)

-- Can write to the one file it is lent, and do nothing else with files.
generic [R: Region]
function addItems(list: &![OutputFile, R]): Unit
    writeLine(&~list, "Milk")
    writeLine(list, "Bread")
    return nil
end addItems

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var fs: FilesystemCapability := acquireFilesystem(&!myRoot)
    case openWrite(&!fs, "list.txt") of
        when Some(value as opened: OutputFile) do
            var file: OutputFile := opened
            addItems(&!file)
            if closeOutput(file) then
                printLn("Saved.")
            else
                printLn("Could not finish the file.")
            end if
        when None do
            printLn("Could not open the file.")
    end case
    releaseFilesystem(fs)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

This writes two lines to `list.txt`.

`addItems` has no way to read your files, delete them, or open another one. This
is the most useful habit to learn: **give each function the smallest thing which
lets it do its job.**

| A function given | can |
|---|---|
| `RootCapability` | make any key |
| `FilesystemCapability` | open, change and remove files |
| `OutputFile` | write to that one file |
| none of these | none of those things |

## 7. Make your own key

You can protect your own things in the same way. This takes three files. The
first, `Bell.aui`, is what other code may see:

<!-- file: Bell.aui -->
```ada
module Bell
    type BellKey: Linear

    generic [R: Region]
    function makeKey(root: &![RootCapability, R]): BellKey

    generic [R: Region]
    function ring(key: &![BellKey, R]): Unit

    function returnKey(key: BellKey): Unit
end module
```

`type BellKey: Linear` gives the name and nothing else. What is inside the key is
in `Bell.aum`:

<!-- file: Bell.aum -->
```ada
module Bell
    record BellKey: Linear
        unused: Unit
    end BellKey

    generic [R: Region]
    function makeKey(root: &![RootCapability, R]): BellKey
        return BellKey(unused => nil)
    end makeKey

    generic [R: Region]
    function ring(key: &![BellKey, R]): Unit
        printLn("Ding!")
        return nil
    end ring

    function returnKey(key: BellKey): Unit
        let { unused: Unit } := key
        return nil
    end returnKey
end module
```

And `Door.aum` uses it:

<!-- file: Door.aum -->
```ada
import Bell (BellKey, makeKey, ring, returnKey)

generic [R: Region]
function visitor(key: &![BellKey, R]): Unit
    ring(&~key)
    ring(key)
    return nil
end visitor

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var key: BellKey := makeKey(&!myRoot)
    visitor(&!key)
    returnKey(key)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

This one needs no libraries. List `Bell` before the file which imports it:

    ./austral-c compile Bell.aui,Bell.aum Door.aum --entrypoint=Door:main --output=door
    ./door

Output:

    Ding!
    Ding!

To get a key you must call `makeKey`, which asks for the master key. Try to make
one yourself in `Door.aum`, with `BellKey(unused => nil)` in place of
`makeKey(&!myRoot)`:

    `BellKey` can only be made by the module which defines it.

## 8. What capabilities do not cover

* **Not everything needs a key.** `print`, `printLn` and reading the command
  line arguments work anywhere.
* **Unsafe modules can get round them.** A module which begins with
  `pragma Unsafe_Module` may call C directly, and C asks for no keys. Before you
  trust someone's code, search it for that line. The standard library has it in
  the places where it talks to the system.
* **A key is not a sandbox.** It limits what Austral code can ask for. It does
  not limit what the system lets your program do.

Next: [Your own types](17-records-unions.md).
