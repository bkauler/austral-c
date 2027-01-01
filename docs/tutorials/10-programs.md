# Running other programs

This tutorial follows [UTF-8 text](09-utf8.md). It uses the standard library
module `Standard.Process`, which works on Unix-like systems such as Linux.

## 1. The ideas

A program is run with a **list of arguments**, and there is no shell in
between. Each argument arrives exactly as you wrote it: spaces, `*`, `$`, `;`
and quotes have no special meaning. So a file name typed by someone else cannot
turn into a second command.

| In bash | In `Standard.Process` |
|---|---|
| `ls -l /tmp` | `makeCommand("ls")`, then `addArgument` twice, then `run` |
| `$?` | the `RunResult` that `run` returns |

Running programs needs permission, just as files do. You get it from the
`RootCapability` with `acquireProcesses`, and give it back with
`releaseProcesses`. The permission and each `Command` are linear.

## 2. How to build the examples

In the `austral-c` directory:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/Process.aui,$S/Process.aum"

Then, for a program saved as `List.aum`:

    ./austral-c compile $LIBS List.aum --entrypoint=List:main --output=list
    ./list

## 3. Run a program

Save as `List.aum`.

<!-- file: List.aum -->
```ada
import Standard.Process (
    ProcessCapability,
    Command,
    acquireProcesses,
    releaseProcesses,
    makeCommand,
    addArgument,
    destroyCommand,
    run
)

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var processes: ProcessCapability := acquireProcesses(&!myRoot)

    var command: Command := makeCommand("echo")
    addArgument(&!command, "two  spaces")
    addArgument(&!command, "*")
    addArgument(&!command, "$HOME; ls")

    printLn("before")
    case run(&!processes, &command) of
        when Exited(code: Int32) do
            print("exit code ")
            print(code)
            printLn("")
        when Killed(signal: Int32) do
            print("killed by signal ")
            print(signal)
            printLn("")
        when NotStarted do
            printLn("could not start it")
        when Unknown do
            printLn("the result is not known")
    end case

    destroyCommand(command)
    releaseProcesses(processes)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output:

    before
    two  spaces * $HOME; ls
    exit code 0

`echo` received three arguments and printed them. Nothing was expanded.

`case` must list all four results:

| Result | Meaning |
|---|---|
| `Exited` | it finished; `code` 0 usually means success |
| `Killed` | a signal stopped it |
| `NotStarted` | for example, there is no such program |
| `Unknown` | it started, but how it ended could not be found out |

## 4. Pass on your own arguments

This program runs whatever you give it, and reports whether it worked. Save as
`Try.aum`.

<!-- file: Try.aum -->
```ada
import Standard.Process (
    ProcessCapability,
    Command,
    acquireProcesses,
    releaseProcesses,
    makeCommand,
    addArgument,
    destroyCommand,
    run
)

-- Run the command and say whether it succeeded.
generic [R: Region, C: Region]
function succeeded(processes: &![ProcessCapability, R], command: &[Command, C]): Bool
    case run(processes, command) of
        when Exited(code: Int32) do
            return code = 0
        when Killed(signal: Int32) do
            return false
        when NotStarted do
            return false
        when Unknown do
            return false
    end case
end succeeded

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var processes: ProcessCapability := acquireProcesses(&!myRoot)
    var ok: Bool := false

    if argumentCount() > 1 then
        var command: Command := makeCommand(nthArgument(1))
        var i: Index := 2
        while i < argumentCount() do
            addArgument(&!command, nthArgument(i))
            i := i + 1
        end while
        ok := succeeded(&!processes, &command)
        destroyCommand(command)
        if ok then
            printLn("it worked")
        else
            printLn("it failed")
        end if
    else
        printLn("usage: try PROGRAM [ARGUMENT...]")
    end if

    releaseProcesses(processes)
    surrenderRoot(myRoot)
    if ok then
        return ExitSuccess()
    else
        return ExitFailure()
    end if
end main
```

`./try mkdir /no/such/dir` prints:

    mkdir: cannot create directory ‘/no/such/dir’: No such file or directory
    it failed

The first line comes from `mkdir` itself. The program you run shares your
program's screen, keyboard and current directory.

## 5. If you really want a shell

You can run `sh` with `-c` and a command line, which gives you pipes and
wildcards:

```ada
var command: Command := makeCommand("sh")
addArgument(&!command, "-c")
addArgument(&!command, "ls | wc -l")
```

Never build that command line out of text from someone else, such as a file
name. The shell would treat parts of it as commands.

## 6. Try breaking it

* In `List.aum`, delete `destroyCommand(command)`. The program will not
  compile.
* Change `"echo"` to `"ecko"`. It compiles, and reports that it could not
  start it.

## 7. What the module cannot do yet

It cannot collect a program's output into a string, send it input, set its
directory or environment, or carry on without waiting for it to finish.
