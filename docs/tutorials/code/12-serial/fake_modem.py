#!/usr/bin/env python3
"""A pretend modem, for trying serial port programs without hardware.

Run it in the directory where you will run your program. It makes a link
called "modem" which behaves like a serial port. Stop it with Ctrl-C.
"""
import os, pty, tty

master, slave = pty.openpty()
tty.setraw(slave)
if os.path.islink("modem"):
    os.remove("modem")
os.symlink(os.ttyname(slave), "modem")
print("pretend modem ready on ./modem")

echo = True
note = False            # True while a note is being typed
pending = b""

def reply(*lines):
    for line in lines:
        os.write(master, b"\r\n" + line + b"\r\n")

try:
    while True:
        pending += os.read(master, 100)
        while True:
            end = b"\x1a" if note else b"\r"
            if end not in pending:
                break
            text, pending = pending.split(end, 1)
            print("received", text)
            if note:
                note = False
                reply(b"OK")
                continue
            if echo:
                os.write(master, text + b"\r")
            command = text.upper()
            if command == b"AT":
                reply(b"OK")
            elif command == b"ATI":
                reply(b"Pretend Modem 1.0", b"OK")
            elif command == b"ATE0":
                echo = False
                reply(b"OK")
            elif command == b"ATE1":
                echo = True
                reply(b"OK")
            elif command == b"AT+NOTE":
                note = True
                os.write(master, b"\r\n> ")
            elif command == b"AT+SLEEP":
                pass            # says nothing at all
            else:
                reply(b"ERROR")
except KeyboardInterrupt:
    os.remove("modem")
