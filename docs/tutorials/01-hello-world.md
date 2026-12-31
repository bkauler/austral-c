# Austral "Hello, World!", one piece at a time

This is for you if you have done an introductory programming course, or know a
little C, Python or BASIC, and have never seen Austral.

These tutorials use the syntax of `austral-c`, which is lighter than that of the
original Austral compiler. Code here will not compile with the original.

You will write a small program, run it, take it apart line by line, break it on
purpose, and then extend it.

## 1. Get the compiler

You need `git`, `make` and a C compiler (GCC or Clang). On Debian, Devuan or
Ubuntu, `sudo apt install git build-essential` provides them.

    git clone https://github.com/bkauler/austral-c
    cd austral-c
    make

You now have a program called `austral-c` in this directory. It is a
**compiler**: it reads your whole program, checks it, translates it to C, and
asks your C compiler to turn that into an executable.

If you come from Python or BASIC, this is the main difference in how you work.
You do not "run the source file". You compile it, then run the result.

## 2. Write, compile, run

In the `austral-c` directory, make a file called `hello.aum` containing:

```ada
module body Hello
    function main(): ExitCode
        printLn("Hello, world!")
        return ExitSuccess()
    end
end module body
```

Compile it, then run it:

    ./austral-c compile hello.aum --entrypoint=Hello:main --output=hello
    ./hello

You should see:

    Hello, world!

The parts of the compile command are:

| Part | Meaning |
|---|---|
| `compile` | Build a program |
| `hello.aum` | The source file. `.aum` means "Austral module body" |
| `--entrypoint=Hello:main` | Start at function `main` in module `Hello` |
| `--output=hello` | Name of the executable to create |

You will also find `hello.c`, the C that was generated. You can ignore it, or
look through it out of curiosity. Your few lines are near the end, among a few
hundred lines of supporting code.

## 3. The program, line by line

### The overall shape

The program is two boxes, one inside the other:

```
module body Hello               <- open the module
    function main(): ExitCode       <- open the function
        ...statements...
    end                             <- close the function
end module body                 <- close the module
```

C marks a box with `{` and `}`. Python uses indentation. Austral uses words.
The indentation in Austral is only there for people; the compiler ignores it.

### `module body Hello`

A **module** is a named collection of code. All Austral code lives in a module,
even a three-line program.

* `module body` says "here is the working code of a module".
* `Hello` is the name you chose. It does not have to match the file name.
  Names may contain dots, such as `Example.HelloWorld`, to group related
  modules.

### How blocks open and close

A heading, such as `module body Hello`, needs nothing after it: its contents
start on the following lines. Some statements inside a function end their
heading with a word:

| You write | It closes with |
|---|---|
| `module body Name` | `end module body` |
| `function name(): Type` | `end` |
| `if condition then` | `end if` |
| `while condition do` | `end while` |
| `for i from 1 to 10 do` | `end for` |

### `function main(): ExitCode`

* `function` starts a function: a named piece of code that can be called.
* `main` is its name. `main` is the custom, but it is the `--entrypoint`
  option, not the name, that decides where the program starts.
* `()` holds the parameters (the inputs). This function has none.
* `: ExitCode` is the **return type**: the kind of value the function hands
  back.

Austral puts the type **after** the name:

```
C:        int add(int a, int b)
Austral:  function add(a: Int32, b: Int32): Int32
```

The function where a program starts must return an `ExitCode`.

### `printLn("Hello, world!")`

* `printLn` means "print, then start a new line". Capitals matter: `println`
  is a different name, and does not exist.
* `"Hello, world!"` is a **string**, written in double quotes. Single quotes
  around text are not accepted.
* The end of the line ends the statement.

`printLn` has a relative, `print`, which does not start a new line.

### `return ExitSuccess()`

This ends the function and tells the operating system that the program worked.

`ExitCode` is a type with exactly two possible values:

| Value | Meaning | Exit status seen by the shell |
|---|---|---|
| `ExitSuccess()` | It worked | 0 |
| `ExitFailure()` | Something went wrong | 1 |

You can see the status by typing `echo $?` straight after running a program.

The `()` is required. `ExitSuccess` is not a plain constant; you "make" the
value by writing it like a function call with nothing in it.

Every function in Austral must end with `return`, including one that has
nothing useful to return.

### `end` and `end module body`

`end` closes the function. `end module body` closes the module.

The closing words say what is being closed (`end if`, `end for`,
`end module body`), so that in a long program you can tell which `end` belongs
to what. Function declarations are the exception: they close with a plain
`end`.

### Lines and semicolons

It works much like a shell script:

* One statement per line, with nothing at the end.
* Use `;` to put two statements on one line:

      print("Hello, "); printLn("world!")

* To split a long expression, break **after** the operator, so that the line is
  visibly unfinished:

      let total: Int32 := first +
          second

* Keep the `(` of a call on the same line as the function's name.

## 4. Where do `printLn` and friends come from?

You did not write `printLn`, and you did not `import` it (Austral's equivalent
of C's `#include` or Python's `import`). So where is it?

It is in a small module **built into the compiler**, called
`Austral.Pervasive`. ("Pervasive" means "available everywhere".) Every module
can use it automatically. It provides, among other things, `print`, `printLn`,
`ExitCode`, `ExitSuccess` and `ExitFailure`.

The **standard library**, in the `standard/` directory, is different. It is
ordinary Austral code in separate files. To use any of it you must do two
things:

1. `import` what you want at the top of your source file.
2. List the library files on the compile command line.

Hello World needs neither.

The file `examples/hello-world/Makefile` does list ten standard library
modules. This program uses none of them. The other examples have the same
list, and you can compile Hello World without it:

    ./austral-c compile examples/hello-world/HelloWorld.aum \
        --entrypoint=Example.HelloWorld:main --output=hello2

## 5. Where is the `.aui` file?

A module can be written as two files:

| File | Name | Contains | C comparison |
|---|---|---|---|
| `.aui` | module **interface** | What other modules are allowed to use | a `.h` header |
| `.aum` | module **body** | The actual code | a `.c` file |

The `.aui` file is **optional**. The rule is:

* **No `.aui` file:** everything in the module is public.
* **With a `.aui` file:** only what it mentions is public. The rest of the
  module is private.

With one module and nobody else using it, there is nothing to hide, so one
file is enough.

The repository's example has an interface, `HelloWorld.aui`:

```ada
module Example.HelloWorld
    function main(): ExitCode
end module
```

Compare it with the body:

* It starts with `module`, not `module body`, and ends with `end module`.
* The function has no contents and no `end`: the interface says that `main`
  **exists**, not what it **does**. (This is the same as a prototype in C.)

To compile with both files, join them with a comma and **no space**, interface
first:

    ./austral-c compile \
        examples/hello-world/HelloWorld.aui,examples/hello-world/HelloWorld.aum \
        --entrypoint=Example.HelloWorld:main --output=hello2

The entry point uses the module's full name, `Example.HelloWorld`.

## 6. Break it on purpose

Compiler messages are easier to understand when you already know what you did
wrong. Make one change at a time to `hello.aum`, compile, read the message,
then undo it.

| Change | Message |
|---|---|
| Put `return` on the same line as `printLn(...)`, without a `;` | `hello.aum:3: Error during parse: expected a new line.` |
| Write `println` | ``hello.aum:3: Nothing callable is named `println`.`` |
| Write `ExitSuccess` without `()` | ``hello.aum:4: No variable named `ExitSuccess`.`` |
| Delete the `return` line | ``hello.aum:2: `main` does not end in a return statement.`` |
| Delete the function's `end` | `hello.aum:5: Error during parse: expected a new line.` |
| Write `end module` without `body` | `hello.aum:7: Error during parse: expected 'body'.` |

The number after the file name is the line where the compiler **noticed** the
problem. A missing `end` shows this well: the compiler takes the `end` of
`end module body` to be the end of your function, then finds `module` where it
expected a new line. When a message seems to make no sense, look above.

## 7. Grow it: a second program

Replace the contents of `hello.aum` with:

```ada
module body Hello
    -- A comment starts with two dashes and runs to the end of the line.

    function greet(): Unit
        print("Hello, ")
        printLn("world!")
        return nil
    end

    function main(): ExitCode
        let answer: Int32 := 6 * 7
        var count: Index := 1

        greet()

        print("The answer is ")
        printLn(answer)

        count := count + 2
        for i from 1 to count do
            printLn(i)
        end for

        return ExitSuccess()
    end
end module body
```

Compile and run it with the same two commands as before. The output is:

    Hello, world!
    The answer is 42
    1
    2
    3

What is new:

* **`Unit` and `nil`.** `greet` has nothing to report, so its return type is
  `Unit`, a type with only one value, called `nil`. It is like `void` in C,
  except that you still write `return nil`.
* **`let` and `var`.** `let` makes a name whose value cannot be changed. `var`
  makes one that can. Try adding `answer := 0` and see what the compiler says.
* **Types are written out.** You say `answer: Int32` (a 32-bit whole number).
  Python would work this out for you; Austral asks you to state it.
* **`Index`** is a whole number that cannot be negative, used for counting and
  positions. A `for` loop requires it; an `Int32` is refused there.
* **`:=`** stores a value. A single `=` is used to compare two values.
* **`for i from 1 to count do`** includes both ends, as in BASIC's
  `FOR I = 1 TO N`.

## 8. Two things you will meet next

**`RootCapability`.** Look at `examples/greet/Greet.aum`, which reads your name
from the keyboard. Its `main` is written `main(root: RootCapability)`. A
**capability** is a value that acts as permission to do something, such as
using the terminal. `printLn` is a shortcut that needs none, which keeps
Hello World short.

**Linear types.** Some values must be used up exactly once, and
`RootCapability` is one of them. If you accept `root` and then ignore it, the
compiler refuses:

    `root` is not consumed before this return.

The cure is to call `surrenderRoot(root)` before returning. This "use it
exactly once" rule is the central idea of Austral: it lets the compiler catch
forgotten and twice-released resources before the program runs. It deserves a
tutorial of its own.

## Optional: syntax highlighting

* **Geany:** follow `editor/geany/README.md` in austral-c.
* **Vim:** the original project provides
  [`editor/austral.vim`](https://github.com/austral/austral/tree/master/editor/austral.vim).

## Further reading

* The language specification, in the `spec/` directory of austral-c. It is
  precise rather than gentle, but its "Rationale" part explains why the syntax
  looks the way it does.
* [austral-lang.org](https://austral-lang.org/), the home of the original
  project.
