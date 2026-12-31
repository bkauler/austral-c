# Running Linux utilities from Austral

This is for you if you think in shell scripts: when there is a job to do, you
reach for `sed`, `awk`, `grep` or `ls`. It follows
[Hello World](TUTORIAL.md), [Greet](TUTORIAL-greet.md) and
[the command line](TUTORIAL-args.md).

**The short answer:** yes, an Austral program can run any utility, by calling
functions in the C library. Austral does not do this for you, and doing it
steps outside most of the protection Austral gives.

## Before you start

You need `austral-c` at commit `850c9dd` or later. Earlier versions pass text to
C functions wrongly. If yours is older, run `git pull` and `make`.

## 1. The quickest way

C has a function called `system`, which hands a line of text to `/bin/sh`.
Austral lets you declare a C function and call it. Save this as
`hello-shell.aum`:

```ada
pragma Unsafe_Module;

module body HelloShell is
    pragma Foreign_Import(External_Name => "system");
    function system(command: Span[Nat8, Static]): Int32 is
    end;

    function main(): ExitCode is
        system("uname -s");
        system("printf 'one two\\nthree four\\n' | awk '{print $2}' | sed 's/^/> /'");
        return ExitSuccess();
    end;
end module body.
```

    ./austral-c compile hello-shell.aum --entrypoint=HelloShell:main --output=hello-shell
    ./hello-shell

On Linux you should see:

    Linux
    > two
    > four

The pipe, the quoting and `$2` all work as usual, because a real shell runs
them.

| Line | Meaning |
|---|---|
| `pragma Unsafe_Module;` | "This module goes outside Austral's checks." Required |
| `pragma Foreign_Import(External_Name => "system");` | The next function is really the C function `system` |
| `function system(...) is end;` | How it looks from Austral. The body is empty |
| `Span[Nat8, Static]` | Text fixed for the life of the program, such as a quoted string |

Inside an Austral string, write `\n` as `\\n` if you want `printf`, `sed` or
`awk` to see the backslash, and write a double quote as `\"`.

## 2. A better way: put the danger in one place

`hello-shell.aum` works, but the whole program is now unsafe. The Austral habit
is to keep the unsafe part in a small module, and give it a safe front door:

* the unsafe code lives in one file that you can check carefully;
* using it requires a **capability**, so a function's heading shows that it can
  run commands.

The interface, `Shell.aui`, is all that other code sees:

```ada
import Standard.ByteString (
    ByteString
);

module Shell is
    type ShellCapability: Linear;

    generic [R: Region]
    function acquireShell(root: &![RootCapability, R]): ShellCapability;

    function releaseShell(shell: ShellCapability): Unit;

    generic [R: Region]
    function run(shell: &![ShellCapability, R], command: Span[Nat8, Static]): Int32;

    generic [R: Region]
    function capture(shell: &![ShellCapability, R], command: Span[Nat8, Static]): ByteString;

    generic [R: Region]
    function setVariable(shell: &![ShellCapability, R], name: Span[Nat8, Static], value: Span[Nat8, Static]): Unit;
end module.
```

| Function | Like, in bash |
|---|---|
| `run(&!shell, "command")` | `command`, and gives you `$?` |
| `capture(&!shell, "command")` | `$(command)`, but keeping the final newline |
| `setVariable(&!shell, "NAME", value)` | `export NAME="$value"` |

The body, `Shell.aum`:

```ada
pragma Unsafe_Module;

import Austral.Memory (
    Address,
    Pointer,
    nullCheck
);
import Standard.ByteString (
    ByteString
);
import Standard.StringBuilder (
    StringBuilder,
    makeStringBuilder,
    finalize,
    writeByte
);

module body Shell is
    record ShellCapability: Linear is
    end;

    pragma Foreign_Import(External_Name => "system");
    function c_system(command: Span[Nat8, Static]): Int32 is
    end;

    pragma Foreign_Import(External_Name => "popen");
    function c_popen(command: Span[Nat8, Static], mode: Span[Nat8, Static]): Address[Nat8] is
    end;

    pragma Foreign_Import(External_Name => "pclose");
    function c_pclose(stream: Address[Nat8]): Int32 is
    end;

    pragma Foreign_Import(External_Name => "fgetc");
    function c_fgetc(stream: Address[Nat8]): Int32 is
    end;

    pragma Foreign_Import(External_Name => "setenv");
    function c_setenv(name: Span[Nat8, Static], value: Span[Nat8, Static], overwrite: Int32): Int32 is
    end;

    -- Write out anything we have printed, so it appears before the
    -- command's own output.
    function flush(): Unit is
        -- fflush(0) is C for "flush every output stream".
        let ignored: Int32 := @embed(Int32, "fflush(0)");
        return nil;
    end;

    generic [R: Region]
    function acquireShell(root: &![RootCapability, R]): ShellCapability is
        return ShellCapability();
    end;

    function releaseShell(shell: ShellCapability): Unit is
        let {} := shell;
        return nil;
    end;

    generic [R: Region]
    function run(shell: &![ShellCapability, R], command: Span[Nat8, Static]): Int32 is
        flush();
        let status: Int32 := c_system(command);
        -- On Linux the exit status is in the second byte.
        let code: Int32 := status / 256;
        -- Anything else non-zero means it was killed, or never started.
        if (status /= 0) and (code = 0) then
            return 255;
        end if;
        return code;
    end;

    generic [R: Region]
    function capture(shell: &![ShellCapability, R], command: Span[Nat8, Static]): ByteString is
        flush();
        var sb: StringBuilder := makeStringBuilder();
        let pipe: Address[Nat8] := c_popen(command, "r");
        case nullCheck(pipe) of
            when Some(value as ok: Pointer[Nat8]) do
                var reading: Bool := true;
                while reading do
                    let c: Int32 := c_fgetc(pipe);
                    case toNat8(c) of
                        when Some(value as byte: Nat8) do
                            writeByte(&!sb, byte);
                        when None do
                            -- End of file is -1, which is not a byte.
                            reading := false;
                    end case;
                end while;
                c_pclose(pipe);
            when None do
                skip;
        end case;
        return finalize(sb);
    end;

    generic [R: Region]
    function setVariable(shell: &![ShellCapability, R], name: Span[Nat8, Static], value: Span[Nat8, Static]): Unit is
        c_setenv(name, value, 1);
        return nil;
    end;
end module body.
```

Points worth noticing:

* `system` and `popen` are C's two ways in. `popen` gives a stream that we read
  one byte at a time, like reading a file.
* `Address[Nat8]` is a raw C pointer. `nullCheck` tests whether `popen` failed.
* The `flush` line matters. Austral prints through C's buffers, but the command
  writes directly. Without it, your output and the command's can appear in the
  wrong order, especially in a pipe.
* `@embed` pastes a line of C into the program.
* `capture` returns a `ByteString`, which is linear, so the caller has to
  destroy it. It does not report the command's exit status.

## 3. Use it

Save this as `report.aum`:

```ada
import Shell (
    ShellCapability,
    acquireShell,
    releaseShell,
    run,
    capture,
    setVariable
);
import Standard.ByteString (
    ByteString,
    destroyByteString,
    getSpan,
    length
);

module body Report is
    function main(root: RootCapability): ExitCode is
        var myRoot: RootCapability := root;
        var shell: ShellCapability := acquireShell(&!myRoot);

        printLn("Kernel:");
        run(&!shell, "uname -s");

        let count: ByteString := capture(&!shell, "printf 'a\\nb\\nc\\n' | wc -l");
        let size: Index := length(&count);
        if size > 0 then
            print("Lines counted: ");
            print(getSpan(&count, 0, size - 1));
        end if;
        destroyByteString(count);

        if argumentCount() = 2 then
            setVariable(&!shell, "TARGET", nthArgument(1));
            let status: Int32 := run(&!shell, "ls -d -- \"$TARGET\"");
            print("ls exit status: ");
            printLn(status);
        end if;

        releaseShell(shell);
        surrenderRoot(myRoot);
        return ExitSuccess();
    end;
end module body.
```

The library files and `Shell` must come before the program that imports them:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum"

    ./austral-c compile $LIBS Shell.aui,Shell.aum report.aum \
        --entrypoint=Report:main --output=report
    ./report /tmp

Output:

    Kernel:
    Linux
    Lines counted: 3
    /tmp
    ls exit status: 0

## 4. Never paste user input into a command

Every shell scripter has met this: a file name with a space or a `;` in it, and
the script does something else entirely.

`run` accepts only `Static` text. You cannot build a command from something read
at run time, such as a line from the keyboard: the compiler refuses it. There is
one gap. Command-line arguments are also `Static`, so `run(&!shell,
nthArgument(1))` compiles, and **runs whatever the user typed**. Don't.

To hand a value to a command, put it in an environment variable and quote it in
the command, as `report.aum` does:

    setVariable(&!shell, "TARGET", nthArgument(1));
    run(&!shell, "ls -d -- \"$TARGET\"");

The shell treats the value as data:

    $ ./report '/tmp; echo INJECTED'
    ...
    ls: cannot access '/tmp; echo INJECTED': No such file or directory
    ls exit status: 2

The quotes around `$TARGET` are essential, `--` stops a value starting with `-`
being read as an option, and you should never pass such a variable to `eval`.

## 5. What you give up

| Downside | What it means |
|---|---|
| Capabilities stop at the door | A command can do anything you can. `ShellCapability` is in effect as powerful as `RootCapability` |
| No checking inside the command | A typing mistake in your `awk` is found only when it runs |
| Everything is text | You get bytes back and must pick them apart yourself |
| Weak error reporting | An exit status, and messages on the screen |
| Depends on the machine | `/bin/sh` and every utility must be there, even if your program is statically linked. BusyBox and GNU versions differ |
| Slower | Each call starts a shell, plus each program in the pipeline |
| Trust | Commands are found through `PATH`, which the person running your program controls |

The first row is the important one. Declaring your own foreign functions needs
no capability at all, so check every `Unsafe_Module` in a program you did not
write.

## 6. So should you?

Use it for quick tools on machines you control, and where an existing program
does a hard job well. If your program is mostly pipes, a shell script is the
better tool. Austral earns its keep when the program handles its data itself.

## 7. What the standard library could add

It is small. For files you do not need the shell: see
[Working with files](TUTORIAL-files.md). Two further additions would help a
shell scripter most:

1. **Text:** compare, find, split, replace, and number conversion. This removes
   many small uses of `grep`, `cut` and `sed`.
2. **Running programs without a shell:** give a program name and a list of
   arguments (C's `posix_spawnp`). Nothing is interpreted, so there is nothing
   to inject.

The second is safer than the `Shell` module here, and would be the one to put
in a standard library. These are all library work; the language does not need
to change.
