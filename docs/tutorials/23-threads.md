# Threads

This tutorial follows [Borrowing and regions](22-borrowing.md). Read
[Linear types, gently](15-linear-types.md) first if you have not.

A program normally does one thing at a time. A **thread** lets it do another
thing alongside. The library `Standard.Thread` uses the threads of your C
library (glibc, musl or dietlibc).

## 1. Start and join

`start` runs a function in a new thread. `join` waits for the thread to finish
and gives you what the function returned. Save this as `First.aum`:

<!-- file: First.aum -->
```ada
import Standard.Thread (Thread, start, join)

function square(n: Int32): Int32
    return n * n
end square

function main(): ExitCode
    let worker: Thread[Int32, Int32] := start(square, 12)
    printLn("The thread is working.")
    printLn(join(worker))
    return ExitSuccess()
end main
```

Compile it together with the library, then run it. `$S` is a short name for the
folder of the standard library in your copy of austral-c:

    S=standard/src
    ./austral-c compile $S/Thread.aui,$S/Thread.aum First.aum --entrypoint=First:main --output=first
    ./first

Output:

    The thread is working.
    144

Read `Thread[Int32, Int32]` as "a thread which takes an `Int32` and returns an
`Int32`".

## 2. Giving a thread more than one value

The function a thread runs takes **one** value. If you need more, put them in a
record. This program also runs two threads at once. Save it as `Sums.aum`:

<!-- file: Sums.aum -->
```ada
import Standard.Thread (Thread, start, join)

record Range: Free
    first: Int32
    last: Int32
end Range

function add(range: Range): Int32
    let { first: Int32, last: Int32 } := range
    var total: Int32 := 0
    var i: Int32 := first
    while i <= last do
        total := total + i
        i := i + 1
    end while
    return total
end add

function main(): ExitCode
    let low: Thread[Range, Int32] := start(add, Range(first => 1, last => 10))
    let high: Thread[Range, Int32] := start(add, Range(first => 11, last => 20))
    let a: Int32 := join(low)
    let b: Int32 := join(high)
    printLn(a + b)
    return ExitSuccess()
end main
```

    ./austral-c compile $S/Thread.aui,$S/Thread.aum Sums.aum --entrypoint=Sums:main --output=sums
    ./sums

Output:

    210

The two threads may run in either order, or at the same time. The answers come
back in the order you `join` them.

## 3. Sharing a value: the mutex

Suppose two threads add to the same counter. If both read 5 at the same moment,
both write 6, and one addition is lost. A **mutex** stops this: only one thread
at a time may use the value inside it.

| Function | What it does |
|---|---|
| `makeMutex(value)` | puts the value inside a new mutex |
| `update(mutex, change)` | locks, replaces the value with `change(value)`, unlocks |
| `get(mutex)` | locks, copies the value, unlocks |
| `destroyMutex(mutex)` | finishes with the mutex and returns the value |

You never lock or unlock by hand, so you cannot forget to. Save this as
`Counter.aum`:

<!-- file: Counter.aum -->
```ada
import Standard.Thread (Thread, Mutex, start, join, makeMutex, update, get, destroyMutex)

function addOne(n: Int32): Int32
    return n + 1
end addOne

generic [R: Region]
function count(counter: &[Mutex[Int32], R]): Unit
    var i: Int32 := 0
    while i < 10000 do
        update(counter, addOne)
        i := i + 1
    end while
    return nil
end count

function main(): ExitCode
    let counter: Mutex[Int32] := makeMutex(0)
    borrow shared: &[Mutex[Int32], R] := &counter do
        let action: Fn[&[Mutex[Int32], R], Unit] := count
        let one: Thread[&[Mutex[Int32], R], Unit] := start(action, shared)
        let two: Thread[&[Mutex[Int32], R], Unit] := start(action, shared)
        join(one)
        join(two)
        printLn(get(shared))
    end borrow
    let last: Int32 := destroyMutex(counter)
    return ExitSuccess()
end main
```

    ./austral-c compile $S/Thread.aui,$S/Thread.aum Counter.aum --entrypoint=Counter:main --output=counter
    ./counter

Output:

    20000

What is new here:

* Both threads are lent the **same** mutex, with `&counter`. It is a reading
  loan, which may be given out many times.
* `count` works for any region, so it is `generic`. To hand it to `start`, first
  name it with its full type, as `action` does.
* The loan must outlast the threads, so both are joined before `end borrow`.

## 4. Mistakes the compiler catches

Delete `join(two)` from `Counter.aum`:

    The linear variable `two` is never consumed.

Delete `printLn(join(worker))` from `First.aum`:

    `worker` is not consumed before this return.

A thread is a linear value, so you cannot forget to wait for it. In the same way
you cannot forget `destroyMutex`.

## 5. Mistakes it does not catch

**Do not give a thread a changing loan (`&!`), a `Span` or a `Pointer`.** The
compiler allows it, but the rest of your program could then use the same memory
at the same moment. Give a thread its own value, or a mutex.

Also:

* `change` in `update` takes only the old value. There is no way yet to pass it
  something extra, such as "add this number".
* Output from two threads can appear in any order.
* If you use GTK, call it from one thread only.

## 6. Other C libraries

The same programs work with musl and dietlibc. Choose the compiler with `CC`:

    CC="musl-gcc -static" ./austral-c compile ...
    CC="diet -Os gcc" ./austral-c compile ...

You do not need to add `-lpthread`; austral-c does it.
