# Working with files

This tutorial follows [Greet](TUTORIAL-greet.md), which explains linear types,
capabilities and borrowing. It uses the standard library module
`Standard.IO.File` to do the everyday things with files.

## 1. The ideas

| In bash | In Austral |
|---|---|
| `> file` | `openWrite`, then `writeLine` |
| `>> file` | `openAppend`, then `writeLine` |
| `while read line` | `openRead`, then `readLine` |
| `cat file` | `openRead`, then `readByte` until the end |
| `mv old new` | `renameFile` |
| `rm file` | `removeFile` |

Three things differ from the shell:

* **You need permission.** `acquireFilesystem` makes a `FilesystemCapability`
  from the root capability.
* **Opening can fail**, so it returns an `Option`: either `Some` with an open
  file, or `None`. You must handle both.
* **An open file is linear.** You must close it, exactly once, or the program
  will not compile.

## 2. How to build the examples

Every program here uses the same library files. In the `austral-c` directory,
set this once in your terminal:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/IO/IO.aui,$S/IO/IO.aum
          $S/IO/File.aui,$S/IO/File.aum"

Then, for a program saved as `create.aum` whose module is called `Create`:

    ./austral-c compile $LIBS create.aum --entrypoint=Create:main --output=create
    ./create

File names such as `shopping.txt` are relative to the directory you run the
program from. Run the examples in order, because later ones read what earlier
ones wrote.

## 3. Create a file

Save as `create.aum`. **`openWrite` empties a file that already exists**, like
`>` in the shell.

```ada
import Standard.IO.File (
    FilesystemCapability,
    OutputFile,
    acquireFilesystem,
    releaseFilesystem,
    openWrite,
    closeOutput,
    writeLine
);

module body Create is
    function main(root: RootCapability): ExitCode is
        var myRoot: RootCapability := root;
        var fs: FilesystemCapability := acquireFilesystem(&!myRoot);
        var ok: Bool := false;

        case openWrite(&!fs, "shopping.txt") of
            when Some(value as opened: OutputFile) do
                var file: OutputFile := opened;
                writeLine(&!file, "apples");
                writeLine(&!file, "bread");
                writeLine(&!file, "coffee");
                ok := closeOutput(file);
            when None do
                printLn("cannot create shopping.txt");
        end case;

        releaseFilesystem(fs);
        surrenderRoot(myRoot);
        if ok then
            return ExitSuccess();
        else
            return ExitFailure();
        end if;
    end;
end module body.
```

It prints nothing. Check with `cat shopping.txt`.

### The pattern to learn

All the programs here have the same shape:

    case openWrite(&!fs, "shopping.txt") of
        when Some(value as opened: OutputFile) do
            var file: OutputFile := opened;
            ... use the file ...
            ok := closeOutput(file);
        when None do
            ... say what went wrong ...
    end case;

* `&!fs` lends the capability.
* `var file := opened` moves the file into a variable that can be
  write-borrowed, as `&!file`.
* `closeOutput` consumes the file. It returns `false` if the data could not all
  be written, for example when the disk is full, so keep the answer.

## 4. Read line by line

Save as `lines.aum`, with module `Lines`.

```ada
import Standard.IO.File (
    FilesystemCapability,
    InputFile,
    acquireFilesystem,
    releaseFilesystem,
    openRead,
    closeInput,
    readLine
);
import Standard.ByteString (
    ByteString,
    destroyByteString,
    getSpan,
    length
);

module body Lines is
    -- Print a ByteString. An empty one has no span to take.
    generic [R: Region]
    function show(text: &[ByteString, R]): Unit is
        let size: Index := length(text);
        if size > 0 then
            print(getSpan(text, 0, size - 1));
        end if;
        return nil;
    end;

    function main(root: RootCapability): ExitCode is
        var myRoot: RootCapability := root;
        var fs: FilesystemCapability := acquireFilesystem(&!myRoot);
        var ok: Bool := false;

        case openRead(&!fs, "shopping.txt") of
            when Some(value as opened: InputFile) do
                var file: InputFile := opened;
                var number: Index := 0;
                var reading: Bool := true;
                while reading do
                    case readLine(&!file) of
                        when Some(value as line: ByteString) do
                            number := number + 1;
                            print(number);
                            print(": ");
                            show(&line);
                            printLn("");
                            destroyByteString(line);
                        when None do
                            reading := false;
                    end case;
                end while;
                ok := closeInput(file);
            when None do
                printLn("cannot open shopping.txt");
        end case;

        releaseFilesystem(fs);
        surrenderRoot(myRoot);
        if ok then
            return ExitSuccess();
        else
            return ExitFailure();
        end if;
    end;
end module body.
```

Output:

    1: apples
    2: bread
    3: coffee

`readLine` returns `None` at the end of the file, which ends the loop. Each
line is a new `ByteString` without its newline, and it is linear, so destroy it
before reading the next. A file with Windows line endings leaves a `\r` at the
end of each line.

## 5. Read the whole file at once

There is no single library function for this, but it is short to write: collect
bytes in a `StringBuilder` until there are no more. Save as `whole.aum`, with
module `Whole`.

```ada
import Standard.IO (
    readByte
);
import Standard.IO.File (
    FilesystemCapability,
    InputFile,
    acquireFilesystem,
    releaseFilesystem,
    openRead,
    closeInput
);
import Standard.ByteString (
    ByteString,
    destroyByteString,
    getSpan,
    length
);
import Standard.StringBuilder (
    StringBuilder,
    makeStringBuilder,
    finalize,
    writeByte
);

module body Whole is
    -- Read everything that is left in the file.
    generic [R: Region]
    function readAll(file: &![InputFile, R]): ByteString is
        var builder: StringBuilder := makeStringBuilder();
        var reading: Bool := true;
        while reading do
            case readByte(&~file) of
                when Some(value as byte: Nat8) do
                    writeByte(&!builder, byte);
                when None do
                    reading := false;
            end case;
        end while;
        return finalize(builder);
    end;

    function main(root: RootCapability): ExitCode is
        var myRoot: RootCapability := root;
        var fs: FilesystemCapability := acquireFilesystem(&!myRoot);
        var ok: Bool := false;

        case openRead(&!fs, "shopping.txt") of
            when Some(value as opened: InputFile) do
                var file: InputFile := opened;
                let contents: ByteString := readAll(&!file);
                ok := closeInput(file);

                let size: Index := length(&contents);
                if size > 0 then
                    print(getSpan(&contents, 0, size - 1));
                end if;
                print("Bytes read: ");
                printLn(size);
                destroyByteString(contents);
            when None do
                printLn("cannot open shopping.txt");
        end case;

        releaseFilesystem(fs);
        surrenderRoot(myRoot);
        if ok then
            return ExitSuccess();
        else
            return ExitFailure();
        end if;
    end;
end module body.
```

Output:

    apples
    bread
    coffee
    Bytes read: 20

The whole file is held in memory, which is fine for a settings file and poor
for a very large log. For large files, work a line or a byte at a time.

## 6. Does the file exist?

Often you want to create a file, but **not** wipe one that is already there.
`openNew` does that: it creates the file only if nothing has that name. Save as
`careful.aum`, with module `Careful`.

```ada
import Standard.IO.File (
    FilesystemCapability,
    InputFile,
    OutputFile,
    acquireFilesystem,
    releaseFilesystem,
    openRead,
    openNew,
    closeInput,
    closeOutput,
    writeLine
);

module body Careful is
    generic [R: Region, P: Region]
    function canRead(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Bool is
        case openRead(fs, path) of
            when Some(value as opened: InputFile) do
                closeInput(opened);
                return true;
            when None do
                return false;
        end case;
    end;

    function main(root: RootCapability): ExitCode is
        var myRoot: RootCapability := root;
        var fs: FilesystemCapability := acquireFilesystem(&!myRoot);
        var ok: Bool := false;

        case openNew(&!fs, "settings.txt") of
            when Some(value as opened: OutputFile) do
                var file: OutputFile := opened;
                writeLine(&!file, "colour=blue");
                ok := closeOutput(file);
                printLn("created settings.txt");
            when None do
                if canRead(&!fs, "settings.txt") then
                    printLn("settings.txt is already there, leaving it alone");
                    ok := true;
                else
                    printLn("cannot create settings.txt");
                end if;
        end case;

        releaseFilesystem(fs);
        surrenderRoot(myRoot);
        if ok then
            return ExitSuccess();
        else
            return ExitFailure();
        end if;
    end;
end module body.
```

Run it twice:

    $ ./careful
    created settings.txt
    $ ./careful
    settings.txt is already there, leaving it alone

| Function | If the file exists | If it does not |
|---|---|---|
| `openNew` | `None`, file untouched | creates it |
| `openWrite` | **empties it** | creates it |
| `openAppend` | adds to the end | creates it |
| `openRead` | reads it | `None` |

Do not check first and then call `openWrite`: another program could create the
file between the two steps. `openNew` checks and creates in a single step, like
`set -o noclobber` in bash.

`None` from `openNew` can also mean the directory is missing or you may not
write there, so the program looks again before saying which message to print.
`openNew` works on Linux (x86, ARM and RISC-V) and is written for macOS and
FreeBSD; elsewhere it always returns `None`.

## 7. Append to a file

`openAppend` adds to the end, and creates the file if it is not there. Save as
`addlog.aum`, with module `AddLog`.

```ada
import Standard.IO.File (
    FilesystemCapability,
    OutputFile,
    acquireFilesystem,
    releaseFilesystem,
    openAppend,
    closeOutput,
    writeLine
);

module body AddLog is
    function main(root: RootCapability): ExitCode is
        var myRoot: RootCapability := root;
        var fs: FilesystemCapability := acquireFilesystem(&!myRoot);
        var ok: Bool := false;

        if argumentCount() = 2 then
            case openAppend(&!fs, "log.txt") of
                when Some(value as opened: OutputFile) do
                    var file: OutputFile := opened;
                    writeLine(&!file, nthArgument(1));
                    ok := closeOutput(file);
                when None do
                    printLn("cannot open log.txt");
            end case;
        else
            printLn("usage: addlog MESSAGE");
        end if;

        releaseFilesystem(fs);
        surrenderRoot(myRoot);
        if ok then
            return ExitSuccess();
        else
            return ExitFailure();
        end if;
    end;
end module body.
```

    $ ./addlog first
    $ ./addlog "second entry"
    $ cat log.txt
    first
    second entry

## 8. Copy, rename and remove

Save as `tidy.aum`, with module `Tidy`. It copies `shopping.txt`, renames the
copy to `shopping.bak`, and then removes the original.

```ada
import Standard.IO (
    readByte,
    writeByte
);
import Standard.IO.File (
    FilesystemCapability,
    InputFile,
    OutputFile,
    acquireFilesystem,
    releaseFilesystem,
    openRead,
    openWrite,
    closeInput,
    closeOutput,
    renameFile,
    removeFile
);

module body Tidy is
    generic [R: Region, S: Region]
    function copyBytes(source: &![InputFile, R], target: &![OutputFile, S]): Unit is
        var reading: Bool := true;
        while reading do
            case readByte(&~source) of
                when Some(value as byte: Nat8) do
                    writeByte(&~target, byte);
                when None do
                    reading := false;
            end case;
        end while;
        return nil;
    end;

    generic [R: Region]
    function copyFile(fs: &![FilesystemCapability, R], oldPath: Span[Nat8, Static], newPath: Span[Nat8, Static]): Bool is
        var ok: Bool := false;
        case openRead(&~fs, oldPath) of
            when Some(value as opened: InputFile) do
                var source: InputFile := opened;
                case openWrite(&~fs, newPath) of
                    when Some(value as created: OutputFile) do
                        var target: OutputFile := created;
                        copyBytes(&!source, &!target);
                        ok := closeOutput(target);
                    when None do
                        skip;
                end case;
                if not closeInput(source) then
                    ok := false;
                end if;
            when None do
                skip;
        end case;
        return ok;
    end;

    function main(root: RootCapability): ExitCode is
        var myRoot: RootCapability := root;
        var fs: FilesystemCapability := acquireFilesystem(&!myRoot);
        var ok: Bool := false;

        if copyFile(&!fs, "shopping.txt", "backup.tmp") then
            if renameFile(&!fs, "backup.tmp", "shopping.bak") then
                printLn("made shopping.bak");
                ok := removeFile(&!fs, "shopping.txt");
                if ok then
                    printLn("removed shopping.txt");
                end if;
            end if;
        else
            printLn("could not copy shopping.txt");
        end if;

        releaseFilesystem(fs);
        surrenderRoot(myRoot);
        if ok then
            return ExitSuccess();
        else
            return ExitFailure();
        end if;
    end;
end module body.
```

Output:

    made shopping.bak
    removed shopping.txt

* There is no `copyFile` in the library, so we write one. It works a byte at a
  time, so it copies any kind of file, not just text. It does not copy
  permissions.
* Two files are open at once. The compiler checks that both are closed on every
  path.
* **`renameFile` replaces** an existing file of the new name without asking.
  It cannot move a file to a different filesystem.
* The original is removed only after the copy has been closed successfully.

## 9. Try breaking it

In `create.aum`, delete the line `ok := closeOutput(file);` and compile. The
compiler complains that `file` is not consumed. In a shell or C program that
mistake would go unnoticed.

## 10. What the library cannot do yet

| Operation | In the shell |
|---|---|
| List a directory | `ls` |
| Make a directory | `mkdir` |
| Find a file's size, date or permissions | `stat` |
| Change permissions | `chmod` |
| Jump to a position in a file | `dd skip=` |
| Say why something failed | the error message from `cat`, `rm` and so on |

For some of these you can
[call a Linux utility](TUTORIAL-shell.md) in the meantime.
