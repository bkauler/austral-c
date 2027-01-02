# The austral-c Standard Library

Every module of the library in `standard/src`, and what each function does.
The words built into the language, such as `print`, `printLn` and `abort`, need no
`import`: see the [language specification](../austral-c/spec.md).

## Using a module

1. Name what you use in an `import` at the top of your program:
   `import Standard.Text (find, trim)`.
2. Give the compiler the module's files, and those of the modules it needs,
   before your own. Each section lists them, in the right order:

       austral-c compile <library files> Prog.aum --entrypoint=Prog:main --output=prog

A type which is **linear** must be used exactly once: what you open you must
close, and what you create you must destroy. The compiler checks this.

## Modules

| Module | What it is for |
|---|---|
| [Standard.Bounded](#Standard-Bounded) | The smallest and largest value of a type, such as a number type. |
| [Standard.Box](#Standard-Box) | This module implements the Box type, a linear pointer to a single object in the heap. |
| [Standard.Buffer](#Standard-Buffer) | This module implements the Buffer type, a linear, resizable, heap-allocated buffer. |
| [Standard.ByteString](#Standard-ByteString) | This module implements the ByteString type, a linear, heap-allocated byte string type. |
| [Standard.Equality](#Standard-Equality) | Type classes for representing partial and total equivalence relations. |
| [Standard.GUI.Gtk](#Standard-GUI-Gtk) | A window with widgets and timers, using GTK 3. |
| [Standard.GUI.Gtkdialog](#Standard-GUI-Gtkdialog) | Windows made with gtkdialog, which must be installed. |
| [Standard.IO](#Standard-IO) | Capabilities and type classes for input/output. |
| [Standard.IO.File](#Standard-IO-File) | Reading and writing files. |
| [Standard.IO.Filesystem](#Standard-IO-Filesystem) | Directories, file details, and the reason something failed. |
| [Standard.IO.Serial](#Standard-IO-Serial) | Serial ports, such as /dev/ttyS0 or /dev/ttyUSB0, for talking to modems, microcontrollers and other devices. |
| [Standard.IO.Terminal](#Standard-IO-Terminal) | Terminal input/output. |
| [Standard.Order](#Standard-Order) | Type classes for representing partial and total ordering relations. |
| [Standard.Process](#Standard-Process) | Run another program with a list of arguments. |
| [Standard.Regex](#Standard-Regex) | Regular expressions over bytes. |
| [Standard.StringBuilder](#Standard-StringBuilder) | Build a ByteString piece by piece: add bytes and strings, then finalize. |
| [Standard.Table](#Standard-Table) | A hashtable: values of any one type, looked up by a text key. |
| [Standard.Text](#Standard-Text) | Text functions. |
| [Standard.Thread](#Standard-Thread) | Threads and mutexes, over the C library's pthreads. |
| [Standard.Tuples](#Standard-Tuples) | Ready-made records which hold two to six values of any types. |
| [Standard.Utf8](#Standard-Utf8) | UTF-8 text. |

<a id="Standard-Bounded"></a>

## Standard.Bounded

The smallest and largest value of a type, such as a number type.

**Files**, in `standard/src`, in this order:

    Bounded.aui,Bounded.aum

### Types in Standard.Bounded

<a id="Standard-Bounded-Bounded"></a>

#### Bounded

```austral
typeclass Bounded(A: Type)
    method minBound(): A

    method maxBound(): A
end Bounded
```

Types with a smallest and a largest value: minBound() and maxBound(). The type
wanted is taken from where the result goes:

    let top: Int32 := maxBound()

**Instances:** `Bounded(Bool)`, `Bounded(Nat8)`, `Bounded(Nat16)`, `Bounded(Nat32)`, `Bounded(Nat64)`, `Bounded(Int8)`, `Bounded(Int16)`, `Bounded(Int32)`, `Bounded(Int64)`, `Bounded(Index)`

<a id="Standard-Box"></a>

## Standard.Box

This module implements the Box type, a linear pointer to a single object in the
heap.

**Files**, in `standard/src`, in this order:

    Box.aui,Box.aum

**Functions:** [boxSwap](#Standard-Box-boxSwap), [makeBox](#Standard-Box-makeBox), [readFree](#Standard-Box-readFree), [storeFree](#Standard-Box-storeFree), [unbox](#Standard-Box-unbox), [unboxReadRef](#Standard-Box-unboxReadRef)

### Types in Standard.Box

<a id="Standard-Box-Box"></a>

#### Box

```austral
type Box[T: Type]: Linear
```

A box is a linear pointer to an object in the heap.

### Functions in Standard.Box

<a id="Standard-Box-boxSwap"></a>

#### boxSwap

```austral
generic [T: Type, R: Region]
function boxSwap(boxref: &![Box[T], R], new: T): T
```

Store a new value in the box, returning the old one.

<a id="Standard-Box-makeBox"></a>

#### makeBox

```austral
generic [T: Type]
function makeBox(val: T): Either[Box[T], T]
```

Allocate a box and put the given value inside.

If allocation fails, returns the value in order to prevent leaks.

<a id="Standard-Box-readFree"></a>

#### readFree

```austral
generic [T: Free, R: Region]
function readFree(boxref: &[Box[T], R]): T
```

If the box contains a free value, load that value through a reference to the
box.

<a id="Standard-Box-storeFree"></a>

#### storeFree

```austral
generic [T: Free, R: Region]
function storeFree(boxref: &![Box[T], R], value: T): Unit
```

If the box contains a free value, store a new value through a mutable
reference to the box, discarding the old one.

<a id="Standard-Box-unbox"></a>

#### unbox

```austral
generic [T: Type]
function unbox(box: Box[T]): T
```

Deallocate the box and return its contents.

<a id="Standard-Box-unboxReadRef"></a>

#### unboxReadRef

```austral
generic [T: Type, R: Region]
function unboxReadRef(ref: &[Box[T], R]): &[T, R]
```

Given a reference to a box, return a reference to its contents.

<a id="Standard-Buffer"></a>

## Standard.Buffer

This module implements the Buffer type, a linear, resizable, heap-allocated buffer.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum

**Functions:** [allocateEmpty](#Standard-Buffer-allocateEmpty), [destroyEmpty](#Standard-Buffer-destroyEmpty), [destroyFree](#Standard-Buffer-destroyFree), [fill](#Standard-Buffer-fill), [getSpan](#Standard-Buffer-getSpan), [getSpanMut](#Standard-Buffer-getSpanMut), [initialize](#Standard-Buffer-initialize), [inPlaceMap](#Standard-Buffer-inPlaceMap), [insert](#Standard-Buffer-insert), [insertBack](#Standard-Buffer-insertBack), [insertFront](#Standard-Buffer-insertFront), [length](#Standard-Buffer-length), [map](#Standard-Buffer-map), [nth](#Standard-Buffer-nth), [remove](#Standard-Buffer-remove), [removeFirst](#Standard-Buffer-removeFirst), [removeLast](#Standard-Buffer-removeLast), [reverse](#Standard-Buffer-reverse), [safeAllocateEmpty](#Standard-Buffer-safeAllocateEmpty), [safeInitialize](#Standard-Buffer-safeInitialize), [storeNth](#Standard-Buffer-storeNth), [swapIndex](#Standard-Buffer-swapIndex), [swapNth](#Standard-Buffer-swapNth), [swapTransform](#Standard-Buffer-swapTransform)

### Types in Standard.Buffer

<a id="Standard-Buffer-Buffer"></a>

#### Buffer

```austral
type Buffer[T: Type]: Linear
```

The buffer type.

### Functions in Standard.Buffer

<a id="Standard-Buffer-allocateEmpty"></a>

#### allocateEmpty

```austral
generic [T: Type]
function allocateEmpty(): Buffer[T]
```

Allocates an empty buffer. Aborts on allocation failure.

<a id="Standard-Buffer-destroyEmpty"></a>

#### destroyEmpty

```austral
generic [T: Type]
function destroyEmpty(buffer: Buffer[T]): Unit
```

Destroy an empty buffer.

<a id="Standard-Buffer-destroyFree"></a>

#### destroyFree

```austral
generic [T: Free]
function destroyFree(buffer: Buffer[T]): Unit
```

Deallocate a buffer with Free elements.

<a id="Standard-Buffer-fill"></a>

#### fill

```austral
generic [T: Free, R: Region]
function fill(buf: &![Buffer[T], R], element: T): Unit
```

Store `element` in every position of `buf`.

<a id="Standard-Buffer-getSpan"></a>

#### getSpan

```austral
generic [T: Type, R: Region]
function getSpan(buf: &[Buffer[T], R], start: Index, final: Index): Span[T, R]
```

Get a span from the buffer.

<a id="Standard-Buffer-getSpanMut"></a>

#### getSpanMut

```austral
generic [T: Type, R: Region]
function getSpanMut(buf: &![Buffer[T], R], start: Index, final: Index): Span![T, R]
```

Get a mutable span from the buffer.

<a id="Standard-Buffer-initialize"></a>

#### initialize

```austral
generic [T: Free]
function initialize(size: Index, initialElement: T): Buffer[T]
```

Create a buffer of the given size, filling all slots with copies of the given
initial element.

The contained type has to be Free so it can be copied any number of times.

Aborts on allocation failure.

<a id="Standard-Buffer-inPlaceMap"></a>

#### inPlaceMap

```austral
generic [T: Type, R: Region]
function inPlaceMap(buf: &![Buffer[T], R], fn: Fn[T, T]): Unit
```

Iterate over each element in the buffer, transforming it through `fn`, and
store the result in place. Like `swapTransform` applied to the whole
buffer.

<a id="Standard-Buffer-insert"></a>

#### insert

```austral
generic [T: Type, R: Region]
function insert(buf: &![Buffer[T], R], pos: Index, element: T): Unit
```

Insert an element into the buffer in the given position, resizing if
needed. Aborts on allocation failure.

Range for `pos` is from 0 to the length of the buffer.

<a id="Standard-Buffer-insertBack"></a>

#### insertBack

```austral
generic [T: Type, R: Region]
function insertBack(buf: &![Buffer[T], R], element: T): Unit
```

Insert the given element at the end of the buffer and resizing if needed.
Aborts on allocation failure.

<a id="Standard-Buffer-insertFront"></a>

#### insertFront

```austral
generic [T: Type, R: Region]
function insertFront(buf: &![Buffer[T], R], element: T): Unit
```

Insert the given element at the zeroth position of the buffer, pushing
everything to the right and resizing if needed. Aborts on allocation
failure.

<a id="Standard-Buffer-length"></a>

#### length

```austral
generic [T: Type, R: Region]
function length(buf: &[Buffer[T], R]): Index
```

Return the length of the buffer.

<a id="Standard-Buffer-map"></a>

#### map

```austral
generic [T: Type, U: Type]
function map(buf: Buffer[T], fn: Fn[T, U]): Buffer[U]
```

Consumes the buffer and returns a new buffer of the same length, whose
elements are the result of applying `fn` to the element from `buf` with the
same index.

<a id="Standard-Buffer-nth"></a>

#### nth

```austral
generic [T: Free, R: Region]
function nth(buf: &[Buffer[T], R], pos: Index): T
```

Return the nth element of `buf`.

<a id="Standard-Buffer-remove"></a>

#### remove

```austral
generic [T: Type, R: Region]
function remove(buf: &![Buffer[T], R], pos: Index): T
```

Remove the element from the given position in the buffer, and return it.

<a id="Standard-Buffer-removeFirst"></a>

#### removeFirst

```austral
generic [T: Type, R: Region]
function removeFirst(buf: &![Buffer[T], R]): T
```

Remove the first element from the buffer and return it.

<a id="Standard-Buffer-removeLast"></a>

#### removeLast

```austral
generic [T: Type, R: Region]
function removeLast(buf: &![Buffer[T], R]): T
```

Remove the last element from the buffer and return it.

<a id="Standard-Buffer-reverse"></a>

#### reverse

```austral
generic [T: Type, R: Region]
function reverse(buf: &![Buffer[T], R]): Unit
```

Reverse the buffer in place.

<a id="Standard-Buffer-safeAllocateEmpty"></a>

#### safeAllocateEmpty

```austral
generic [T: Type]
function safeAllocateEmpty(): Option[Buffer[T]]
```

Allocates an empty buffer. Returns `None` on allocation
failure.

<a id="Standard-Buffer-safeInitialize"></a>

#### safeInitialize

```austral
generic [T: Free]
function safeInitialize(size: Index, initialElement: T): Option[Buffer[T]]
```

Like `initialize`, but returns `None` on allocation failure.

<a id="Standard-Buffer-storeNth"></a>

#### storeNth

```austral
generic [T: Free, R: Region]
function storeNth(buf: &![Buffer[T], R], pos: Index, element: T): Unit
```

Store `element` in the given position of `buf`.

<a id="Standard-Buffer-swapIndex"></a>

#### swapIndex

```austral
generic [T: Type, R: Region]
function swapIndex(buf: &![Buffer[T], R], a: Index, b: Index): Unit
```

Swap two elements in the given buffer by their indices.

<a id="Standard-Buffer-swapNth"></a>

#### swapNth

```austral
generic [T: Type, R: Region]
function swapNth(buf: &![Buffer[T], R], pos: Index, element: T): T
```

Store `element` in the given position of `buf`, and return the element
that was previously there.

<a id="Standard-Buffer-swapTransform"></a>

#### swapTransform

```austral
generic [T: Type, R: Region]
function swapTransform(buf: &![Buffer[T], R], pos: Index, fn: Fn[T, T]): Unit
```

Take the element at `pos`, transform it through `fn`, and store the result
in place.

<a id="Standard-ByteString"></a>

## Standard.ByteString

This module implements the ByteString type, a linear, heap-allocated byte string
type.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum

**Functions:** [asSpan](#Standard-ByteString-asSpan), [destroyByteString](#Standard-ByteString-destroyByteString), [fromByteBuffer](#Standard-ByteString-fromByteBuffer), [fromLiteral](#Standard-ByteString-fromLiteral), [getSpan](#Standard-ByteString-getSpan), [getSpanMut](#Standard-ByteString-getSpanMut), [length](#Standard-ByteString-length), [makeByteString](#Standard-ByteString-makeByteString), [makeEmpty](#Standard-ByteString-makeEmpty), [nth](#Standard-ByteString-nth), [storeNth](#Standard-ByteString-storeNth)

### Types in Standard.ByteString

<a id="Standard-ByteString-ByteString"></a>

#### ByteString

```austral
type ByteString: Linear
```

A string of bytes, held on the heap. It is linear: destroy it with
destroyByteString.

### Functions in Standard.ByteString

<a id="Standard-ByteString-asSpan"></a>

#### asSpan

```austral
generic [R: Region]
function asSpan(string: &[ByteString, R]): Span[Nat8, R]
```

Get a span of the whole string. Unlike getSpan, this works when the string
is empty.

<a id="Standard-ByteString-destroyByteString"></a>

#### destroyByteString

```austral
function destroyByteString(str: ByteString): Unit
```

Deallocate a string.

<a id="Standard-ByteString-fromByteBuffer"></a>

#### fromByteBuffer

```austral
function fromByteBuffer(buffer: Buffer[Nat8]): ByteString
```

Turn a byte buffer into a string.

<a id="Standard-ByteString-fromLiteral"></a>

#### fromLiteral

```austral
function fromLiteral(arr: Span[Nat8, Static]): ByteString
```

Allocate and return a string from a string literal.

<a id="Standard-ByteString-getSpan"></a>

#### getSpan

```austral
generic [R: Region]
function getSpan(string: &[ByteString, R], start: Index, final: Index): Span[Nat8, R]
```

Get a span from the string.

<a id="Standard-ByteString-getSpanMut"></a>

#### getSpanMut

```austral
generic [R: Region]
function getSpanMut(string: &![ByteString, R], start: Index, final: Index): Span![Nat8, R]
```

Get a mutable span from the string.

<a id="Standard-ByteString-length"></a>

#### length

```austral
generic [R: Region]
function length(string: &[ByteString, R]): Index
```

Return the length of the string.

<a id="Standard-ByteString-makeByteString"></a>

#### makeByteString

```austral
function makeByteString(size: Index, initial: Nat8): ByteString
```

Allocate and return a string with the given size, where all bytes have
the value of `initial`.

<a id="Standard-ByteString-makeEmpty"></a>

#### makeEmpty

```austral
function makeEmpty(): ByteString
```

Allocate and return an empty string.

<a id="Standard-ByteString-nth"></a>

#### nth

```austral
generic [R: Region]
function nth(string: &[ByteString, R], pos: Index): Nat8
```

Return the nth byte of the string.

<a id="Standard-ByteString-storeNth"></a>

#### storeNth

```austral
generic [R: Region]
function storeNth(string: &![ByteString, R], pos: Index, byte: Nat8): Unit
```

Write a byte to the given position in the string.

<a id="Standard-Equality"></a>

## Standard.Equality

Type classes for representing partial and total equivalence relations.

**Files**, in `standard/src`, in this order:

    Equality.aui,Equality.aum

### Types in Standard.Equality

<a id="Standard-Equality-PartialEquality"></a>

#### PartialEquality

```austral
typeclass PartialEquality(T: Type)
    generic [R: Region, S: Region]
    method partialEq(a: &[T, R], b: &[T, S]): Bool
end PartialEquality
```

Represents a partial equivalence relation, that is, a total equivalence
relation that is non-reflexive.

<a id="Standard-Equality-Equality"></a>

#### Equality

```austral
typeclass Equality(T: Type)
    generic [R: Region, S: Region]
    method equal(a: &[T, R], b: &[T, S]): Bool
end Equality
```

Represents a total equivalence relation.

**Instances:** `PartialEquality(Unit)`, `Equality(Unit)`

<a id="Standard-GUI-Gtk"></a>

## Standard.GUI.Gtk

A window with widgets and timers, using GTK 3. Your program asks for the next
event and acts on it, so its state stays in ordinary variables. The GTK
development files must be installed to compile a program which uses this.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    StringBuilder.aui,StringBuilder.aum
    GUI/Gtk.aui,GUI/Gtk.aum

**Functions:** [acquireGui](#Standard-GUI-Gtk-acquireGui), [addButton](#Standard-GUI-Gtk-addButton), [addCheckBox](#Standard-GUI-Gtk-addCheckBox), [addLabel](#Standard-GUI-Gtk-addLabel), [addTextBox](#Standard-GUI-Gtk-addTextBox), [beginRow](#Standard-GUI-Gtk-beginRow), [closeWindow](#Standard-GUI-Gtk-closeWindow), [endRow](#Standard-GUI-Gtk-endRow), [isChecked](#Standard-GUI-Gtk-isChecked), [nextEvent](#Standard-GUI-Gtk-nextEvent), [openWindow](#Standard-GUI-Gtk-openWindow), [releaseGui](#Standard-GUI-Gtk-releaseGui), [setChecked](#Standard-GUI-Gtk-setChecked), [setEnabled](#Standard-GUI-Gtk-setEnabled), [setText](#Standard-GUI-Gtk-setText), [startTimer](#Standard-GUI-Gtk-startTimer), [stopTimer](#Standard-GUI-Gtk-stopTimer), [textOf](#Standard-GUI-Gtk-textOf)

### Types in Standard.GUI.Gtk

<a id="Standard-GUI-Gtk-GuiCapability"></a>

#### GuiCapability

```austral
type GuiCapability: Linear
```

Permission to use the screen.

<a id="Standard-GUI-Gtk-Widget"></a>

#### Widget

```austral
record Widget: Free
    number: Int32
end Widget
```

A label, button, checkbox or text box in the window.

<a id="Standard-GUI-Gtk-Timer"></a>

#### Timer

```austral
record Timer: Free
    number: Int32
end Timer
```

A repeating timer.

<a id="Standard-GUI-Gtk-Event"></a>

#### Event

```austral
union Event: Free
    case Clicked
        widget: Widget
    case Ticked
        timer: Timer
    case Closed
end Event
```

Something which happened.

### Functions in Standard.GUI.Gtk

<a id="Standard-GUI-Gtk-acquireGui"></a>

#### acquireGui

```austral
generic [R: Region]
function acquireGui(root: &![RootCapability, R]): GuiCapability
```

Get permission to use the screen.

<a id="Standard-GUI-Gtk-addButton"></a>

#### addButton

```austral
generic [R: Region, T: Region]
function addButton(gui: &![GuiCapability, R], text: Span[Nat8, T]): Widget
```

Add a button. Pressing it gives a Clicked event.

<a id="Standard-GUI-Gtk-addCheckBox"></a>

#### addCheckBox

```austral
generic [R: Region, T: Region]
function addCheckBox(gui: &![GuiCapability, R], text: Span[Nat8, T]): Widget
```

Add a checkbox, not ticked. Ticking or unticking it gives a Clicked event.

<a id="Standard-GUI-Gtk-addLabel"></a>

#### addLabel

```austral
generic [R: Region, T: Region]
function addLabel(gui: &![GuiCapability, R], text: Span[Nat8, T]): Widget
```

Add a line of text.

<a id="Standard-GUI-Gtk-addTextBox"></a>

#### addTextBox

```austral
generic [R: Region, T: Region]
function addTextBox(gui: &![GuiCapability, R], text: Span[Nat8, T]): Widget
```

Add a one-line text box, holding `text` to start with.

<a id="Standard-GUI-Gtk-beginRow"></a>

#### beginRow

```austral
generic [R: Region]
function beginRow(gui: &![GuiCapability, R]): Unit
```

Widgets added from now until endRow go side by side. Rows cannot be nested.

<a id="Standard-GUI-Gtk-closeWindow"></a>

#### closeWindow

```austral
generic [R: Region]
function closeWindow(gui: &![GuiCapability, R]): Unit
```

Close the window and stop its timers.

<a id="Standard-GUI-Gtk-endRow"></a>

#### endRow

```austral
generic [R: Region]
function endRow(gui: &![GuiCapability, R]): Unit
```

Finish a row.

<a id="Standard-GUI-Gtk-isChecked"></a>

#### isChecked

```austral
generic [R: Region]
function isChecked(gui: &![GuiCapability, R], widget: Widget): Bool
```

Is a checkbox ticked? False for other widgets.

<a id="Standard-GUI-Gtk-nextEvent"></a>

#### nextEvent

```austral
generic [R: Region]
function nextEvent(gui: &![GuiCapability, R]): Event
```

Show the window and wait for something to happen. Closed means the window has
gone.

<a id="Standard-GUI-Gtk-openWindow"></a>

#### openWindow

```austral
generic [R: Region, T: Region]
function openWindow(gui: &![GuiCapability, R], title: Span[Nat8, T], width: Int32, height: Int32): Bool
```

Make the window. False if there is no display, or there is already a window.
Widgets are stacked from the top in the order you add them, except inside a
row.

<a id="Standard-GUI-Gtk-releaseGui"></a>

#### releaseGui

```austral
function releaseGui(gui: GuiCapability): Unit
```

Give up permission to use the screen. Closes the window if it is open.

<a id="Standard-GUI-Gtk-setChecked"></a>

#### setChecked

```austral
generic [R: Region]
function setChecked(gui: &![GuiCapability, R], widget: Widget, checked: Bool): Unit
```

Tick or untick a checkbox. This does not give an event.

<a id="Standard-GUI-Gtk-setEnabled"></a>

#### setEnabled

```austral
generic [R: Region]
function setEnabled(gui: &![GuiCapability, R], widget: Widget, enabled: Bool): Unit
```

A disabled widget is greyed out and does not respond.

<a id="Standard-GUI-Gtk-setText"></a>

#### setText

```austral
generic [R: Region, T: Region]
function setText(gui: &![GuiCapability, R], widget: Widget, text: Span[Nat8, T]): Bool
```

Change the words of a label, button, checkbox or text box. False if it has gone.

<a id="Standard-GUI-Gtk-startTimer"></a>

#### startTimer

```austral
generic [R: Region]
function startTimer(gui: &![GuiCapability, R], milliseconds: Int32): Timer
```

Start a timer which gives a Ticked event every so many milliseconds.

<a id="Standard-GUI-Gtk-stopTimer"></a>

#### stopTimer

```austral
generic [R: Region]
function stopTimer(gui: &![GuiCapability, R], timer: Timer): Unit
```

Stop a timer.

<a id="Standard-GUI-Gtk-textOf"></a>

#### textOf

```austral
generic [R: Region]
function textOf(gui: &![GuiCapability, R], widget: Widget): ByteString
```

What is in a text box. Empty for other widgets, or once the window is closed.

<a id="Standard-GUI-Gtkdialog"></a>

## Standard.GUI.Gtkdialog

Windows made with gtkdialog, which must be installed. You describe them in
XML, as in a shell script, and get back the values of the widgets.

    window XML       a program variable, as in a script: "DLG_HELP1"
    <action>         any command, and any name you give to addFunction
    returned values  read with answerValue

See https://github.com/puppylinux-woof-CE/gtkdialog/tree/master/doc for the
XML. Unix-like systems only, and addFunction needs Linux.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    Process.aui,Process.aum
    IO/IO.aui,IO/IO.aum
    StringBuilder.aui,StringBuilder.aum
    IO/File.aui,IO/File.aum
    IO/Filesystem.aui,IO/Filesystem.aum
    GUI/Gtkdialog.aui,GUI/Gtkdialog.aum

**Functions:** [addFunction](#Standard-GUI-Gtkdialog-addFunction), [addWindow](#Standard-GUI-Gtkdialog-addWindow), [answerText](#Standard-GUI-Gtkdialog-answerText), [answerValue](#Standard-GUI-Gtkdialog-answerValue), [calledAs](#Standard-GUI-Gtkdialog-calledAs), [destroyAnswer](#Standard-GUI-Gtkdialog-destroyAnswer), [makeDialog](#Standard-GUI-Gtkdialog-makeDialog), [makeDialogFor](#Standard-GUI-Gtkdialog-makeDialogFor), [runDialog](#Standard-GUI-Gtkdialog-runDialog)

### Types in Standard.GUI.Gtkdialog

<a id="Standard-GUI-Gtkdialog-Dialog"></a>

#### Dialog

```austral
type Dialog: Linear
```

A dialog being prepared. It is linear: runDialog uses it up.

<a id="Standard-GUI-Gtkdialog-Answer"></a>

#### Answer

```austral
type Answer: Linear
```

What gtkdialog printed when its main window closed. It is linear: destroy it
with destroyAnswer.

### Functions in Standard.GUI.Gtkdialog

<a id="Standard-GUI-Gtkdialog-addFunction"></a>

#### addFunction

```austral
generic [R: Region, N: Region]
function addFunction(dialog: &![Dialog, R], name: Span[Nat8, N]): Unit
```

Let actions call your program by a name: \<action>test_func param1</action>
runs this program again with "test_func" and "param1" as its arguments. Test
for that at the start of main with calledAs.

Use letters, digits and "\_", and a name which is not already a command.

<a id="Standard-GUI-Gtkdialog-addWindow"></a>

#### addWindow

```austral
generic [R: Region, N: Region, X: Region]
function addWindow(dialog: &![Dialog, R], name: Span[Nat8, N], xml: Span[Nat8, X]): Unit
```

Add another window, which an action can open by its name:
\<action type="launch"\>DLG_HELP1</action>

<a id="Standard-GUI-Gtkdialog-answerText"></a>

#### answerText

```austral
generic [R: Region]
function answerText(answer: &[Answer, R]): ByteString
```

Everything gtkdialog printed, one NAME="value" to a line.

<a id="Standard-GUI-Gtkdialog-answerValue"></a>

#### answerValue

```austral
generic [R: Region, N: Region]
function answerValue(answer: &[Answer, R], name: Span[Nat8, N]): Option[ByteString]
```

The value of a variable, such as "ENTRY1" or "EXIT", without its quotes. None
if gtkdialog did not report it.

<a id="Standard-GUI-Gtkdialog-calledAs"></a>

#### calledAs

```austral
generic [N: Region]
function calledAs(name: Span[Nat8, N]): Bool
```

Was this program started by an action, as the function `name`?

<a id="Standard-GUI-Gtkdialog-destroyAnswer"></a>

#### destroyAnswer

```austral
function destroyAnswer(answer: Answer): Unit
```

Free an answer when you have finished with it.

<a id="Standard-GUI-Gtkdialog-makeDialog"></a>

#### makeDialog

```austral
generic [X: Region]
function makeDialog(xml: Span[Nat8, X]): Dialog
```

A dialog whose main window is described by `xml`.

<a id="Standard-GUI-Gtkdialog-makeDialogFor"></a>

#### makeDialogFor

```austral
generic [P: Region, X: Region]
function makeDialogFor(program: Span[Nat8, P], xml: Span[Nat8, X]): Dialog
```

Like makeDialog, for a gtkdialog installed under another name, such as
"gtk3dialog".

<a id="Standard-GUI-Gtkdialog-runDialog"></a>

#### runDialog

```austral
generic [R: Region, F: Region]
function runDialog(processes: &![ProcessCapability, R], files: &![FilesystemCapability, F], dialog: Dialog): Option[Answer]
```

Show the main window and wait until it is closed. None if gtkdialog could not
be run or failed, or a function name is not allowed.

<a id="Standard-IO"></a>

## Standard.IO

Capabilities and type classes for input/output.

**Files**, in `standard/src`, in this order:

    IO/IO.aui,IO/IO.aum

**Functions:** [acquireTerminal](#Standard-IO-acquireTerminal), [releaseTerminal](#Standard-IO-releaseTerminal)

### Types in Standard.IO

<a id="Standard-IO-TerminalCapability"></a>

#### TerminalCapability

```austral
type TerminalCapability: Linear
```

Terminal access capability.

<a id="Standard-IO-ByteOutputStream"></a>

#### ByteOutputStream

```austral
typeclass ByteOutputStream(T: Type)
    generic [R: Region]
    method writeByte(stream: &![T, R], byte: Nat8): Unit
end ByteOutputStream
```

Anything that bytes can be written to, one at a time, with writeByte.

<a id="Standard-IO-ByteInputStream"></a>

#### ByteInputStream

```austral
typeclass ByteInputStream(T: Type)
    generic [R: Region]
    method readByte(stream: &![T, R]): Option[Nat8]
end ByteInputStream
```

Anything that bytes can be read from, one at a time, with readByte, which gives
None when there are no more.

### Functions in Standard.IO

<a id="Standard-IO-acquireTerminal"></a>

#### acquireTerminal

```austral
generic [R: Region]
function acquireTerminal(root: &![RootCapability, R]): TerminalCapability
```

Acquire a terminal capability from the root capability.

<a id="Standard-IO-releaseTerminal"></a>

#### releaseTerminal

```austral
function releaseTerminal(term: TerminalCapability): Unit
```

Release the terminal capability.

<a id="Standard-IO-File"></a>

## Standard.IO.File

Reading and writing files.

A path or a piece of text may be any span of bytes: a quoted string, a
command-line argument, or part of a ByteString.

**Files**, in `standard/src`, in this order:

    IO/IO.aui,IO/IO.aum
    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    StringBuilder.aui,StringBuilder.aum
    IO/File.aui,IO/File.aum

**Functions:** [acquireFilesystem](#Standard-IO-File-acquireFilesystem), [closeInput](#Standard-IO-File-closeInput), [closeOutput](#Standard-IO-File-closeOutput), [openAppend](#Standard-IO-File-openAppend), [openNew](#Standard-IO-File-openNew), [openRead](#Standard-IO-File-openRead), [openWrite](#Standard-IO-File-openWrite), [positionInput](#Standard-IO-File-positionInput), [positionOutput](#Standard-IO-File-positionOutput), [readLine](#Standard-IO-File-readLine), [releaseFilesystem](#Standard-IO-File-releaseFilesystem), [removeFile](#Standard-IO-File-removeFile), [renameFile](#Standard-IO-File-renameFile), [seekInput](#Standard-IO-File-seekInput), [seekOutput](#Standard-IO-File-seekOutput), [writeLine](#Standard-IO-File-writeLine), [writeText](#Standard-IO-File-writeText)

### Types in Standard.IO.File

<a id="Standard-IO-File-FilesystemCapability"></a>

#### FilesystemCapability

```austral
type FilesystemCapability: Linear
```

Permission to use the filesystem.

<a id="Standard-IO-File-InputFile"></a>

#### InputFile

```austral
type InputFile: Linear
```

A file open for reading.

<a id="Standard-IO-File-OutputFile"></a>

#### OutputFile

```austral
type OutputFile: Linear
```

A file open for writing.

<a id="Standard-IO-File-SeekFrom"></a>

#### SeekFrom

```austral
union SeekFrom: Free
    case FromStart
    case FromCurrent
    case FromEnd
end SeekFrom
```

Where a jump is measured from. Import FromStart, FromCurrent and FromEnd
along with SeekFrom.

### Functions in Standard.IO.File

<a id="Standard-IO-File-acquireFilesystem"></a>

#### acquireFilesystem

```austral
generic [R: Region]
function acquireFilesystem(root: &![RootCapability, R]): FilesystemCapability
```

Get permission to use the filesystem, from the root capability.

<a id="Standard-IO-File-closeInput"></a>

#### closeInput

```austral
function closeInput(file: InputFile): Bool
```

Close a file. False if any read from it failed.

<a id="Standard-IO-File-closeOutput"></a>

#### closeOutput

```austral
function closeOutput(file: OutputFile): Bool
```

Close a file. False if anything could not be written, for example because
the disk is full. Data is only known to be safely handed to the system
when this returns true.

<a id="Standard-IO-File-openAppend"></a>

#### openAppend

```austral
generic [R: Region, P: Region]
function openAppend(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Option[OutputFile]
```

Open a file for writing at its end, creating it if it does not exist.

<a id="Standard-IO-File-openNew"></a>

#### openNew

```austral
generic [R: Region, P: Region]
function openNew(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Option[OutputFile]
```

Create a file that does not yet exist, and open it for writing. None if
anything already has that name, or the file cannot be created. Checking
and creating happen in one step, so an existing file is never touched.

<a id="Standard-IO-File-openRead"></a>

#### openRead

```austral
generic [R: Region, P: Region]
function openRead(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Option[InputFile]
```

Open an existing file for reading. None if it cannot be opened, or is a
directory.

<a id="Standard-IO-File-openWrite"></a>

#### openWrite

```austral
generic [R: Region, P: Region]
function openWrite(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Option[OutputFile]
```

Create a file, or empty an existing one, and open it for writing.

<a id="Standard-IO-File-positionInput"></a>

#### positionInput

```austral
generic [R: Region]
function positionInput(file: &![InputFile, R]): Option[Int64]
```

The number of bytes before the current position.

<a id="Standard-IO-File-positionOutput"></a>

#### positionOutput

```austral
generic [R: Region]
function positionOutput(file: &![OutputFile, R]): Option[Int64]
```

The number of bytes before the current position.

<a id="Standard-IO-File-readLine"></a>

#### readLine

```austral
generic [R: Region]
function readLine(file: &![InputFile, R]): Option[ByteString]
```

Read the next line, without its newline. None at the end of the file.
The caller must destroy the string.

<a id="Standard-IO-File-releaseFilesystem"></a>

#### releaseFilesystem

```austral
function releaseFilesystem(fs: FilesystemCapability): Unit
```

Give up the permission to use the filesystem.

<a id="Standard-IO-File-removeFile"></a>

#### removeFile

```austral
generic [R: Region, P: Region]
function removeFile(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Bool
```

Delete a file or an empty directory. True on success.

<a id="Standard-IO-File-renameFile"></a>

#### renameFile

```austral
generic [R: Region, P: Region, Q: Region]
function renameFile(fs: &![FilesystemCapability, R], old: Span[Nat8, P], new: Span[Nat8, Q]): Bool
```

Rename a file, replacing any file already called `new`. True on success.

<a id="Standard-IO-File-seekInput"></a>

#### seekInput

```austral
generic [R: Region]
function seekInput(file: &![InputFile, R], origin: SeekFrom, offset: Int64): Bool
```

Jump to `offset` bytes from `origin`. A negative offset goes backwards, so
`seekInput(&!file, FromEnd(), -10)` is ten bytes before the end. False if that
would be before the start of the file.

<a id="Standard-IO-File-seekOutput"></a>

#### seekOutput

```austral
generic [R: Region]
function seekOutput(file: &![OutputFile, R], origin: SeekFrom, offset: Int64): Bool
```

Like seekInput. Writing past the end fills the gap with zero bytes. A file
opened with openAppend is always written at its end, wherever you jump.

<a id="Standard-IO-File-writeLine"></a>

#### writeLine

```austral
generic [R: Region, S: Region]
function writeLine(file: &![OutputFile, R], text: Span[Nat8, S]): Unit
```

Write text followed by a newline.

<a id="Standard-IO-File-writeText"></a>

#### writeText

```austral
generic [R: Region, S: Region]
function writeText(file: &![OutputFile, R], text: Span[Nat8, S]): Unit
```

Write text. Errors are reported by closeOutput.

**Instances:** `ByteInputStream(InputFile)`, `ByteOutputStream(OutputFile)`

<a id="Standard-IO-Filesystem"></a>

## Standard.IO.Filesystem

Directories, file details, and the reason something failed. These need the
FilesystemCapability from Standard.IO.File.

Unix-like systems only.

**Files**, in `standard/src`, in this order:

    IO/IO.aui,IO/IO.aum
    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    StringBuilder.aui,StringBuilder.aum
    IO/File.aui,IO/File.aum
    IO/Filesystem.aui,IO/Filesystem.aum

**Functions:** [changeOwner](#Standard-IO-Filesystem-changeOwner), [closeDirectory](#Standard-IO-Filesystem-closeDirectory), [copyAll](#Standard-IO-Filesystem-copyAll), [errorMessage](#Standard-IO-Filesystem-errorMessage), [fileInfo](#Standard-IO-Filesystem-fileInfo), [lastError](#Standard-IO-Filesystem-lastError), [makeDirectory](#Standard-IO-Filesystem-makeDirectory), [makeTemporaryDirectory](#Standard-IO-Filesystem-makeTemporaryDirectory), [openDirectory](#Standard-IO-Filesystem-openDirectory), [readEntry](#Standard-IO-Filesystem-readEntry), [removeDirectory](#Standard-IO-Filesystem-removeDirectory), [resizeFile](#Standard-IO-Filesystem-resizeFile), [setPermissions](#Standard-IO-Filesystem-setPermissions)

### Types in Standard.IO.Filesystem

<a id="Standard-IO-Filesystem-Directory"></a>

#### Directory

```austral
type Directory: Linear
```

A directory being listed. It is linear: close it with closeDirectory.

<a id="Standard-IO-Filesystem-FileKind"></a>

#### FileKind

```austral
union FileKind: Free
    case RegularFile
    case DirectoryFile
    case OtherFile
end FileKind
```

What sort of thing a name refers to.

<a id="Standard-IO-Filesystem-FileInfo"></a>

#### FileInfo

```austral
record FileInfo: Free
    kind: FileKind
    size: Int64
    -- When the contents last changed, in seconds since the start of 1970.
    modified: Int64
    -- The permission bits, such as #o644.
    permissions: Int32
    owner: Int64
    group: Int64
end FileInfo
```

The details of a file or directory, as returned by fileInfo.

### Functions in Standard.IO.Filesystem

<a id="Standard-IO-Filesystem-changeOwner"></a>

#### changeOwner

```austral
generic [R: Region, P: Region]
function changeOwner(fs: &![FilesystemCapability, R], path: Span[Nat8, P], owner: Int64, group: Int64): Bool
```

Set the owning user and group by number; -1 leaves one as it is. Changing the
owner normally needs root.

<a id="Standard-IO-Filesystem-closeDirectory"></a>

#### closeDirectory

```austral
function closeDirectory(directory: Directory): Bool
```

Finish listing a directory. False if the system reports a failure.

<a id="Standard-IO-Filesystem-copyAll"></a>

#### copyAll

```austral
generic [R: Region, P: Region, Q: Region]
function copyAll(fs: &![FilesystemCapability, R], source: Span[Nat8, P], target: Span[Nat8, Q]): Bool
```

Copy a file, link or directory with everything in it, as
`cp -a -T --remove-destination source target` does. `target` is the new name
itself, not a directory to put it in. Symbolic links are copied as links. A file
or link already at a target name is removed first, so nothing is written through
a link. Directories are merged. Permissions and times are kept, and the owner if
this user may. Extended attributes and hard links are not kept. If something
cannot be copied, the rest still is, and the result is False.

<a id="Standard-IO-Filesystem-errorMessage"></a>

#### errorMessage

```austral
function errorMessage(code: Int32): ByteString
```

What an error number means, such as "No such file or directory".

<a id="Standard-IO-Filesystem-fileInfo"></a>

#### fileInfo

```austral
generic [R: Region, P: Region]
function fileInfo(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Option[FileInfo]
```

The details of a file or directory. None if there is nothing there, or it
cannot be examined.

<a id="Standard-IO-Filesystem-lastError"></a>

#### lastError

```austral
function lastError(): Int32
```

The system's number for the last failure. Ask straight after a function here,
or in Standard.IO.File, says it failed: a later call can change it.

<a id="Standard-IO-Filesystem-makeDirectory"></a>

#### makeDirectory

```austral
generic [R: Region, P: Region]
function makeDirectory(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Bool
```

Make a new directory. False if it cannot, for example because the name is
already in use.

<a id="Standard-IO-Filesystem-makeTemporaryDirectory"></a>

#### makeTemporaryDirectory

```austral
generic [R: Region]
function makeTemporaryDirectory(fs: &![FilesystemCapability, R]): Option[ByteString]
```

Make a new, empty directory in /tmp which only this user can use, and return
its path. Remove it with removeDirectory when you have finished.

<a id="Standard-IO-Filesystem-openDirectory"></a>

#### openDirectory

```austral
generic [R: Region, P: Region]
function openDirectory(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Option[Directory]
```

Start listing a directory. None if it cannot be opened.

<a id="Standard-IO-Filesystem-readEntry"></a>

#### readEntry

```austral
generic [R: Region]
function readEntry(directory: &![Directory, R]): Option[ByteString]
```

The next name in the directory, or None at the end. Names come in no
particular order, without the path, and "." and ".." are left out.

<a id="Standard-IO-Filesystem-removeDirectory"></a>

#### removeDirectory

```austral
generic [R: Region, P: Region]
function removeDirectory(fs: &![FilesystemCapability, R], path: Span[Nat8, P]): Bool
```

Remove a directory, which must be empty.

<a id="Standard-IO-Filesystem-resizeFile"></a>

#### resizeFile

```austral
generic [R: Region, P: Region]
function resizeFile(fs: &![FilesystemCapability, R], path: Span[Nat8, P], size: Int64): Bool
```

Cut a file short, or extend it with zero bytes.

<a id="Standard-IO-Filesystem-setPermissions"></a>

#### setPermissions

```austral
generic [R: Region, P: Region]
function setPermissions(fs: &![FilesystemCapability, R], path: Span[Nat8, P], permissions: Int32): Bool
```

Set the permission bits, as chmod does.

<a id="Standard-IO-Serial"></a>

## Standard.IO.Serial

Serial ports, such as /dev/ttyS0 or /dev/ttyUSB0, for talking to modems,
microcontrollers and other devices.

The port is used with 8 data bits, no parity, 1 stop bit and no flow control.
Bytes pass through unchanged in both directions. Opening a port normally needs
your user to be in the `dialout` group, or root.

When a function here fails, lastError in Standard.IO.Filesystem says why.

Unix-like systems only.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    StringBuilder.aui,StringBuilder.aum
    IO/Serial.aui,IO/Serial.aum

**Functions:** [acquireSerial](#Standard-IO-Serial-acquireSerial), [closeSerial](#Standard-IO-Serial-closeSerial), [discardInput](#Standard-IO-Serial-discardInput), [openSerial](#Standard-IO-Serial-openSerial), [receiveByte](#Standard-IO-Serial-receiveByte), [receiveLine](#Standard-IO-Serial-receiveLine), [releaseSerial](#Standard-IO-Serial-releaseSerial), [sendByte](#Standard-IO-Serial-sendByte), [sendText](#Standard-IO-Serial-sendText)

### Types in Standard.IO.Serial

<a id="Standard-IO-Serial-SerialCapability"></a>

#### SerialCapability

```austral
type SerialCapability: Linear
```

Permission to use serial ports. It is linear.

<a id="Standard-IO-Serial-SerialPort"></a>

#### SerialPort

```austral
type SerialPort: Linear
```

An open port. It is linear: close it with closeSerial.

<a id="Standard-IO-Serial-Reply"></a>

#### Reply

```austral
union Reply: Linear
    case Line
        text: ByteString
    case Partial
        text: ByteString
    case TimedOut
    case Failed
end Reply
```

What receiveLine got. The text does not include the "\r" or "\n".

    Line      a whole line, which may be empty
    Partial   some bytes, but no end of line arrived: a prompt such as "> "
    TimedOut  nothing at all
    Failed    the port failed, or the other end has gone

### Functions in Standard.IO.Serial

<a id="Standard-IO-Serial-acquireSerial"></a>

#### acquireSerial

```austral
generic [R: Region]
function acquireSerial(root: &![RootCapability, R]): SerialCapability
```

Get permission to use serial ports, from the root capability.

<a id="Standard-IO-Serial-closeSerial"></a>

#### closeSerial

```austral
function closeSerial(port: SerialPort): Bool
```

Put the port's settings back as they were, and close it.

<a id="Standard-IO-Serial-discardInput"></a>

#### discardInput

```austral
generic [R: Region]
function discardInput(port: &![SerialPort, R]): Bool
```

Throw away bytes which have arrived but not been read.

<a id="Standard-IO-Serial-openSerial"></a>

#### openSerial

```austral
generic [R: Region, P: Region]
function openSerial(serial: &![SerialCapability, R], path: Span[Nat8, P], speed: Int32): Option[SerialPort]
```

Open a port at a speed of 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200
or 230400 bits per second. None if it cannot be opened, is not a serial port,
or the speed is not one of these.

<a id="Standard-IO-Serial-receiveByte"></a>

#### receiveByte

```austral
generic [R: Region]
function receiveByte(port: &![SerialPort, R], milliseconds: Int32): Option[Nat8]
```

The next byte, or None if none arrives within `milliseconds`, or the port has
failed.

<a id="Standard-IO-Serial-receiveLine"></a>

#### receiveLine

```austral
generic [R: Region]
function receiveLine(port: &![SerialPort, R], milliseconds: Int32): Reply
```

Read up to the next end of line. Gives up when nothing has arrived for
`milliseconds`. A line longer than 4096 bytes comes back in Partial pieces.

<a id="Standard-IO-Serial-releaseSerial"></a>

#### releaseSerial

```austral
function releaseSerial(serial: SerialCapability): Unit
```

Give up the permission to use serial ports.

<a id="Standard-IO-Serial-sendByte"></a>

#### sendByte

```austral
generic [R: Region]
function sendByte(port: &![SerialPort, R], byte: Nat8): Bool
```

Send one byte, such as 26 for Ctrl-Z. False if it could not be sent.

<a id="Standard-IO-Serial-sendText"></a>

#### sendText

```austral
generic [R: Region, S: Region]
function sendText(port: &![SerialPort, R], text: Span[Nat8, S]): Bool
```

Send the bytes straight away. No line ending is added: a modem expects a
command to end with "\r". False if they could not all be sent.

<a id="Standard-IO-Terminal"></a>

## Standard.IO.Terminal

Terminal input/output.

**Files**, in `standard/src`, in this order:

    IO/IO.aui,IO/IO.aum
    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    StringBuilder.aui,StringBuilder.aum
    IO/Terminal.aui,IO/Terminal.aum

**Functions:** [acquireError](#Standard-IO-Terminal-acquireError), [acquireInput](#Standard-IO-Terminal-acquireInput), [acquireOutput](#Standard-IO-Terminal-acquireOutput), [readLine](#Standard-IO-Terminal-readLine), [releaseError](#Standard-IO-Terminal-releaseError), [releaseInput](#Standard-IO-Terminal-releaseInput), [releaseOutput](#Standard-IO-Terminal-releaseOutput)

### Types in Standard.IO.Terminal

<a id="Standard-IO-Terminal-StandardOutput"></a>

#### StandardOutput

```austral
type StandardOutput: Linear
```

The standard output stream: normally the screen.

<a id="Standard-IO-Terminal-StandardError"></a>

#### StandardError

```austral
type StandardError: Linear
```

The standard error stream, for error messages.

<a id="Standard-IO-Terminal-StandardInput"></a>

#### StandardInput

```austral
type StandardInput: Linear
```

The standard input stream: normally the keyboard.

### Functions in Standard.IO.Terminal

<a id="Standard-IO-Terminal-acquireError"></a>

#### acquireError

```austral
generic [R: Region]
function acquireError(term: &![TerminalCapability, R]): StandardError
```

Get the standard error stream. Release it with releaseError.

<a id="Standard-IO-Terminal-acquireInput"></a>

#### acquireInput

```austral
generic [R: Region]
function acquireInput(term: &![TerminalCapability, R]): StandardInput
```

Get the standard input stream. Release it with releaseInput.

<a id="Standard-IO-Terminal-acquireOutput"></a>

#### acquireOutput

```austral
generic [R: Region]
function acquireOutput(term: &![TerminalCapability, R]): StandardOutput
```

Get the standard output stream. Release it with releaseOutput.

<a id="Standard-IO-Terminal-readLine"></a>

#### readLine

```austral
generic [R: Region]
function readLine(stdin: &![StandardInput, R]): ByteString
```

Read a line from the standard input.

<a id="Standard-IO-Terminal-releaseError"></a>

#### releaseError

```austral
function releaseError(stream: StandardError): Unit
```

Finish with the standard error stream.

<a id="Standard-IO-Terminal-releaseInput"></a>

#### releaseInput

```austral
function releaseInput(stream: StandardInput): Unit
```

Finish with the standard input stream.

<a id="Standard-IO-Terminal-releaseOutput"></a>

#### releaseOutput

```austral
function releaseOutput(stream: StandardOutput): Unit
```

Finish with the standard output stream.

**Instances:** `ByteOutputStream(StandardOutput)`, `ByteOutputStream(StandardError)`, `ByteInputStream(StandardInput)`

<a id="Standard-Order"></a>

## Standard.Order

Type classes for representing partial and total ordering relations.

**Files**, in `standard/src`, in this order:

    Order.aui,Order.aum

**Functions:** [equal](#Standard-Order-equal)

### Types in Standard.Order

<a id="Standard-Order-Ordering"></a>

#### Ordering

```austral
union Ordering: Free
    case LessThan
    case Equal
    case GreaterThan
end Ordering
```

Represents the result of comparing the order of two values.

<a id="Standard-Order-PartialOrdering"></a>

#### PartialOrdering

```austral
union PartialOrdering: Free
    case Comparable
        order: Ordering
    case Incomparable
end PartialOrdering
```

Represents the result of comparing two values for (partial) order.

<a id="Standard-Order-PartialOrder"></a>

#### PartialOrder

```austral
typeclass PartialOrder(T: Type)
    generic [R: Region, S: Region]
    method partialCompare(a: &[T, R], b: &[T, S]): PartialOrdering
end PartialOrder
```

Represents a partial order.

<a id="Standard-Order-TotalOrder"></a>

#### TotalOrder

```austral
typeclass TotalOrder(T: Type)
    generic [R: Region, S: Region]
    method compare(a: &[T, R], b: &[T, S]): Ordering
end TotalOrder
```

Represents a total order.

### Functions in Standard.Order

<a id="Standard-Order-equal"></a>

#### equal

```austral
generic [T: Type(TotalOrder), R: Region, S: Region]
function equal(a: &[T, R], b: &[T, S]): Bool
```

Are two values of an ordered type equal? True when compare gives Equal.

**Instances:** `PartialOrder(Nat8)`, `TotalOrder(Nat8)`

<a id="Standard-Process"></a>

## Standard.Process

Run another program with a list of arguments. There is no shell in between:
each argument reaches the program exactly as written, so spaces, `*`, `;` and
quotes have no special meaning.

The program shares this program's input, output and current directory. A name
without a `/` is looked for in the directories of PATH.

Unix-like systems only.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    Process.aui,Process.aum

**Functions:** [acquireProcesses](#Standard-Process-acquireProcesses), [addArgument](#Standard-Process-addArgument), [capture](#Standard-Process-capture), [destroyCommand](#Standard-Process-destroyCommand), [getEnvironment](#Standard-Process-getEnvironment), [makeCommand](#Standard-Process-makeCommand), [programPath](#Standard-Process-programPath), [releaseProcesses](#Standard-Process-releaseProcesses), [run](#Standard-Process-run), [setEnvironment](#Standard-Process-setEnvironment)

### Types in Standard.Process

<a id="Standard-Process-ProcessCapability"></a>

#### ProcessCapability

```austral
type ProcessCapability: Linear
```

Permission to run programs. It is linear.

<a id="Standard-Process-Command"></a>

#### Command

```austral
type Command: Linear
```

A program and its arguments. It is linear: destroy it with destroyCommand.

<a id="Standard-Process-RunResult"></a>

#### RunResult

```austral
union RunResult: Free
    case Exited
        code: Int32
    case Killed
        signal: Int32
    case NotStarted
    case Unknown
end RunResult
```

How a run ended.

A program or argument containing a zero byte cannot be passed on, so such a
command is NotStarted.

### Functions in Standard.Process

<a id="Standard-Process-acquireProcesses"></a>

#### acquireProcesses

```austral
generic [R: Region]
function acquireProcesses(root: &![RootCapability, R]): ProcessCapability
```

Get permission to run programs, from the root capability.

<a id="Standard-Process-addArgument"></a>

#### addArgument

```austral
generic [R: Region, A: Region]
function addArgument(command: &![Command, R], argument: Span[Nat8, A]): Unit
```

Add one argument to the end of the command.

<a id="Standard-Process-capture"></a>

#### capture

```austral
generic [R: Region, C: Region, O: Region]
function capture(processes: &![ProcessCapability, R], command: &[Command, C], output: &![Buffer[Nat8], O]): RunResult
```

Like `run`, but what the program writes to its standard output is added to the
end of `output` instead of being shown. It waits for the program itself, not
for anything it leaves running in the background.

<a id="Standard-Process-destroyCommand"></a>

#### destroyCommand

```austral
function destroyCommand(command: Command): Unit
```

Free a command when you have finished with it.

<a id="Standard-Process-getEnvironment"></a>

#### getEnvironment

```austral
generic [R: Region, N: Region, O: Region]
function getEnvironment(processes: &![ProcessCapability, R], name: Span[Nat8, N], value: &![Buffer[Nat8], O]): Bool
```

Add the value of one of this program's environment variables to the end of
`value`. False if there is no such variable.

<a id="Standard-Process-makeCommand"></a>

#### makeCommand

```austral
generic [P: Region]
function makeCommand(program: Span[Nat8, P]): Command
```

Start a command which will run `program`. Add its arguments with addArgument.

<a id="Standard-Process-programPath"></a>

#### programPath

```austral
generic [R: Region, O: Region]
function programPath(processes: &![ProcessCapability, R], path: &![Buffer[Nat8], O]): Bool
```

Add the full path of the running program to the end of `path`, so that it can
be run again. False if it cannot be found. Linux only.

<a id="Standard-Process-releaseProcesses"></a>

#### releaseProcesses

```austral
function releaseProcesses(processes: ProcessCapability): Unit
```

Give up the permission to run programs.

<a id="Standard-Process-run"></a>

#### run

```austral
generic [R: Region, C: Region]
function run(processes: &![ProcessCapability, R], command: &[Command, C]): RunResult
```

Run the command and wait for it to finish. A command can be run again.

<a id="Standard-Process-setEnvironment"></a>

#### setEnvironment

```austral
generic [R: Region, N: Region, V: Region]
function setEnvironment(command: &![Command, R], name: Span[Nat8, N], value: Span[Nat8, V]): Unit
```

Give the program run by `command` an environment variable, besides those it
inherits. A name containing `=`, or a zero byte in either, makes the command
NotStarted.

<a id="Standard-Regex"></a>

## Standard.Regex

Regular expressions over bytes. The pattern syntax follows tiny-regex-c
(https://github.com/kokke/tiny-regex-c); the code is new.

    .            any byte
    ^            at the start of the pattern: the start of the text
    $            at the end of the pattern: the end of the text
    x* x+ x?     zero or more, one or more, zero or one of the item x
    [abc] [a-z]  one byte from the set
    [^abc]       one byte not in the set
    \d \w \s     a digit; a letter, digit or _; a blank
    \D \W \S     the opposites
    \t \n \r     tab, newline, carriage return
    \.           a real `.`, and the same for other punctuation

There are no groups or alternatives: `(`, `)`, `|` and `{` must be escaped.

A search finds the match that starts first and, of those, the longest. It
takes time in proportion to the text times the pattern, whatever the pattern.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    Regex.aui,Regex.aum

**Functions:** [compileRegex](#Standard-Regex-compileRegex), [destroyRegex](#Standard-Regex-destroyRegex), [fullMatch](#Standard-Regex-fullMatch), [hasMatch](#Standard-Regex-hasMatch), [search](#Standard-Regex-search), [searchFrom](#Standard-Regex-searchFrom)

### Types in Standard.Regex

<a id="Standard-Regex-Regex"></a>

#### Regex

```austral
type Regex: Linear
```

A compiled pattern. It is linear: destroy it with destroyRegex.

<a id="Standard-Regex-Match"></a>

#### Match

```austral
record Match: Free
    start: Index
    stop: Index
end Match
```

Where a match is: from `start` up to, but not including, `stop`.

### Functions in Standard.Regex

<a id="Standard-Regex-compileRegex"></a>

#### compileRegex

```austral
generic [P: Region]
function compileRegex(pattern: Span[Nat8, P]): Option[Regex]
```

Compile a pattern. None if it is not a valid pattern.

<a id="Standard-Regex-destroyRegex"></a>

#### destroyRegex

```austral
function destroyRegex(regex: Regex): Unit
```

Free a compiled pattern.

<a id="Standard-Regex-fullMatch"></a>

#### fullMatch

```austral
generic [R: Region, T: Region]
function fullMatch(regex: &[Regex, R], text: Span[Nat8, T]): Bool
```

Does the pattern match the whole text?

<a id="Standard-Regex-hasMatch"></a>

#### hasMatch

```austral
generic [R: Region, T: Region]
function hasMatch(regex: &[Regex, R], text: Span[Nat8, T]): Bool
```

Is there a match anywhere in the text?

<a id="Standard-Regex-search"></a>

#### search

```austral
generic [R: Region, T: Region]
function search(regex: &[Regex, R], text: Span[Nat8, T]): Option[Match]
```

The first match in the text.

<a id="Standard-Regex-searchFrom"></a>

#### searchFrom

```austral
generic [R: Region, T: Region]
function searchFrom(regex: &[Regex, R], text: Span[Nat8, T], at: Index): Option[Match]
```

The first match that starts at or after `at`. `^` still means the start of
the whole text.

<a id="Standard-StringBuilder"></a>

## Standard.StringBuilder

Build a ByteString piece by piece: add bytes and strings, then finalize.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    StringBuilder.aui,StringBuilder.aum

**Functions:** [finalize](#Standard-StringBuilder-finalize), [makeStringBuilder](#Standard-StringBuilder-makeStringBuilder), [writeByte](#Standard-StringBuilder-writeByte), [writeString](#Standard-StringBuilder-writeString)

### Types in Standard.StringBuilder

<a id="Standard-StringBuilder-StringBuilder"></a>

#### StringBuilder

```austral
type StringBuilder: Linear
```

A string being built. It is linear: finalize turns it into a ByteString.

### Functions in Standard.StringBuilder

<a id="Standard-StringBuilder-finalize"></a>

#### finalize

```austral
function finalize(builder: StringBuilder): ByteString
```

Finish building: the StringBuilder is used up, and you get the ByteString, which
you must destroy with destroyByteString.

<a id="Standard-StringBuilder-makeStringBuilder"></a>

#### makeStringBuilder

```austral
function makeStringBuilder(): StringBuilder
```

Start with an empty string.

<a id="Standard-StringBuilder-writeByte"></a>

#### writeByte

```austral
generic [R: Region]
function writeByte(builder: &![StringBuilder, R], byte: Nat8): Unit
```

Add one byte to the end.

<a id="Standard-StringBuilder-writeString"></a>

#### writeString

```austral
generic [R: Region, S: Region]
function writeString(builder: &![StringBuilder, R], string: &[ByteString, S]): Unit
```

Add a copy of a ByteString to the end.

<a id="Standard-Table"></a>

## Standard.Table

A hashtable: values of any one type, looked up by a text key. A key is any
span of bytes: a string literal, or asSpan(&s) where s is a ByteString. The
table keeps its own copy of each key.

A table is linear, so it must be destroyed, with destroyTable or
destroyEmptyTable.

Entries are numbered from 0 to entryCount - 1, in the order their keys were
added. Removing a key moves the last entry into the gap.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    Table.aui,Table.aum

**Functions:** [destroyEmptyTable](#Standard-Table-destroyEmptyTable), [destroyTable](#Standard-Table-destroyTable), [entryCount](#Standard-Table-entryCount), [get](#Standard-Table-get), [getOr](#Standard-Table-getOr), [hasKey](#Standard-Table-hasKey), [insert](#Standard-Table-insert), [keyAt](#Standard-Table-keyAt), [makeTable](#Standard-Table-makeTable), [put](#Standard-Table-put), [remove](#Standard-Table-remove), [valueAt](#Standard-Table-valueAt)

### Types in Standard.Table

<a id="Standard-Table-Table"></a>

#### Table

```austral
type Table[V: Type]: Linear
```

A hashtable with text keys and values of type V.

### Functions in Standard.Table

<a id="Standard-Table-destroyEmptyTable"></a>

#### destroyEmptyTable

```austral
generic [V: Type]
function destroyEmptyTable(table: Table[V]): Unit
```

Destroy a table that has no entries, whatever its value type. Aborts if it
has any. Use `remove` to empty a table of linear values first.

<a id="Standard-Table-destroyTable"></a>

#### destroyTable

```austral
generic [V: Free]
function destroyTable(table: Table[V]): Unit
```

Destroy a table whose values are simple ones, such as numbers.

<a id="Standard-Table-entryCount"></a>

#### entryCount

```austral
generic [V: Type, R: Region]
function entryCount(table: &[Table[V], R]): Index
```

How many entries the table has.

<a id="Standard-Table-get"></a>

#### get

```austral
generic [V: Free, R: Region, K: Region]
function get(table: &[Table[V], R], key: Span[Nat8, K]): Option[V]
```

A copy of the value for a key, or None.

<a id="Standard-Table-getOr"></a>

#### getOr

```austral
generic [V: Free, R: Region, K: Region]
function getOr(table: &[Table[V], R], key: Span[Nat8, K], other: V): V
```

A copy of the value for a key, or `other` if the key is not there.

<a id="Standard-Table-hasKey"></a>

#### hasKey

```austral
generic [V: Type, R: Region, K: Region]
function hasKey(table: &[Table[V], R], key: Span[Nat8, K]): Bool
```

Is the key in the table?

<a id="Standard-Table-insert"></a>

#### insert

```austral
generic [V: Type, R: Region, K: Region]
function insert(table: &![Table[V], R], key: Span[Nat8, K], value: V): Option[V]
```

Like `put`, for any value type: the old value, if there was one, is returned.

<a id="Standard-Table-keyAt"></a>

#### keyAt

```austral
generic [V: Type, R: Region]
function keyAt(table: &[Table[V], R], n: Index): ByteString
```

A copy of the key of entry `n`. Aborts if there is no such entry.

<a id="Standard-Table-makeTable"></a>

#### makeTable

```austral
generic [V: Type]
function makeTable(): Table[V]
```

Make an empty table.

<a id="Standard-Table-put"></a>

#### put

```austral
generic [V: Free, R: Region, K: Region]
function put(table: &![Table[V], R], key: Span[Nat8, K], value: V): Unit
```

Set the value for a key, adding the key if needed.

<a id="Standard-Table-remove"></a>

#### remove

```austral
generic [V: Type, R: Region, K: Region]
function remove(table: &![Table[V], R], key: Span[Nat8, K]): Option[V]
```

Take a key out of the table, and return its value.

<a id="Standard-Table-valueAt"></a>

#### valueAt

```austral
generic [V: Free, R: Region]
function valueAt(table: &[Table[V], R], n: Index): V
```

A copy of the value of entry `n`. Aborts if there is no such entry.

<a id="Standard-Text"></a>

## Standard.Text

Text functions. A piece of text is any span of bytes: a string literal, or
asSpan(&s) where s is a ByteString. Positions count bytes from zero.

Functions that make new text return a ByteString, which the caller must
destroy with destroyByteString.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    StringBuilder.aui,StringBuilder.aum
    Text.aui,Text.aum

**Functions:** [compare](#Standard-Text-compare), [contains](#Standard-Text-contains), [endsWith](#Standard-Text-endsWith), [equal](#Standard-Text-equal), [field](#Standard-Text-field), [fieldCount](#Standard-Text-fieldCount), [find](#Standard-Text-find), [findFrom](#Standard-Text-findFrom), [formatInt](#Standard-Text-formatInt), [matches](#Standard-Text-matches), [parseInt](#Standard-Text-parseInt), [replace](#Standard-Text-replace), [slice](#Standard-Text-slice), [startsWith](#Standard-Text-startsWith), [trim](#Standard-Text-trim)

### Functions in Standard.Text

<a id="Standard-Text-compare"></a>

#### compare

```austral
generic [A: Region, B: Region]
function compare(a: Span[Nat8, A], b: Span[Nat8, B]): Int32
```

Compare byte by byte. Returns -1 if a sorts before b, 1 if it sorts after,
and 0 if they are the same.

<a id="Standard-Text-contains"></a>

#### contains

```austral
generic [A: Region, B: Region]
function contains(text: Span[Nat8, A], pattern: Span[Nat8, B]): Bool
```

Does the pattern occur anywhere in the text?

<a id="Standard-Text-endsWith"></a>

#### endsWith

```austral
generic [A: Region, B: Region]
function endsWith(text: Span[Nat8, A], suffix: Span[Nat8, B]): Bool
```

Does the text end with the suffix?

<a id="Standard-Text-equal"></a>

#### equal

```austral
generic [A: Region, B: Region]
function equal(a: Span[Nat8, A], b: Span[Nat8, B]): Bool
```

Are the two texts the same?

<a id="Standard-Text-field"></a>

#### field

```austral
generic [A: Region, B: Region]
function field(text: Span[Nat8, A], separator: Span[Nat8, B], n: Index): Option[ByteString]
```

Copy field number `n`, counting from zero. None if there is no such field.
Aborts if the separator is empty.

<a id="Standard-Text-fieldCount"></a>

#### fieldCount

```austral
generic [A: Region, B: Region]
function fieldCount(text: Span[Nat8, A], separator: Span[Nat8, B]): Index
```

How many fields there are when the text is split at each separator. This is
always at least one: "a,,b" has three fields, the middle one empty.
Aborts if the separator is empty.

<a id="Standard-Text-find"></a>

#### find

```austral
generic [A: Region, B: Region]
function find(text: Span[Nat8, A], pattern: Span[Nat8, B]): Option[Index]
```

The position of the first occurrence of the pattern.

<a id="Standard-Text-findFrom"></a>

#### findFrom

```austral
generic [A: Region, B: Region]
function findFrom(text: Span[Nat8, A], pattern: Span[Nat8, B], start: Index): Option[Index]
```

The position of the first occurrence at or after `start`.

<a id="Standard-Text-formatInt"></a>

#### formatInt

```austral
function formatInt(number: Int64): ByteString
```

Write a number as text.

<a id="Standard-Text-matches"></a>

#### matches

```austral
generic [A: Region, B: Region]
function matches(text: Span[Nat8, A], pattern: Span[Nat8, B]): Bool
```

Does the whole text match the glob pattern?

    *         any run of bytes, including none
    ?         any one byte
    [abc]     one of these bytes
    [a-z]     one byte in this range
    [!0-9]    one byte not in the set ([^0-9] is the same)
    \*        a real `*`, and the same for any other byte

A `[` with no closing `]` is an ordinary byte. `/` and a leading `.` are not
treated specially.

<a id="Standard-Text-parseInt"></a>

#### parseInt

```austral
generic [A: Region]
function parseInt(text: Span[Nat8, A]): Option[Int64]
```

Read a whole number such as "42", "-7" or "+3". None if there is anything
else in the text, including spaces, or the number does not fit in an Int64.

<a id="Standard-Text-replace"></a>

#### replace

```austral
generic [A: Region, B: Region, C: Region]
function replace(text: Span[Nat8, A], old: Span[Nat8, B], new: Span[Nat8, C]): ByteString
```

Copy the text, replacing every occurrence of `old` with `new`, working from
the left. If `old` is empty the copy is unchanged.

<a id="Standard-Text-slice"></a>

#### slice

```austral
generic [A: Region]
function slice(text: Span[Nat8, A], start: Index, stop: Index): ByteString
```

Copy the bytes from `start` up to, but not including, `stop`. Aborts if
`start` is after `stop`, or `stop` is past the end.

<a id="Standard-Text-startsWith"></a>

#### startsWith

```austral
generic [A: Region, B: Region]
function startsWith(text: Span[Nat8, A], prefix: Span[Nat8, B]): Bool
```

Does the text begin with the prefix?

<a id="Standard-Text-trim"></a>

#### trim

```austral
generic [A: Region]
function trim(text: Span[Nat8, A]): ByteString
```

Copy the text without the spaces, tabs and line endings at either end.

<a id="Standard-Thread"></a>

## Standard.Thread

Threads and mutexes, over the C library's pthreads.

A Thread is linear, so it has to be joined. A value given to a thread is moved
into it. Do not give a thread a mutable reference, a Span or a Pointer: nothing
stops the rest of the program using the same memory at the same time.

**Files**, in `standard/src`, in this order:

    Thread.aui,Thread.aum

**Functions:** [destroyMutex](#Standard-Thread-destroyMutex), [get](#Standard-Thread-get), [join](#Standard-Thread-join), [makeMutex](#Standard-Thread-makeMutex), [start](#Standard-Thread-start), [update](#Standard-Thread-update)

### Types in Standard.Thread

<a id="Standard-Thread-Thread"></a>

#### Thread

```austral
type Thread[T: Type, U: Type]: Linear
```

A running thread which takes a T and returns a U. It must be joined.

<a id="Standard-Thread-Mutex"></a>

#### Mutex

```austral
type Mutex[T: Type]: Linear
```

A value which only one thread at a time can change.

### Functions in Standard.Thread

<a id="Standard-Thread-destroyMutex"></a>

#### destroyMutex

```austral
generic [T: Type]
function destroyMutex(mutex: Mutex[T]): T
```

Finish with the mutex, and take the value back.

<a id="Standard-Thread-get"></a>

#### get

```austral
generic [T: Free, R: Region]
function get(mutex: &[Mutex[T], R]): T
```

Lock, copy the value, and unlock.

<a id="Standard-Thread-join"></a>

#### join

```austral
generic [T: Type, U: Type]
function join(thread: Thread[T, U]): U
```

Wait for the thread to finish, and take what it returned.

<a id="Standard-Thread-makeMutex"></a>

#### makeMutex

```austral
generic [T: Type]
function makeMutex(value: T): Mutex[T]
```

Put a value into a new mutex.

<a id="Standard-Thread-start"></a>

#### start

```austral
generic [T: Type, U: Type]
function start(action: Fn[T, U], arg: T): Thread[T, U]
```

Run `action(arg)` in a new thread.

<a id="Standard-Thread-update"></a>

#### update

```austral
generic [T: Type, R: Region]
function update(mutex: &[Mutex[T], R], change: Fn[T, T]): Unit
```

Lock, replace the value with `change(value)`, and unlock.

<a id="Standard-Tuples"></a>

## Standard.Tuples

Ready-made records which hold two to six values of any types.

**Files**, in `standard/src`, in this order:

    Tuples.aui,Tuples.aum

### Types in Standard.Tuples

<a id="Standard-Tuples-Pair"></a>

#### Pair

```austral
record Pair[A: Type, B: Type]: Type
    first:  A
    second: B
end Pair
```

Two values: first and second.

<a id="Standard-Tuples-Triple"></a>

#### Triple

```austral
record Triple[A: Type, B: Type, C: Type]: Type
    first:  A
    second: B
    third:  C
end Triple
```

Three values.

<a id="Standard-Tuples-Tuple4"></a>

#### Tuple4

```austral
record Tuple4[
    A: Type,
    B: Type,
    C: Type,
    D: Type
]: Type
    first:  A
    second: B
    third:  C
    fourth: D
end Tuple4
```

Four values.

<a id="Standard-Tuples-Tuple5"></a>

#### Tuple5

```austral
record Tuple5[
    A: Type,
    B: Type,
    C: Type,
    D: Type,
    E: Type
]: Type
    first:  A
    second: B
    third:  C
    fourth: D
    fifth:  E
end Tuple5
```

Five values.

<a id="Standard-Tuples-Tuple6"></a>

#### Tuple6

```austral
record Tuple6[
    A: Type,
    B: Type,
    C: Type,
    D: Type,
    E: Type,
    F: Type
]: Type
    first:  A
    second: B
    third:  C
    fourth: D
    fifth:  E
    sixth:  F
end Tuple6
```

Six values.

<a id="Standard-Utf8"></a>

## Standard.Utf8

UTF-8 text. As in Standard.Text, a piece of text is any span of bytes, and
positions count bytes. A character here is one Unicode code point.

Most of Standard.Text already works on UTF-8. This module adds what needs to
know where characters begin.

**Files**, in `standard/src`, in this order:

    Buffer.aui,Buffer.aum
    ByteString.aui,ByteString.aum
    StringBuilder.aui,StringBuilder.aum
    Utf8.aui,Utf8.aum

**Functions:** [characterCount](#Standard-Utf8-characterCount), [decodeAt](#Standard-Utf8-decodeAt), [encode](#Standard-Utf8-encode), [isValid](#Standard-Utf8-isValid), [matchesUtf8](#Standard-Utf8-matchesUtf8)

### Types in Standard.Utf8

<a id="Standard-Utf8-Utf8Char"></a>

#### Utf8Char

```austral
record Utf8Char: Free
    code: Nat32
    next: Index
end Utf8Char
```

One character: its code point, and the position where the next one starts.

### Functions in Standard.Utf8

<a id="Standard-Utf8-characterCount"></a>

#### characterCount

```austral
generic [A: Region]
function characterCount(text: Span[Nat8, A]): Option[Index]
```

The number of characters. None if the text is not valid UTF-8.

<a id="Standard-Utf8-decodeAt"></a>

#### decodeAt

```austral
generic [A: Region]
function decodeAt(text: Span[Nat8, A], pos: Index): Option[Utf8Char]
```

Read the character that starts at `pos`. None if `pos` is at or past the end,
or no valid character starts there.

<a id="Standard-Utf8-encode"></a>

#### encode

```austral
function encode(code: Nat32): Option[ByteString]
```

The bytes for a code point, as a new string. None if the number is not a
character: above 0x10FFFF, or from 0xD800 to 0xDFFF.

<a id="Standard-Utf8-isValid"></a>

#### isValid

```austral
generic [A: Region]
function isValid(text: Span[Nat8, A]): Bool
```

Is the whole text valid UTF-8?

<a id="Standard-Utf8-matchesUtf8"></a>

#### matchesUtf8

```austral
generic [A: Region, B: Region]
function matchesUtf8(text: Span[Nat8, A], pattern: Span[Nat8, B]): Bool
```

Like `matches` in Standard.Text, but `?` and `[...]` stand for one whole
character, and a range compares code points. False if the text or the pattern
is not valid UTF-8.

<a id="index"></a>

## Index of names

| Name | Module |
|---|---|
| [acquireError](#Standard-IO-Terminal-acquireError) | Standard.IO.Terminal |
| [acquireFilesystem](#Standard-IO-File-acquireFilesystem) | Standard.IO.File |
| [acquireGui](#Standard-GUI-Gtk-acquireGui) | Standard.GUI.Gtk |
| [acquireInput](#Standard-IO-Terminal-acquireInput) | Standard.IO.Terminal |
| [acquireOutput](#Standard-IO-Terminal-acquireOutput) | Standard.IO.Terminal |
| [acquireProcesses](#Standard-Process-acquireProcesses) | Standard.Process |
| [acquireSerial](#Standard-IO-Serial-acquireSerial) | Standard.IO.Serial |
| [acquireTerminal](#Standard-IO-acquireTerminal) | Standard.IO |
| [addArgument](#Standard-Process-addArgument) | Standard.Process |
| [addButton](#Standard-GUI-Gtk-addButton) | Standard.GUI.Gtk |
| [addCheckBox](#Standard-GUI-Gtk-addCheckBox) | Standard.GUI.Gtk |
| [addFunction](#Standard-GUI-Gtkdialog-addFunction) | Standard.GUI.Gtkdialog |
| [addLabel](#Standard-GUI-Gtk-addLabel) | Standard.GUI.Gtk |
| [addTextBox](#Standard-GUI-Gtk-addTextBox) | Standard.GUI.Gtk |
| [addWindow](#Standard-GUI-Gtkdialog-addWindow) | Standard.GUI.Gtkdialog |
| [allocateEmpty](#Standard-Buffer-allocateEmpty) | Standard.Buffer |
| [Answer](#Standard-GUI-Gtkdialog-Answer) | Standard.GUI.Gtkdialog |
| [answerText](#Standard-GUI-Gtkdialog-answerText) | Standard.GUI.Gtkdialog |
| [answerValue](#Standard-GUI-Gtkdialog-answerValue) | Standard.GUI.Gtkdialog |
| [asSpan](#Standard-ByteString-asSpan) | Standard.ByteString |
| [beginRow](#Standard-GUI-Gtk-beginRow) | Standard.GUI.Gtk |
| [Bounded](#Standard-Bounded-Bounded) | Standard.Bounded |
| [Box](#Standard-Box-Box) | Standard.Box |
| [boxSwap](#Standard-Box-boxSwap) | Standard.Box |
| [Buffer](#Standard-Buffer-Buffer) | Standard.Buffer |
| [ByteInputStream](#Standard-IO-ByteInputStream) | Standard.IO |
| [ByteOutputStream](#Standard-IO-ByteOutputStream) | Standard.IO |
| [ByteString](#Standard-ByteString-ByteString) | Standard.ByteString |
| [calledAs](#Standard-GUI-Gtkdialog-calledAs) | Standard.GUI.Gtkdialog |
| [capture](#Standard-Process-capture) | Standard.Process |
| [changeOwner](#Standard-IO-Filesystem-changeOwner) | Standard.IO.Filesystem |
| [characterCount](#Standard-Utf8-characterCount) | Standard.Utf8 |
| [closeDirectory](#Standard-IO-Filesystem-closeDirectory) | Standard.IO.Filesystem |
| [closeInput](#Standard-IO-File-closeInput) | Standard.IO.File |
| [closeOutput](#Standard-IO-File-closeOutput) | Standard.IO.File |
| [closeSerial](#Standard-IO-Serial-closeSerial) | Standard.IO.Serial |
| [closeWindow](#Standard-GUI-Gtk-closeWindow) | Standard.GUI.Gtk |
| [Command](#Standard-Process-Command) | Standard.Process |
| [compare](#Standard-Text-compare) | Standard.Text |
| [compileRegex](#Standard-Regex-compileRegex) | Standard.Regex |
| [contains](#Standard-Text-contains) | Standard.Text |
| [copyAll](#Standard-IO-Filesystem-copyAll) | Standard.IO.Filesystem |
| [decodeAt](#Standard-Utf8-decodeAt) | Standard.Utf8 |
| [destroyAnswer](#Standard-GUI-Gtkdialog-destroyAnswer) | Standard.GUI.Gtkdialog |
| [destroyByteString](#Standard-ByteString-destroyByteString) | Standard.ByteString |
| [destroyCommand](#Standard-Process-destroyCommand) | Standard.Process |
| [destroyEmpty](#Standard-Buffer-destroyEmpty) | Standard.Buffer |
| [destroyEmptyTable](#Standard-Table-destroyEmptyTable) | Standard.Table |
| [destroyFree](#Standard-Buffer-destroyFree) | Standard.Buffer |
| [destroyMutex](#Standard-Thread-destroyMutex) | Standard.Thread |
| [destroyRegex](#Standard-Regex-destroyRegex) | Standard.Regex |
| [destroyTable](#Standard-Table-destroyTable) | Standard.Table |
| [Dialog](#Standard-GUI-Gtkdialog-Dialog) | Standard.GUI.Gtkdialog |
| [Directory](#Standard-IO-Filesystem-Directory) | Standard.IO.Filesystem |
| [discardInput](#Standard-IO-Serial-discardInput) | Standard.IO.Serial |
| [encode](#Standard-Utf8-encode) | Standard.Utf8 |
| [endRow](#Standard-GUI-Gtk-endRow) | Standard.GUI.Gtk |
| [endsWith](#Standard-Text-endsWith) | Standard.Text |
| [entryCount](#Standard-Table-entryCount) | Standard.Table |
| [equal](#Standard-Order-equal) | Standard.Order |
| [equal](#Standard-Text-equal) | Standard.Text |
| [Equality](#Standard-Equality-Equality) | Standard.Equality |
| [errorMessage](#Standard-IO-Filesystem-errorMessage) | Standard.IO.Filesystem |
| [Event](#Standard-GUI-Gtk-Event) | Standard.GUI.Gtk |
| [field](#Standard-Text-field) | Standard.Text |
| [fieldCount](#Standard-Text-fieldCount) | Standard.Text |
| [FileInfo](#Standard-IO-Filesystem-FileInfo) | Standard.IO.Filesystem |
| [fileInfo](#Standard-IO-Filesystem-fileInfo) | Standard.IO.Filesystem |
| [FileKind](#Standard-IO-Filesystem-FileKind) | Standard.IO.Filesystem |
| [FilesystemCapability](#Standard-IO-File-FilesystemCapability) | Standard.IO.File |
| [fill](#Standard-Buffer-fill) | Standard.Buffer |
| [finalize](#Standard-StringBuilder-finalize) | Standard.StringBuilder |
| [find](#Standard-Text-find) | Standard.Text |
| [findFrom](#Standard-Text-findFrom) | Standard.Text |
| [formatInt](#Standard-Text-formatInt) | Standard.Text |
| [fromByteBuffer](#Standard-ByteString-fromByteBuffer) | Standard.ByteString |
| [fromLiteral](#Standard-ByteString-fromLiteral) | Standard.ByteString |
| [fullMatch](#Standard-Regex-fullMatch) | Standard.Regex |
| [get](#Standard-Table-get) | Standard.Table |
| [get](#Standard-Thread-get) | Standard.Thread |
| [getEnvironment](#Standard-Process-getEnvironment) | Standard.Process |
| [getOr](#Standard-Table-getOr) | Standard.Table |
| [getSpan](#Standard-Buffer-getSpan) | Standard.Buffer |
| [getSpan](#Standard-ByteString-getSpan) | Standard.ByteString |
| [getSpanMut](#Standard-Buffer-getSpanMut) | Standard.Buffer |
| [getSpanMut](#Standard-ByteString-getSpanMut) | Standard.ByteString |
| [GuiCapability](#Standard-GUI-Gtk-GuiCapability) | Standard.GUI.Gtk |
| [hasKey](#Standard-Table-hasKey) | Standard.Table |
| [hasMatch](#Standard-Regex-hasMatch) | Standard.Regex |
| [initialize](#Standard-Buffer-initialize) | Standard.Buffer |
| [inPlaceMap](#Standard-Buffer-inPlaceMap) | Standard.Buffer |
| [InputFile](#Standard-IO-File-InputFile) | Standard.IO.File |
| [insert](#Standard-Buffer-insert) | Standard.Buffer |
| [insert](#Standard-Table-insert) | Standard.Table |
| [insertBack](#Standard-Buffer-insertBack) | Standard.Buffer |
| [insertFront](#Standard-Buffer-insertFront) | Standard.Buffer |
| [isChecked](#Standard-GUI-Gtk-isChecked) | Standard.GUI.Gtk |
| [isValid](#Standard-Utf8-isValid) | Standard.Utf8 |
| [join](#Standard-Thread-join) | Standard.Thread |
| [keyAt](#Standard-Table-keyAt) | Standard.Table |
| [lastError](#Standard-IO-Filesystem-lastError) | Standard.IO.Filesystem |
| [length](#Standard-Buffer-length) | Standard.Buffer |
| [length](#Standard-ByteString-length) | Standard.ByteString |
| [makeBox](#Standard-Box-makeBox) | Standard.Box |
| [makeByteString](#Standard-ByteString-makeByteString) | Standard.ByteString |
| [makeCommand](#Standard-Process-makeCommand) | Standard.Process |
| [makeDialog](#Standard-GUI-Gtkdialog-makeDialog) | Standard.GUI.Gtkdialog |
| [makeDialogFor](#Standard-GUI-Gtkdialog-makeDialogFor) | Standard.GUI.Gtkdialog |
| [makeDirectory](#Standard-IO-Filesystem-makeDirectory) | Standard.IO.Filesystem |
| [makeEmpty](#Standard-ByteString-makeEmpty) | Standard.ByteString |
| [makeMutex](#Standard-Thread-makeMutex) | Standard.Thread |
| [makeStringBuilder](#Standard-StringBuilder-makeStringBuilder) | Standard.StringBuilder |
| [makeTable](#Standard-Table-makeTable) | Standard.Table |
| [makeTemporaryDirectory](#Standard-IO-Filesystem-makeTemporaryDirectory) | Standard.IO.Filesystem |
| [map](#Standard-Buffer-map) | Standard.Buffer |
| [Match](#Standard-Regex-Match) | Standard.Regex |
| [matches](#Standard-Text-matches) | Standard.Text |
| [matchesUtf8](#Standard-Utf8-matchesUtf8) | Standard.Utf8 |
| [Mutex](#Standard-Thread-Mutex) | Standard.Thread |
| [nextEvent](#Standard-GUI-Gtk-nextEvent) | Standard.GUI.Gtk |
| [nth](#Standard-Buffer-nth) | Standard.Buffer |
| [nth](#Standard-ByteString-nth) | Standard.ByteString |
| [openAppend](#Standard-IO-File-openAppend) | Standard.IO.File |
| [openDirectory](#Standard-IO-Filesystem-openDirectory) | Standard.IO.Filesystem |
| [openNew](#Standard-IO-File-openNew) | Standard.IO.File |
| [openRead](#Standard-IO-File-openRead) | Standard.IO.File |
| [openSerial](#Standard-IO-Serial-openSerial) | Standard.IO.Serial |
| [openWindow](#Standard-GUI-Gtk-openWindow) | Standard.GUI.Gtk |
| [openWrite](#Standard-IO-File-openWrite) | Standard.IO.File |
| [Ordering](#Standard-Order-Ordering) | Standard.Order |
| [OutputFile](#Standard-IO-File-OutputFile) | Standard.IO.File |
| [Pair](#Standard-Tuples-Pair) | Standard.Tuples |
| [parseInt](#Standard-Text-parseInt) | Standard.Text |
| [PartialEquality](#Standard-Equality-PartialEquality) | Standard.Equality |
| [PartialOrder](#Standard-Order-PartialOrder) | Standard.Order |
| [PartialOrdering](#Standard-Order-PartialOrdering) | Standard.Order |
| [positionInput](#Standard-IO-File-positionInput) | Standard.IO.File |
| [positionOutput](#Standard-IO-File-positionOutput) | Standard.IO.File |
| [ProcessCapability](#Standard-Process-ProcessCapability) | Standard.Process |
| [programPath](#Standard-Process-programPath) | Standard.Process |
| [put](#Standard-Table-put) | Standard.Table |
| [readEntry](#Standard-IO-Filesystem-readEntry) | Standard.IO.Filesystem |
| [readFree](#Standard-Box-readFree) | Standard.Box |
| [readLine](#Standard-IO-File-readLine) | Standard.IO.File |
| [readLine](#Standard-IO-Terminal-readLine) | Standard.IO.Terminal |
| [receiveByte](#Standard-IO-Serial-receiveByte) | Standard.IO.Serial |
| [receiveLine](#Standard-IO-Serial-receiveLine) | Standard.IO.Serial |
| [Regex](#Standard-Regex-Regex) | Standard.Regex |
| [releaseError](#Standard-IO-Terminal-releaseError) | Standard.IO.Terminal |
| [releaseFilesystem](#Standard-IO-File-releaseFilesystem) | Standard.IO.File |
| [releaseGui](#Standard-GUI-Gtk-releaseGui) | Standard.GUI.Gtk |
| [releaseInput](#Standard-IO-Terminal-releaseInput) | Standard.IO.Terminal |
| [releaseOutput](#Standard-IO-Terminal-releaseOutput) | Standard.IO.Terminal |
| [releaseProcesses](#Standard-Process-releaseProcesses) | Standard.Process |
| [releaseSerial](#Standard-IO-Serial-releaseSerial) | Standard.IO.Serial |
| [releaseTerminal](#Standard-IO-releaseTerminal) | Standard.IO |
| [remove](#Standard-Buffer-remove) | Standard.Buffer |
| [remove](#Standard-Table-remove) | Standard.Table |
| [removeDirectory](#Standard-IO-Filesystem-removeDirectory) | Standard.IO.Filesystem |
| [removeFile](#Standard-IO-File-removeFile) | Standard.IO.File |
| [removeFirst](#Standard-Buffer-removeFirst) | Standard.Buffer |
| [removeLast](#Standard-Buffer-removeLast) | Standard.Buffer |
| [renameFile](#Standard-IO-File-renameFile) | Standard.IO.File |
| [replace](#Standard-Text-replace) | Standard.Text |
| [Reply](#Standard-IO-Serial-Reply) | Standard.IO.Serial |
| [resizeFile](#Standard-IO-Filesystem-resizeFile) | Standard.IO.Filesystem |
| [reverse](#Standard-Buffer-reverse) | Standard.Buffer |
| [run](#Standard-Process-run) | Standard.Process |
| [runDialog](#Standard-GUI-Gtkdialog-runDialog) | Standard.GUI.Gtkdialog |
| [RunResult](#Standard-Process-RunResult) | Standard.Process |
| [safeAllocateEmpty](#Standard-Buffer-safeAllocateEmpty) | Standard.Buffer |
| [safeInitialize](#Standard-Buffer-safeInitialize) | Standard.Buffer |
| [search](#Standard-Regex-search) | Standard.Regex |
| [searchFrom](#Standard-Regex-searchFrom) | Standard.Regex |
| [SeekFrom](#Standard-IO-File-SeekFrom) | Standard.IO.File |
| [seekInput](#Standard-IO-File-seekInput) | Standard.IO.File |
| [seekOutput](#Standard-IO-File-seekOutput) | Standard.IO.File |
| [sendByte](#Standard-IO-Serial-sendByte) | Standard.IO.Serial |
| [sendText](#Standard-IO-Serial-sendText) | Standard.IO.Serial |
| [SerialCapability](#Standard-IO-Serial-SerialCapability) | Standard.IO.Serial |
| [SerialPort](#Standard-IO-Serial-SerialPort) | Standard.IO.Serial |
| [setChecked](#Standard-GUI-Gtk-setChecked) | Standard.GUI.Gtk |
| [setEnabled](#Standard-GUI-Gtk-setEnabled) | Standard.GUI.Gtk |
| [setEnvironment](#Standard-Process-setEnvironment) | Standard.Process |
| [setPermissions](#Standard-IO-Filesystem-setPermissions) | Standard.IO.Filesystem |
| [setText](#Standard-GUI-Gtk-setText) | Standard.GUI.Gtk |
| [slice](#Standard-Text-slice) | Standard.Text |
| [StandardError](#Standard-IO-Terminal-StandardError) | Standard.IO.Terminal |
| [StandardInput](#Standard-IO-Terminal-StandardInput) | Standard.IO.Terminal |
| [StandardOutput](#Standard-IO-Terminal-StandardOutput) | Standard.IO.Terminal |
| [start](#Standard-Thread-start) | Standard.Thread |
| [startsWith](#Standard-Text-startsWith) | Standard.Text |
| [startTimer](#Standard-GUI-Gtk-startTimer) | Standard.GUI.Gtk |
| [stopTimer](#Standard-GUI-Gtk-stopTimer) | Standard.GUI.Gtk |
| [storeFree](#Standard-Box-storeFree) | Standard.Box |
| [storeNth](#Standard-Buffer-storeNth) | Standard.Buffer |
| [storeNth](#Standard-ByteString-storeNth) | Standard.ByteString |
| [StringBuilder](#Standard-StringBuilder-StringBuilder) | Standard.StringBuilder |
| [swapIndex](#Standard-Buffer-swapIndex) | Standard.Buffer |
| [swapNth](#Standard-Buffer-swapNth) | Standard.Buffer |
| [swapTransform](#Standard-Buffer-swapTransform) | Standard.Buffer |
| [Table](#Standard-Table-Table) | Standard.Table |
| [TerminalCapability](#Standard-IO-TerminalCapability) | Standard.IO |
| [textOf](#Standard-GUI-Gtk-textOf) | Standard.GUI.Gtk |
| [Thread](#Standard-Thread-Thread) | Standard.Thread |
| [Timer](#Standard-GUI-Gtk-Timer) | Standard.GUI.Gtk |
| [TotalOrder](#Standard-Order-TotalOrder) | Standard.Order |
| [trim](#Standard-Text-trim) | Standard.Text |
| [Triple](#Standard-Tuples-Triple) | Standard.Tuples |
| [Tuple4](#Standard-Tuples-Tuple4) | Standard.Tuples |
| [Tuple5](#Standard-Tuples-Tuple5) | Standard.Tuples |
| [Tuple6](#Standard-Tuples-Tuple6) | Standard.Tuples |
| [unbox](#Standard-Box-unbox) | Standard.Box |
| [unboxReadRef](#Standard-Box-unboxReadRef) | Standard.Box |
| [update](#Standard-Thread-update) | Standard.Thread |
| [Utf8Char](#Standard-Utf8-Utf8Char) | Standard.Utf8 |
| [valueAt](#Standard-Table-valueAt) | Standard.Table |
| [Widget](#Standard-GUI-Gtk-Widget) | Standard.GUI.Gtk |
| [writeByte](#Standard-StringBuilder-writeByte) | Standard.StringBuilder |
| [writeLine](#Standard-IO-File-writeLine) | Standard.IO.File |
| [writeString](#Standard-StringBuilder-writeString) | Standard.StringBuilder |
| [writeText](#Standard-IO-File-writeText) | Standard.IO.File |
