# Development notes

Notes for carrying on the work in a new conversation with an AI assistant, or
for anyone else who joins.

## Earlier conversations

Saved as PDF in `docs/ai-chats/`. Search them for the topic you need rather
than reading them all.

- `claude-ai-chat-20261230.pdf`: porting the compiler from OCaml to C.
- `claude-ai-chat-20270103.pdf`: syntax changes, standard library, GUI,
  tutorials and threads.

## How we work

- The assistant sends numbered `git format-patch` files (next: 0059). Apply with
  `git am 00NN-Name.patch`, then `make` if the compiler changed, then push.
- Keep each step small, and deliver something to push as soon as it works.
- Prefer pure Austral to C, except where the operating system needs C.
- Tutorials are for readers with very basic coding skills.
- Every compiler message quoted in a tutorial is checked by running it.

## Checks before a patch

    make -s && make -s test
    make -s -C standard -B          # then run standard/test_bin in an empty folder
    python3 docs/tutorials/build.py --check
    python3 spec/library/build.py   # after changing a .aui file
    sh spec/austral-c/build.sh      # after changing the language specification

Edit only the tutorial `.md` files; `build.py` writes the `.html` and `code/`.
Do not commit built programs. Running `make` inside `examples/` changes
tracked files.

## C helpers

- `src/os_helpers.h` holds C written into programs whose foreign imports start
  with `au_os_`, `au_os_serial_` or `au_os_gtk_`.
- Helpers must not include `stdio.h`, `string.h` or `unistd.h`, nor clash with
  declarations which Austral modules make of `read`, `write`, `close`, `fcntl`.
- `gen_libraries()` in `src/gen.c` adds the linker options for GTK.
- `src/prelude_data.h` is `lib/prelude.c` stored as bytes.

## A pthreads library: points to settle first

- Linear types alone do not prevent data races. A free value such as a `Span`
  can point at memory owned elsewhere, and nothing marks a value as unsafe to
  give to another thread.
- A thread can be started and joined with no compiler change: import
  `pthread_create` with the thread function typed as `Fn[Pointer[T],
  Pointer[T]]`. Tried on x86-64 with glibc (gcc, clang), musl and dietlibc.
- A program which imports a `pthread_` function is linked with `-lpthread`.
  With dietlibc 0.34 (Debian) such a program crashed in `exit()`, even in plain
  C, so its `main` calls `fflush(0)` and `_exit()` instead. `test/thread/`
  checks this.
- `pthread_t` is `int` in dietlibc, so a library should use a C helper which
  includes `pthread.h` instead of assuming its size.
- A generic function with borrowed state cannot be passed as a value.
- All GTK calls must come from one thread. A GUI timer needs no threads.

## Standard.Thread

Start, join, and a mutex which owns its data. It declares the pthread functions
by hand in `os_thread_helpers`. Tutorial 23 covers it. Still open: condition variables; and
nothing stops a mutable reference, `Span` or `Pointer` being given to a thread.

## On hold

The File and Filesystem C helpers do not compile with dietlibc (`truncate`,
`st_atim`); not yet looked into.

Recursive delete in the file library, and a NiGui port.
