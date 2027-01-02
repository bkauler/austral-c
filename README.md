# austral-c

A compiler for the [Austral](https://austral-lang.org/) programming language,
written in C. It generates C and runs your C compiler on it. OCaml is not used.

austral-c is an independent project derived from the original OCaml compiler.
It is not part of, or endorsed by, the Austral project. See `NOTICE`.

## Acknowledgement
Austral was designed and written by Fernando Borretti, with contributors to the
Austral project: https://austral-lang.org/ and
https://github.com/austral/austral. austral-c is built on their work.

## Build and use
Needs make and a C compiler (GCC or Clang).

    make
    ./austral-c compile [A.aui,]A.aum ... --entrypoint=Module:name --output=prog
    ./austral-c compile ... --target-type=c --output=prog.c    # C only
    ./austral-c compile ... --output=prog --keep-c             # program, and prog.c
    ./austral-c check [--list] [A.aui,]A.aum ...               # check only
    ./austral-c parse [--dump] file.aui file.aum ...

List dependencies first. Austral.Pervasive and Austral.Memory are built in.
`compile` writes prog.c next to prog and runs $CC (default cc).

## Static programs and other C libraries
`compile` uses the command in $CC, so no extra option is needed:

    CC="gcc -static -s"       ./austral-c compile ...   # glibc
    CC="musl-gcc -static -s"  ./austral-c compile ...   # Debian: musl-tools
    CC="diet -Os gcc -s"      ./austral-c compile ...   # Debian: dietlibc-dev

The compiler itself can be built the same way, for example
`make CC="musl-gcc -static"`. A C compiler is still needed to use it.

Built with dietlibc for x86_64, the statically-linked compiler executable
austral-c is only 198KB (after stripping).
Compiled like this: `make CC="diet -Os gcc"`

musl is MIT licensed. dietlibc is GPLv2: if you distribute a program linked
with it, you must meet the GPL's terms.

## Layout
    src/       the compiler
    tools/     the syntax converter
    standard/  standard library and its tests
    examples/  example programs (`make examples`)
    test/      test programs (`make test`)
    docs/      problems found in the original compiler and library
    spec/austral-c/  the austral-c language specification, adapted from Fernando Borretti's
    spec/library/    reference to the standard library; after changing a .aui file,
                     rebuild it with `python3 spec/library/build.py`

## Syntax
austral-c uses a lighter syntax than the original:

    module body Hello
        function main(): ExitCode
            printLn("Hello, world!")
            return ExitSuccess()
        end main
    end module body

- No `is`, and no full stop after `end module` or `end module body`.
- `body` is optional: a `.aum` file may open with `module Name` and close with
  `end module`.
- The `module` and `end module` lines are optional. Without a `module` line,
  `Name.aum` (and `Name.aui`) is the module `Name`, so this is a whole program,
  in `Hello.aum`:

      function main(): ExitCode
          printLn("Hello, world!")
          return ExitSuccess()
      end main

  It is run with `--entrypoint=Hello:main`. Capitals count, and a file name
  that is not a valid module name, such as `hello-shell.aum`, needs the line.
  Where the line is present it wins over the file name.
- `end` can name what it closes: `end main` for a function or method,
  `end Point` for a record, union, typeclass or instance. It is optional but
  recommended, and a wrong name is an error. `if`, `case`, `while`, `for` and
  `borrow` blocks still close with `end if` and so on.
- A statement ends at the end of its line. `;` is needed only to put two
  statements on one line, as in a shell.
- A binary operator, or the `(` of a call, must be on the same line as what
  comes before it. To split an expression, break after the operator.
- A `\` at the very end of a line joins it to the next, as in a shell, so a
  line may be split anywhere between two words or symbols.
- A value on its own is not a statement; calls and borrows are.
- `n-1` subtracts, with or without spaces.
- `break` and `continue` work in `while` and `for` loops, and take a number as
  in a shell: `break 2` leaves two nested loops.

The original syntax is still accepted for now, and will be removed later.
To convert your own files (`.aum`, `.aui`, or ` ```ada ` blocks in `.md`),
which also flattens modules and names each `end` (by the indentation, so check
that the result compiles):

    make convert-syntax
    ./convert-syntax FILE...

Converted code will not compile with the original Austral compiler.

## Differences from the original
- `ByteString` keeps its name (the original renamed it to `String`), leaving
  room for a separate UTF-8 string type.
- Only a `pragma Unsafe_Module;` module may use `@embed` or `Foreign_Import`.
- The type written in a `borrow` statement must match.
- Regions and type variables must match exactly.
- Instance methods must match the typeclass, and all must be present.
- A variable cannot be assigned to while it is borrowed, or used in its own
  initialiser.
- Every function, including a foreign export, must end in a return.
- In the standard library, a use-after-free in `Buffer` is fixed, and writing
  an empty string or filling an empty buffer no longer aborts.

The older borrow syntax is accepted as well as the current one:

    borrow x as r in R do ... end      -- read
    borrow! x as r in R do ... end     -- write
    borrow~ r as s in R do ... end     -- reborrow

## Limits
- The safety checks have not been proved or audited. Do not treat a successful
  compile as proof that a program is memory-safe.
- Error messages are brief.
- A generic call whose type can only come from context, such as a cast on its
  result, is accepted where the original may reject it. So is an integer literal
  assigned to a non-Int32 variable.
- Only code reachable from the entry point and foreign exports is generated.
- The compiler does not free memory; it runs once and exits.

## Licence
Apache 2.0 with LLVM exceptions. See `LICENSE`.
