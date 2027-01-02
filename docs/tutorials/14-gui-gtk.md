# Windows with GTK

This tutorial follows [Windows with gtkdialog](13-gui-gtkdialog.md). It makes a
window directly with GTK 3, which stays open while your program reacts to what
happens in it. The ideas of widgets and timers come from the Nim library
[NiGui](https://github.com/simonkrauter/NiGui).

## 1. The ideas

Your program builds a window, then goes round a loop: wait for the next event,
and act on it. There are no callbacks, so everything the program remembers is in
ordinary variables.

| What you want | Function in `Standard.GUI.Gtk` |
|---|---|
| permission to use the screen | `acquireGui`, `releaseGui` |
| make and close the window | `openWindow`, `closeWindow` |
| add widgets | `addLabel`, `addButton`, `addTextBox`, `addCheckBox` |
| put widgets side by side | `beginRow`, `endRow` |
| change a widget | `setText`, `setChecked`, `setEnabled` |
| read a widget | `textOf`, `isChecked` |
| timers | `startTimer`, `stopTimer` |
| wait for something to happen | `nextEvent` |

An event is one of three things:

* `Clicked`: a button was pressed, or a checkbox was changed by the user.
* `Ticked`: a timer went off.
* `Closed`: the window has gone.

A `Widget` is only a number, so keeping one after the window has closed does no
harm: the functions ignore it.

## 2. How to build the examples

You need a C compiler and the GTK 3 development files. On EasyOS, load the devx
SFS. On Debian, install `libgtk-3-dev`. The compiler adds the GTK libraries by
itself.

In the `austral-c` directory:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/GUI/Gtk.aui,$S/GUI/Gtk.aum"

Then, for a program saved as `Hello.aum`:

    ./austral-c compile $LIBS Hello.aum --entrypoint=Hello:main --output=hello
    ./hello

## 3. A first window

<!-- file: Hello.aum -->
```ada
import Standard.GUI.Gtk (
    GuiCapability,
    Event,
    Clicked,
    Ticked,
    Closed,
    acquireGui,
    releaseGui,
    openWindow,
    nextEvent,
    Widget,
    Timer,
    addLabel,
    addButton
)

generic [R: Region]
function run(gui: &![GuiCapability, R]): Unit
    let message: Widget := addLabel(&~gui, "Hello from Austral!")
    let quit: Widget := addButton(&~gui, "Quit")

    var running: Bool := true
    while running do
        case nextEvent(&~gui) of
            when Clicked(widget: Widget) do
                running := widget.number /= quit.number
            when Ticked(timer: Timer) do
                skip
            when Closed do
                running := false
        end case
    end while
    return nil
end run

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var gui: GuiCapability := acquireGui(&!myRoot)
    if openWindow(&!gui, "Hello", 200, 80) then
        run(&!gui)
    else
        printLn("There is no display.")
    end if
    releaseGui(gui)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

`widget.number` says which widget was pressed. Compare it with the number of
each widget you care about. `case` insists that you deal with all three kinds of
event, even `Ticked` in a program with no timer.

## 4. Widgets, rows and a timer

Tick the box to enable the text box. "Greet me" copies the name into the label
at the top, and prints it in the terminal. The clock changes every second.

<!-- file: Window.aum -->
```ada
import Standard.ByteString (
    ByteString,
    asSpan,
    destroyByteString
)
import Standard.GUI.Gtk (
    GuiCapability,
    Widget,
    Timer,
    Event,
    Clicked,
    Ticked,
    Closed,
    acquireGui,
    releaseGui,
    openWindow,
    addLabel,
    addButton,
    addTextBox,
    addCheckBox,
    isChecked,
    setEnabled,
    beginRow,
    endRow,
    setText,
    textOf,
    startTimer,
    stopTimer,
    nextEvent,
    closeWindow
)

generic [R: Region]
function show(gui: &![GuiCapability, R]): Unit
    let greeting: Widget := addLabel(&~gui, "What is your name?")
    let box: Widget := addCheckBox(&~gui, "Tick to type a name")
    let name: Widget := addTextBox(&~gui, "Fred")
    setEnabled(&~gui, name, false)
    let greet: Widget := addButton(&~gui, "Greet me")
    let clock: Widget := addLabel(&~gui, "tick")
    beginRow(&~gui)
    let stop: Widget := addButton(&~gui, "Stop the clock")
    let quit: Widget := addButton(&~gui, "Quit")
    endRow(&~gui)
    let timer: Timer := startTimer(&~gui, 1000)

    -- The program's state is just ordinary variables.
    var ticked: Bool := true
    var running: Bool := true
    while running do
        case nextEvent(&~gui) of
            when Clicked(widget: Widget) do
                if widget.number = greet.number then
                    let text: ByteString := textOf(&~gui, name)
                    printLn(asSpan(&text))
                    let shown: Bool := setText(&~gui, greeting, asSpan(&text))
                    destroyByteString(text)
                else if widget.number = box.number then
                    let wanted: Bool := isChecked(&~gui, box)
                    setEnabled(&~gui, name, wanted)
                else if widget.number = stop.number then
                    stopTimer(&~gui, timer)
                else if widget.number = quit.number then
                    running := false
                end if
            when Ticked(timer as which: Timer) do
                ticked := not ticked
                if ticked then
                    let shown: Bool := setText(&~gui, clock, "tick")
                else
                    let shown: Bool := setText(&~gui, clock, "tock")
                end if
            when Closed do
                running := false
        end case
    end while
    closeWindow(gui)
    return nil
end show

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var gui: GuiCapability := acquireGui(&!myRoot)
    if openWindow(&!gui, "Austral", 300, 200) then
        show(&!gui)
    else
        printLn("There is no display.")
    end if
    releaseGui(gui)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Things to notice:

* A widget is added below the one before, except between `beginRow` and
  `endRow`.
* `textOf` gives you a `ByteString`, which you must destroy.
* A slow program does not collect a backlog of ticks: each timer has at most one
  waiting.

## 5. Try breaking it

* In `Hello.aum`, delete the `when Closed` branch. The program will not compile.
* In `Window.aum`, delete `destroyByteString(text)`. It will not compile either.
* Delete `releaseGui(gui)`. Nor will this.

## 6. gtkdialog or GTK?

Use [gtkdialog](13-gui-gtkdialog.md) for a form which is filled in and closed,
especially if you already have the XML. Use this module when the window must
change while it is open, or needs a timer.

## 7. What it cannot do yet

One window only, no menus, lists, images or multi-line text, no choice of widget
sizes, and rows cannot be nested. GTK 3 only: GTK 2 and GTK 4 are not
supported.

The module was tested with GTK 3 on a virtual display.
