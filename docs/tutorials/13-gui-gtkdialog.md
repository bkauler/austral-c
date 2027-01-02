# Windows with gtkdialog

This tutorial follows [Serial ports and modems](12-serial.md). It shows how to
give a program a window, with buttons, entry boxes and checkboxes, using
[gtkdialog](https://github.com/puppylinux-woof-CE/gtkdialog). If you have
written gtkdialog shell scripts, the XML is exactly the same.

## 1. The ideas

You describe a window in XML. gtkdialog draws it and, when it is closed, reports
the value of every widget which has a `<variable>`.

| What you want | Function in `Standard.GUI.Gtkdialog` |
|---|---|
| prepare the main window | `makeDialog` |
| add a second window | `addWindow` |
| let a button call your own code | `addFunction`, `calledAs` |
| show the window and wait | `runDialog` |
| get one returned value | `answerValue` |
| get everything returned | `answerText` |
| finish with the result | `destroyAnswer` |

`runDialog` needs two capabilities: one to run programs, because gtkdialog is a
program, and one for files, because your functions are made available to it
through small temporary files.

A `Dialog` is used up by `runDialog`. An `Answer` is linear, so the program will
not compile unless you destroy it.

## 2. How to build the examples

gtkdialog must be installed. Puppy Linux and EasyOS come with it. Elsewhere,
build it from the link above. If yours has another name, such as `gtk3dialog`,
use `makeDialogFor("gtk3dialog", ...)` in place of `makeDialog(...)`.

In the `austral-c` directory:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/IO/IO.aui,$S/IO/IO.aum
          $S/IO/File.aui,$S/IO/File.aum
          $S/IO/Filesystem.aui,$S/IO/Filesystem.aum
          $S/Process.aui,$S/Process.aum
          $S/GUI/Gtkdialog.aui,$S/GUI/Gtkdialog.aum"

Then, for a program saved as `Hello.aum`:

    ./austral-c compile $LIBS Hello.aum --entrypoint=Hello:main --output=hello
    ./hello

## 3. A first window

The XML goes between `"""` marks, so it can have quotes and many lines.

<!-- file: Hello.aum -->
```ada
import Standard.Process (
    ProcessCapability,
    acquireProcesses,
    releaseProcesses
)
import Standard.IO.File (
    FilesystemCapability,
    acquireFilesystem,
    releaseFilesystem
)
import Standard.ByteString (
    ByteString,
    asSpan,
    destroyByteString
)
import Standard.GUI.Gtkdialog (
    Dialog,
    Answer,
    makeDialog,
    runDialog,
    answerText,
    destroyAnswer
)

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var processes: ProcessCapability := acquireProcesses(&!myRoot)
    var files: FilesystemCapability := acquireFilesystem(&!myRoot)

    let dialog: Dialog := makeDialog("""<window title="Hello">
<vbox>
  <text><label>Hello from Austral!</label></text>
  <button ok></button>
</vbox>
</window>""")

    case runDialog(&!processes, &!files, dialog) of
        when Some(value as answer: Answer) do
            let text: ByteString := answerText(&answer)
            print(asSpan(&text))
            destroyByteString(text)
            destroyAnswer(answer)
        when None do
            printLn("Could not run gtkdialog.")
    end case

    releaseFilesystem(files)
    releaseProcesses(processes)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output, after pressing OK:

    EXIT="OK"

## 4. Getting values back

Give a widget a `<variable>` and ask for it by that name. `EXIT` tells you how
the window was closed: `OK`, `Cancel`, or `abort` if the window was closed with
the window manager's close button.

<!-- file: Ask.aum -->
```ada
import Standard.Process (
    ProcessCapability,
    acquireProcesses,
    releaseProcesses
)
import Standard.IO.File (
    FilesystemCapability,
    acquireFilesystem,
    releaseFilesystem
)
import Standard.ByteString (
    ByteString,
    asSpan,
    destroyByteString
)
import Standard.GUI.Gtkdialog (
    Dialog,
    Answer,
    makeDialog,
    runDialog,
    answerValue,
    destroyAnswer
)

-- Print one returned value, if there is one.
generic [R: Region, N: Region]
function show(answer: &[Answer, R], name: Span[Nat8, N]): Unit
    case answerValue(answer, name) of
        when Some(value as text: ByteString) do
            print(name)
            print(" is ")
            printLn(asSpan(&text))
            destroyByteString(text)
        when None do
            print(name)
            printLn(" was not returned")
    end case
    return nil
end show

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var processes: ProcessCapability := acquireProcesses(&!myRoot)
    var files: FilesystemCapability := acquireFilesystem(&!myRoot)

    let dialog: Dialog := makeDialog("""<window title="About you">
<vbox>
  <entry>
    <default>Fred</default>
    <variable>NAME</variable>
  </entry>
  <checkbox>
    <label>I like Linux</label>
    <variable>LIKES</variable>
  </checkbox>
  <hbox>
    <button ok></button>
    <button cancel></button>
  </hbox>
</vbox>
</window>""")

    case runDialog(&!processes, &!files, dialog) of
        when Some(value as answer: Answer) do
            show(&answer, "EXIT")
            show(&answer, "NAME")
            show(&answer, "LIKES")
            destroyAnswer(answer)
        when None do
            printLn("Could not run gtkdialog.")
    end case

    releaseFilesystem(files)
    releaseProcesses(processes)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output, after ticking the box and pressing OK:

    EXIT is OK
    NAME is Fred
    LIKES is true

## 5. Calling your own code

In a shell script an action can call a function which you exported with
`export -f`. In Austral you do it in two steps:

1. `addFunction(&!dialog, "greet")` before `runDialog`.
2. Near the start of `main`, test `calledAs("greet")`.

When the button is pressed, **your program is started again** with `greet` as
its first argument. This has three results:

* Words after the name in the action arrive as arguments: `nthArgument(2)` is
  the first of them.
* The values of the widgets arrive as environment variables, as they do in a
  shell script. Read them with `getEnvironment`.
* The new copy cannot see the variables of the first one.

A function can also supply a widget's contents, with `<input>`. What it prints
is used.

This program uses `xmessage` to show its greeting.

<!-- file: Greet.aum -->
```ada
import Standard.Process (
    ProcessCapability,
    Command,
    RunResult,
    acquireProcesses,
    releaseProcesses,
    makeCommand,
    addArgument,
    destroyCommand,
    getEnvironment,
    run
)
import Standard.IO.File (
    FilesystemCapability,
    acquireFilesystem,
    releaseFilesystem
)
import Standard.Buffer (
    Buffer,
    allocateEmpty,
    insertBack
)
import Standard.ByteString (
    ByteString,
    asSpan,
    destroyByteString,
    fromByteBuffer
)
import Standard.GUI.Gtkdialog (
    Dialog,
    Answer,
    makeDialog,
    addFunction,
    calledAs,
    runDialog,
    destroyAnswer
)

generic [R: Region, S: Region]
function append(buffer: &![Buffer[Nat8], R], text: Span[Nat8, S]): Unit
    var i: Index := 0
    while i < spanLength(text) do
        insertBack(&~buffer, text[i])
        i := i + 1
    end while
    return nil
end append

-- Run by the button: <action>greet Hello</action>
generic [R: Region]
function greet(processes: &![ProcessCapability, R]): Unit
    var message: Buffer[Nat8] := allocateEmpty()
    -- The word after "greet" in the action.
    if argumentCount() > 2 then
        append(&!message, nthArgument(2))
        insertBack(&!message, ' ')
    end if
    -- The value of the widget whose variable is NAME.
    let found: Bool := getEnvironment(&~processes, "NAME", &!message)
    let text: ByteString := fromByteBuffer(message)
    var command: Command := makeCommand("xmessage")
    addArgument(&!command, asSpan(&text))
    let result: RunResult := run(processes, &command)
    destroyCommand(command)
    destroyByteString(text)
    return nil
end greet

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var processes: ProcessCapability := acquireProcesses(&!myRoot)
    var files: FilesystemCapability := acquireFilesystem(&!myRoot)

    if calledAs("greet") then
        greet(&!processes)
    else if calledAs("first_name") then
        -- Whatever is printed here goes into the entry box.
        printLn("Fred")
    else
        var dialog: Dialog := makeDialog("""<window title="Greeter">
<vbox>
  <entry>
    <input>first_name</input>
    <variable>NAME</variable>
  </entry>
  <button>
    <label>Greet me</label>
    <action>greet Hello &</action>
  </button>
  <button ok></button>
</vbox>
</window>""")
        addFunction(&!dialog, "greet")
        addFunction(&!dialog, "first_name")

        case runDialog(&!processes, &!files, dialog) of
            when Some(value as answer: Answer) do
                destroyAnswer(answer)
            when None do
                printLn("Could not run gtkdialog.")
        end case
    end if

    releaseFilesystem(files)
    releaseProcesses(processes)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Press "Greet me" and a message saying `Hello Fred` appears. Change the name in
the box and press it again.

The `&` after `greet Hello` lets the window carry on while the message is shown.

A function name may have letters, digits and `_`. Pick one which is not already
a command: `test`, for example, would be a bad name.

## 6. A complete program

This one has a checkbox which enables an entry box, a button which runs an
external program, and a Help button which opens a second window.

`addWindow(&!dialog, "DLG_HELP1", ...)` does the job of
`export DLG_HELP1="..."` in a script, so that
`<action type="launch">DLG_HELP1</action>` can find the window.

<!-- file: Simple.aum -->
```ada
import Standard.Process (
    ProcessCapability,
    Command,
    RunResult,
    Exited,
    Killed,
    NotStarted,
    Unknown,
    acquireProcesses,
    releaseProcesses,
    makeCommand,
    addArgument,
    destroyCommand,
    run
)
import Standard.IO.File (
    FilesystemCapability,
    acquireFilesystem,
    releaseFilesystem
)
import Standard.ByteString (
    ByteString,
    asSpan,
    destroyByteString
)
import Standard.GUI.Gtkdialog (
    Dialog,
    Answer,
    makeDialog,
    addWindow,
    addFunction,
    calledAs,
    runDialog,
    answerText,
    answerValue,
    destroyAnswer
)

-- Run `program` with one argument. False if there is no such program.
generic [R: Region, P: Region, A: Region]
function tryRun(processes: &![ProcessCapability, R], program: Span[Nat8, P], argument: Span[Nat8, A]): Bool
    var command: Command := makeCommand(program)
    addArgument(&!command, argument)
    var started: Bool := true
    case run(processes, &command) of
        when Exited(code: Int32) do
            started := code /= 127
        when Killed(signal: Int32) do
            started := true
        when NotStarted do
            started := false
        when Unknown do
            started := true
    end case
    destroyCommand(command)
    return started
end tryRun

generic [R: Region]
function testFunc(processes: &![ProcessCapability, R]): Unit
    if not tryRun(&~processes, "gxmessage", "This is gxmessage, an external application.") then
        let shown: Bool := tryRun(&~processes, "xmessage", "This is xmessage, an external application.")
    end if
    return nil
end testFunc

generic [R: Region, F: Region]
function showMain(processes: &![ProcessCapability, R], files: &![FilesystemCapability, F]): Unit
    var dialog: Dialog := makeDialog("""<window title="Simple Test" icon-name="gtk-about" window_position="1">
<vbox>
  <text><label>Simple program with checkbox, entry box, external function, OK button and help button</label></text>
  <checkbox>
    <variable>CHECKBOX1</variable>
    <label>Tick to enable entry box</label>
    <action>if true enable:ENTRY1</action>
    <action>if false disable:ENTRY1</action>
  </checkbox>
  <entry>
    <default>Default value</default>
    <sensitive>false</sensitive>
    <variable>ENTRY1</variable>
  </entry>
  <hbox>
    <button><label>Run external application</label><action>test_func &</action></button>
  </hbox>
  <hbox>
    <button ok></button>
    <button><label>Help</label><action type="launch">DLG_HELP1</action></button>
  </hbox>
</vbox>
</window>""")
    addWindow(&!dialog, "DLG_HELP1", """<window resizable="false" title="Help: Simple Test" icon-name="gtk-index" window_position="1">
<vbox>
  <text use-markup="true"><label>"This is a help window..."</label><variable>DLG_HELP1</variable></text>
  <hbox>
    <button><label>Close</label><action type="closewindow">DLG_HELP1</action></button>
  </hbox>
</vbox>
</window>""")
    addFunction(&!dialog, "test_func")

    case runDialog(processes, files, dialog) of
        when Some(value as answer: Answer) do
            let text: ByteString := answerText(&answer)
            print(asSpan(&text))
            destroyByteString(text)
            case answerValue(&answer, "ENTRY1") of
                when Some(value as entry: ByteString) do
                    print("The entry box held: ")
                    printLn(asSpan(&entry))
                    destroyByteString(entry)
                when None do
                    printLn("No ENTRY1.")
            end case
            destroyAnswer(answer)
        when None do
            printLn("Could not run gtkdialog.")
    end case
    return nil
end showMain

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var processes: ProcessCapability := acquireProcesses(&!myRoot)
    var files: FilesystemCapability := acquireFilesystem(&!myRoot)

    if calledAs("test_func") then
        testFunc(&!processes)
    else
        showMain(&!processes, &!files)
    end if

    releaseFilesystem(files)
    releaseProcesses(processes)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output, after ticking the box, typing `say "hi" to Bob` and pressing OK:

    CHECKBOX1="true"
    ENTRY1="say "hi" to Bob"
    EXIT="OK"
    The entry box held: say "hi" to Bob

Notice the quotes inside the value. gtkdialog does not escape them, so a shell
script which does `eval "$RETVARS"` would lose them. `answerValue` keeps them.

## 7. Coming from shell scripts

| In a script | In Austral |
|---|---|
| `export MAIN="<window>..."` and `gtkdialog --program=MAIN` | `makeDialog(...)`, `runDialog` |
| `export HELP="<window>..."` | `addWindow` |
| `export -f my_func` | `addFunction` and `calledAs` |
| `$ENTRY1` inside a function | `getEnvironment` |
| `eval "$RETVARS"` | `answerValue` |

## 8. Try breaking it

* In `Hello.aum`, delete the line `destroyAnswer(answer)`. The program will not
  compile.
* In `Greet.aum`, delete `addFunction(&!dialog, "greet")`. The button now does
  nothing, and the terminal says that `greet` was not found.
* Change that name to `"greet me"`. `runDialog` returns `None`, because the name
  has a space.

## 9. What it cannot do yet

* The XML is ordinary text. Nothing like `$(gettext ...)` or `$HOME` is replaced
  by your program. To put a value into a window, build the XML with
  `Standard.StringBuilder`, and write `&`, `<` and `>` in the value as `&amp;`,
  `&lt;` and `&gt;`.
* `runDialog` waits until the main window is closed.
* Anything your program prints while it is running as a function does not appear
  in the terminal: it is used by `<input>`, or ends up in `answerText`.
* `addFunction` needs Linux.

The examples were tested with GTK 3 gtkdialog, with `dash` as `/bin/sh`.
