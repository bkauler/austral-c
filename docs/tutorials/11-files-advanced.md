# More about files

This tutorial follows [Running other programs](10-programs.md), and builds on
[Working with files](05-files.md). It covers jumping within a file,
directories, file details, and finding out why something failed. These work on
Unix-like systems such as Linux.

## 1. The ideas

| In the shell | In Austral | Module |
|---|---|---|
| `tail -c 5` | `seekInput` | `Standard.IO.File` |
| `mkdir`, `rmdir` | `makeDirectory`, `removeDirectory` | `Standard.IO.Filesystem` |
| `ls` | `openDirectory`, `readEntry` | `Standard.IO.Filesystem` |
| `stat` | `fileInfo` | `Standard.IO.Filesystem` |
| `chmod`, `chown` | `setPermissions`, `changeOwner` | `Standard.IO.Filesystem` |
| `truncate` | `resizeFile` | `Standard.IO.Filesystem` |
| the error message | `lastError`, `errorMessage` | `Standard.IO.Filesystem` |

All of them need the `FilesystemCapability` that you met in the files tutorial.

Importing a type such as `SeekFrom` does not import its cases: name
`FromStart`, `FromCurrent` and `FromEnd` in the `import` too.

## 2. How to build the examples

In the `austral-c` directory:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/IO/IO.aui,$S/IO/IO.aum
          $S/IO/File.aui,$S/IO/File.aum
          $S/IO/Filesystem.aui,$S/IO/Filesystem.aum"

Then, for a program saved as `Jump.aum`:

    ./austral-c compile $LIBS Jump.aum --entrypoint=Jump:main --output=jump
    ./jump

The examples create files in the current directory.

## 3. Jump within a file

`seekInput` takes a starting point and a number of bytes. A negative number
goes backwards. This program writes a file, then reads its last five bytes.
Save as `Jump.aum`.

<!-- file: Jump.aum -->
```ada
import Standard.IO.File (
    FilesystemCapability,
    InputFile,
    OutputFile,
    SeekFrom,
    FromEnd,
    acquireFilesystem,
    releaseFilesystem,
    openRead,
    openWrite,
    closeInput,
    closeOutput,
    writeText,
    readLine,
    seekInput
)
import Standard.ByteString (ByteString, destroyByteString, asSpan)

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var fs: FilesystemCapability := acquireFilesystem(&!myRoot)

    case openWrite(&!fs, "jump.txt") of
        when Some(value as opened: OutputFile) do
            var file: OutputFile := opened
            writeText(&!file, "the quick brown fox")
            if not closeOutput(file) then
                printLn("could not write")
            end if
        when None do
            printLn("cannot create jump.txt")
    end case

    case openRead(&!fs, "jump.txt") of
        when Some(value as opened: InputFile) do
            var file: InputFile := opened
            if seekInput(&!file, FromEnd(), -5) then
                case readLine(&!file) of
                    when Some(value as line: ByteString) do
                        printLn(asSpan(&line))
                        destroyByteString(line)
                    when None do
                        printLn("nothing there")
                end case
            end if
            if not closeInput(file) then
                printLn("could not read")
            end if
        when None do
            printLn("cannot open jump.txt")
    end case

    releaseFilesystem(fs)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output:

    n fox

`positionInput` tells you where you are. For a file being written, use
`seekOutput` and `positionOutput`.

## 4. Why did it fail?

Functions report failure with `false` or `None`. To find out why, call
`lastError` **straight away**, before anything else can change it, and turn the
number into words with `errorMessage`. Save as `Why.aum`.

<!-- file: Why.aum -->
```ada
import Standard.IO.File (
    FilesystemCapability,
    InputFile,
    acquireFilesystem,
    releaseFilesystem,
    openRead,
    closeInput
)
import Standard.IO.Filesystem (lastError, errorMessage)
import Standard.ByteString (ByteString, destroyByteString, asSpan)

function explain(code: Int32): Unit
    let message: ByteString := errorMessage(code)
    printLn(asSpan(&message))
    destroyByteString(message)
    return nil
end explain

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var fs: FilesystemCapability := acquireFilesystem(&!myRoot)

    case openRead(&!fs, "no-such-file") of
        when Some(value as opened: InputFile) do
            if closeInput(opened) then
                printLn("it opened")
            end if
        when None do
            explain(lastError())
    end case

    releaseFilesystem(fs)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output:

    No such file or directory

## 5. Directories

A directory is read one name at a time, like the lines of a file. `readEntry`
leaves out `.` and `..`, and the names come in no particular order. A
`Directory` is linear, so close it. Save as `List.aum`.

<!-- file: List.aum -->
```ada
import Standard.IO.File (FilesystemCapability, acquireFilesystem, releaseFilesystem)
import Standard.IO.Filesystem (
    Directory,
    makeDirectory,
    openDirectory,
    readEntry,
    closeDirectory
)
import Standard.ByteString (ByteString, destroyByteString, asSpan)

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var fs: FilesystemCapability := acquireFilesystem(&!myRoot)

    if makeDirectory(&!fs, "shed") then
        printLn("made shed")
    else
        printLn("shed is already there, or cannot be made")
    end if
    if makeDirectory(&!fs, "shed/tools") then
        printLn("made shed/tools")
    end if

    case openDirectory(&!fs, "shed") of
        when Some(value as opened: Directory) do
            var directory: Directory := opened
            var reading: Bool := true
            while reading do
                case readEntry(&!directory) of
                    when Some(value as name: ByteString) do
                        printLn(asSpan(&name))
                        destroyByteString(name)
                    when None do
                        reading := false
                end case
            end while
            if not closeDirectory(directory) then
                printLn("could not close")
            end if
        when None do
            printLn("cannot open shed")
    end case

    releaseFilesystem(fs)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output, the first time:

    made shed
    made shed/tools
    tools

`removeDirectory` removes a directory, but only when it is empty.

## 6. Details, permissions and size

`fileInfo` returns an `Option[FileInfo]`, a record with these fields:

| Field | Holds |
|---|---|
| `kind` | `RegularFile`, `DirectoryFile` or `OtherFile` |
| `size` | bytes |
| `modified` | last change, in seconds since the start of 1970 |
| `permissions` | the bits that `chmod` sets, such as `#o644` |
| `owner`, `group` | user and group numbers |

`#o644` is how you write an octal number. Run `Jump` first, so that `jump.txt`
exists, then save this as `Info.aum`.

<!-- file: Info.aum -->
```ada
import Standard.IO.File (FilesystemCapability, acquireFilesystem, releaseFilesystem)
import Standard.IO.Filesystem (
    FileInfo,
    fileInfo,
    setPermissions,
    resizeFile
)

generic [R: Region]
function show(fs: &![FilesystemCapability, R]): Unit
    case fileInfo(fs, "jump.txt") of
        when Some(value as info: FileInfo) do
            print("size ")
            print(info.size)
            if info.permissions = #o600 then
                print(", private")
            end if
            printLn("")
        when None do
            printLn("no jump.txt")
    end case
    return nil
end show

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var fs: FilesystemCapability := acquireFilesystem(&!myRoot)

    show(&!fs)
    -- Readable and writable by the owner only.
    if not setPermissions(&!fs, "jump.txt", #o600) then
        printLn("cannot set permissions")
    end if
    if not resizeFile(&!fs, "jump.txt", 9) then
        printLn("cannot resize")
    end if
    show(&!fs)

    releaseFilesystem(fs)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output:

    size 19
    size 9, private

`resizeFile` cuts a file short, or extends it with zero bytes.

`changeOwner(&!fs, path, owner, group)` takes numbers, and `-1` leaves one of
them as it is. Giving a file to another user normally needs root.

## 7. Try breaking it

* In `List.aum`, delete the `closeDirectory` check. The program will not
  compile.
* Run `List` a second time. `shed` is already there.

## 8. What the modules cannot do yet

There is no removing a directory that has things in it, no symbolic links, no
changing a file's times, and no looking up a user's name from the number.
