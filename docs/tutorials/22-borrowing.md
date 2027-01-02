# Borrowing and regions

This tutorial follows [Calling C](21-calling-c.md). It goes further than
[Linear types, gently](15-linear-types.md), which you should read first.

## 1. The rules in one place

A **borrow** is a loan of a value. The type of a loan is a **reference**.

| Written | Type | You may |
|---|---|---|
| `&x` | `&[T, R]` | read |
| `&!x` | `&![T, R]` | read and change |
| `&~ref` | `&![T, R]` | lend a changing loan on again |

* While a value is on loan, it cannot be handed over or destroyed.
* While it is on a changing loan, it cannot be borrowed a second time.
* A loan ends before the value does. A reference cannot be kept for later.

## 2. Lending on

A function which receives `&![Score, R]` holds the loan. Passing it to another
function hands the loan over, so it can only be done once. Use `&~` to lend it
and keep it. Save this as `Score.aum`:

<!-- file: Score.aum -->
```ada
record Score: Linear
    points: Int32
end Score

generic [R: Region]
function show(score: &[Score, R]): Unit
    printLn(score->points)
    return nil
end show

generic [R: Region]
function addPoint(score: &![Score, R]): Unit
    score->points := score->points + 1
    return nil
end addPoint

-- `score` is already a loan. &~ lends it on, so that it can be used again.
generic [R: Region]
function addTwo(score: &![Score, R]): Unit
    addPoint(&~score)
    addPoint(score)
    return nil
end addTwo

function main(): ExitCode
    var score: Score := Score(points => 0)
    addTwo(&!score)
    show(&score)
    let { points: Int32 } := score
    return ExitSuccess()
end main
```

    ./austral-c compile Score.aum --entrypoint=Score:main --output=score
    ./score

Output:

    2

Change the first `addPoint(&~score)` to `addPoint(score)`. The second use is
then refused:

    `score` was already consumed.

The first call took the loan with it, so there was nothing left for the second.

A handy habit: write `&~` on every use of a changing loan except the last.

## 3. A loan which lasts for several lines

`&!score` in a call lasts only for that call. A `borrow` statement gives the
loan a name, and it lasts until `end borrow`. Save this as `Block.aum`:

<!-- file: Block.aum -->
```ada
record Score: Linear
    points: Int32
end Score

generic [R: Region]
function addPoint(score: &![Score, R]): Unit
    score->points := score->points + 1
    return nil
end addPoint

function main(): ExitCode
    var score: Score := Score(points => 0)
    borrow ref: &![Score, loan] := &!score do
        addPoint(&~ref)
        addPoint(&~ref)
        printLn(ref->points)
    end borrow
    let { points: Int32 } := score
    return ExitSuccess()
end main
```

    ./austral-c compile Block.aum --entrypoint=Block:main --output=block
    ./block

Output:

    2

`loan` is the name of the region, that is, of this particular stretch of time.
You can choose any name.

## 4. Why regions have names

A function can give back a reference to part of what it was lent. The region in
its type says which loan the answer comes from. Save this as `Best.aum`:

<!-- file: Best.aum -->
```ada
record Team: Free
    red: Int32
    blue: Int32
end Team

-- The answer is a loan taken from `team`, so it lasts no longer than that one.
generic [R: Region]
function better(team: &[Team, R]): &[Int32, R]
    if team->red > team->blue then
        return &(team->red)
    end if
    return &(team->blue)
end better

function main(): ExitCode
    let team: Team := Team(red => 3, blue => 8)
    printLn(!better(&team))
    return ExitSuccess()
end main
```

    ./austral-c compile Best.aum --entrypoint=Best:main --output=best
    ./best

Output:

    8

* The parameter and the answer both say `R`, so the answer is only good while
  the loan of `team` lasts.
* `&(team->red)` is a reference to one field.
* `!` reads the value a reference points at.

If a function takes two loans, with regions `R` and `S`, and says it returns
`&[Score, R]`, it may not return the other one:

    Type mismatch: expected &[Score, R], got &[Score, S].

## 5. Messages and what they mean

| Message | Meaning |
|---|---|
| `` `score` is already borrowed. `` | a second loan while a changing one is out |
| `` `score` is consumed while borrowed. `` | you tried to use it up before the loan ended |
| `` Cannot borrow `t`: it was already consumed. `` | there is nothing left to lend |
| ``Cannot borrow the immutable variable `x` mutably.`` | use `var`, not `let` |

The first happens with `both(&!score, &!score)`. The second happens if you call a
function which takes `score` itself inside a `borrow` of it.

## 6. When in doubt

Lend with `&` if the function only looks, `&!` if it changes, and hand the value
over only if the function is meant to finish with it.

This is the last tutorial in the language series. The specification, in
`spec/austral-c`, has every rule in full.
