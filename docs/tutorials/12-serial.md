# Serial ports and modems

This tutorial follows [More about files](11-files-advanced.md). It shows how to
send Hayes commands (the "AT" commands) to a modem over a serial port and read
the replies. The same method works for microcontrollers and other serial
devices. It works on Unix-like systems such as Linux.

## 1. The ideas

| What you want | Function in `Standard.IO.Serial` |
|---|---|
| permission to use ports | `acquireSerial`, `releaseSerial` |
| open and close a port | `openSerial`, `closeSerial` |
| send a command | `sendText` |
| read one line of the reply | `receiveLine` |
| read one byte | `receiveByte` |
| forget old input | `discardInput` |

A port is opened with 8 data bits, no parity, 1 stop bit and no flow control.
You choose the speed. Nothing is added to or changed in what you send.

A `SerialPort` is linear, like a file: the program will not compile unless you
close it. Closing it also puts the port's settings back as they were.

## 2. How to build the examples

In the `austral-c` directory:

    S=standard/src
    LIBS="$S/Buffer.aui,$S/Buffer.aum
          $S/ByteString.aui,$S/ByteString.aum
          $S/StringBuilder.aui,$S/StringBuilder.aum
          $S/Text.aui,$S/Text.aum
          $S/IO/IO.aui,$S/IO/IO.aum
          $S/IO/File.aui,$S/IO/File.aum
          $S/IO/Filesystem.aui,$S/IO/Filesystem.aum
          $S/IO/Serial.aui,$S/IO/Serial.aum"

Then, for a program saved as `Open.aum`:

    ./austral-c compile $LIBS Open.aum --entrypoint=Open:main --output=open-port
    ./open-port

## 3. A pretend modem

You do not need a modem to try this. The Python script
[`code/12-serial/fake_modem.py`](code/12-serial/fake_modem.py) makes a
pretend one. Open a second terminal in the `austral-c` directory, run it, and
leave it running:

    python3 docs/tutorials/code/12-serial/fake_modem.py

It creates a link called `modem`, which the examples open as if it were a
serial port. It prints each thing it receives, which helps when a program
misbehaves. It answers `AT`, `ATI`, `ATE0`, `ATE1` and two made-up commands,
`AT+NOTE` and `AT+SLEEP`. Anything else gets `ERROR`.

## 4. Open a port

`openSerial` returns `None` if it cannot open the port, and `lastError` from
the files tutorials says why. Save as `Open.aum`.

<!-- file: Open.aum -->
```ada
import Standard.IO.Serial (
    SerialCapability,
    SerialPort,
    acquireSerial,
    releaseSerial,
    openSerial,
    closeSerial
)
import Standard.IO.Filesystem (lastError, errorMessage)
import Standard.ByteString (ByteString, destroyByteString, asSpan)

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var serial: SerialCapability := acquireSerial(&!myRoot)

    case openSerial(&!serial, "modem", 115200) of
        when Some(value as port: SerialPort) do
            printLn("opened")
            if not closeSerial(port) then
                printLn("could not close")
            end if
        when None do
            let why: ByteString := errorMessage(lastError())
            printLn(asSpan(&why))
            destroyByteString(why)
    end case

    releaseSerial(serial)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output:

    opened

Stop the pretend modem and run it again, and you will see:

    No such file or directory

## 5. Send a command, read the reply

A modem expects each command to end with a carriage return, written `"\r"`.
Its reply is several lines. The last one is usually `OK` or `ERROR`, so read
lines until you see one of those.

`receiveLine` returns one of four things, and `case` makes you deal with all of
them:

| Reply | Meaning |
|---|---|
| `Line` | a whole line, which may be empty |
| `Partial` | some characters, but no end of line |
| `TimedOut` | nothing at all |
| `Failed` | the port failed, or the device has gone |

The number given to `receiveLine` is how long to wait, in thousandths of a
second, each time nothing is arriving. Save as `Modem.aum`.

<!-- file: Modem.aum -->
```ada
import Standard.IO.Serial (
    SerialCapability,
    SerialPort,
    Reply,
    Line,
    Partial,
    TimedOut,
    Failed,
    acquireSerial,
    releaseSerial,
    openSerial,
    closeSerial,
    sendText,
    receiveLine,
    discardInput
)
import Standard.ByteString (ByteString, destroyByteString, asSpan, length)
import Standard.Text (equal)

-- Send one command and print the reply. True if it ended with OK.
generic [R: Region]
function ask(port: &![SerialPort, R], command: Span[Nat8, Static]): Bool
    if not discardInput(&~port) then
        printLn("  (could not clear old input)")
    end if
    print("> ")
    printLn(command)
    if not sendText(&~port, command) then
        return false
    end if
    if not sendText(&~port, "\r") then
        return false
    end if

    var ok: Bool := false
    var reading: Bool := true
    while reading do
        case receiveLine(&~port, 1000) of
            when Line(text as line: ByteString) do
                if length(&line) > 0 then
                    print("  ")
                    printLn(asSpan(&line))
                end if
                if equal(asSpan(&line), "OK") then
                    ok := true
                    reading := false
                end if
                if equal(asSpan(&line), "ERROR") then
                    reading := false
                end if
                destroyByteString(line)
            when Partial(text as part: ByteString) do
                print("  (unfinished) ")
                printLn(asSpan(&part))
                destroyByteString(part)
                reading := false
            when TimedOut do
                printLn("  (no answer)")
                reading := false
            when Failed do
                printLn("  (the port failed)")
                reading := false
        end case
    end while
    return ok
end ask

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var serial: SerialCapability := acquireSerial(&!myRoot)

    case openSerial(&!serial, "modem", 115200) of
        when Some(value as opened: SerialPort) do
            var port: SerialPort := opened
            if ask(&!port, "ATI") then
                printLn("the modem is there")
            end if
            -- Stop the modem repeating each command back.
            let quiet: Bool := ask(&!port, "ATE0")
            let found: Bool := ask(&!port, "AT")
            let bad: Bool := ask(&!port, "AT+WRONG")
            let asleep: Bool := ask(&!port, "AT+SLEEP")
            -- Leave the modem as it was.
            let restored: Bool := ask(&!port, "ATE1")
            if not closeSerial(port) then
                printLn("could not close")
            end if
        when None do
            printLn("cannot open the port")
    end case

    releaseSerial(serial)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output:

    > ATI
      ATI
      Pretend Modem 1.0
      OK
    the modem is there
    > ATE0
      ATE0
      OK
    > AT
      OK
    > AT+WRONG
      ERROR
    > AT+SLEEP
      (no answer)
    > ATE1
      OK

Things to notice:

* The first reply begins with `ATI`. That is the modem **echoing** your command.
  `ATE0` turns the echo off.
* Replies have empty lines in them, so the program skips those.
* `AT+SLEEP` gets no answer, and after a second the program carries on. Without
  a time limit it would wait for ever.
* `&~port` lends the port to one function, so that `ask` can use it again
  afterwards.

## 6. Prompts, and other bytes

Some commands, such as the one for sending a text message, answer with a prompt
like `> ` and wait for you to type. A prompt has no end of line, so it arrives
as `Partial`. A message is usually finished with Ctrl-Z, which is byte number
26. You cannot type it in a string, so make it with a `StringBuilder`.
Save as `Note.aum`.

<!-- file: Note.aum -->
```ada
import Standard.IO.Serial (
    SerialCapability,
    SerialPort,
    Reply,
    Line,
    Partial,
    TimedOut,
    Failed,
    acquireSerial,
    releaseSerial,
    openSerial,
    closeSerial,
    sendText,
    receiveLine
)
import Standard.ByteString (ByteString, destroyByteString, asSpan)
import Standard.StringBuilder (
    StringBuilder,
    makeStringBuilder,
    writeByte,
    finalize
)

-- Print whatever arrives until the device is quiet.
generic [R: Region]
function listen(port: &![SerialPort, R]): Unit
    var reading: Bool := true
    while reading do
        case receiveLine(&~port, 500) of
            when Line(text as line: ByteString) do
                print("line    [")
                print(asSpan(&line))
                printLn("]")
                destroyByteString(line)
            when Partial(text as part: ByteString) do
                print("partial [")
                print(asSpan(&part))
                printLn("]")
                destroyByteString(part)
            when TimedOut do
                reading := false
            when Failed do
                reading := false
        end case
    end while
    return nil
end listen

function main(root: RootCapability): ExitCode
    var myRoot: RootCapability := root
    var serial: SerialCapability := acquireSerial(&!myRoot)

    case openSerial(&!serial, "modem", 115200) of
        when Some(value as opened: SerialPort) do
            var port: SerialPort := opened
            if sendText(&!port, "AT+NOTE\r") then
                listen(&!port)
            end if

            var builder: StringBuilder := makeStringBuilder()
            writeByte(&!builder, 26)
            let controlZ: ByteString := finalize(builder)
            if sendText(&!port, "Feed the chickens") then
                if sendText(&!port, asSpan(&controlZ)) then
                    listen(&!port)
                end if
            end if
            destroyByteString(controlZ)

            if not closeSerial(port) then
                printLn("could not close")
            end if
        when None do
            printLn("cannot open the port")
    end case

    releaseSerial(serial)
    surrenderRoot(myRoot)
    return ExitSuccess()
end main
```

Output:

    line    [AT+NOTE]
    partial [> ]
    line    []
    line    [OK]

For a device which does not send text at all, `receiveByte` gives one byte at a
time, or `None` when nothing arrives in time.

## 7. A real modem

Change `"modem"` to the name of the port, and check the speed in the device's
manual.

* The usual names are `/dev/ttyUSB0` or `/dev/ttyACM0` for USB devices, and
  `/dev/ttyS0` for a built-in port. `ls /dev/tty[UA]*` lists the USB ones.
* "Permission denied" usually means your user is not in the `dialout` group.
  Running as root also works.
* Only one program should use the port at a time. Close terminal programs such
  as `minicom`. Some systems run ModemManager, which may talk to a new modem
  by itself.
* To get from a data call back to commands, send `+++` with **no** `"\r"`,
  keeping quiet for a second before and after. A `receiveLine` with a time of
  1100 makes that pause, as long as nothing is arriving.

The module was tested with a pretend modem, not with real hardware.

## 8. Try breaking it

* In `Open.aum`, delete the lines that call `closeSerial`. The program will not
  compile.
* Change the speed to 1000. `openSerial` refuses it.
* Take `"\r"` out of `Note.aum`. The modem never sees the end of the command.

## 9. What the module cannot do yet

There is no choosing parity, stop bits or flow control, no control of the DTR
and RTS wires, no way to wait for the port and the keyboard at the same time,
and no Windows support.
