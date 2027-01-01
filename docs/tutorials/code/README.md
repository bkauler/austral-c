# Tutorial code

The complete programs from the tutorials, one folder for each tutorial. Where a
tutorial has a second program with the same file name, it is in `second/`.

These files are written by `docs/tutorials/build.py` from the tutorials, so make
changes in the `.md` files, then run it again.

To compile one, use the command in its tutorial. For example, from the top of
the repository, after `make`:

    cd docs/tutorials/code/01-hello-world
    ../../../../austral-c compile Hello.aum --entrypoint=Hello:main --output=/tmp/hello
    /tmp/hello

Where a tutorial uses the standard library, set `S=../../../../standard/src`
before its `LIBS=` line.
