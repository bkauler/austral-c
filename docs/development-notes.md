# Development notes

Notes for carrying on the work in a new conversation with an AI assistant, or
for anyone else who joins.

## How we work

- The assistant sends numbered `git format-patch` files (next: 0054). Apply with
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
- It is not yet known whether the compiler can stay unchanged: a thread needs a
  function and its data passed to `pthread_create`, and a generic function with
  borrowed state cannot be passed as a value.
- dietlibc and older glibc need `-lpthread`.
- All GTK calls must come from one thread. A GUI timer needs no threads.

## On hold

Recursive delete in the file library, and a NiGui port.
