# Generics and type classes

This tutorial follows [Writing your own module](19-modules.md). It needs no
libraries.

## 1. Why

Suppose you write a function which swaps two numbers, and then you need one
which swaps two words. The code is the same, and only the type differs.
**Generics** let you write it once. **Type classes** help when the code does
differ from type to type, but you want to call it by one name.

## 2. A generic record and function

Save this as `Pairs.aum`:

<!-- file: Pairs.aum -->
```ada
record Pair[T: Free]: Free
    first: T
    second: T
end Pair

generic [T: Free]
function swap(pair: Pair[T]): Pair[T]
    return Pair(first => pair.second, second => pair.first)
end swap

function main(): ExitCode
    let numbers: Pair[Int32] := swap(Pair(first => 1, second => 2))
    printLn(numbers.first)
    let words: Pair[Span[Nat8, Static]] := swap(Pair(first => "salt", second => "pepper"))
    printLn(words.first)
    return ExitSuccess()
end main
```

    ./austral-c compile Pairs.aum --entrypoint=Pairs:main --output=pairs
    ./pairs

Output:

    2
    pepper

* `record Pair[T: Free]: Free` is a pair of "some type", called `T`.
* `generic [T: Free]` before a function says the same for the function.
* You do not say what `T` is when you call `swap`. The compiler works it out
  from what you pass.
* `Pair[Int32]` is a pair of numbers.

`T` stands for one type at a time. Change the second `2` to `"two"`:

    Type mismatch: expected Int32, got Span[Nat8, Static].

## 3. Free, Linear and Type

The word after `T:` says which types are allowed.

| You write | `T` may be | Inside the function |
|---|---|---|
| `T: Free` | numbers, `Bool` and other free types | copy it or ignore it |
| `T: Linear` | linear types | use it exactly once |
| `T: Type` | either | use it exactly once, to be safe |

So a `generic [T: Free]` function refuses a ticket:

    Type parameter `T` cannot be bound to Ticket: wrong universe.

"Universe" is the specification's word for these three groups.

## 4. What a generic function cannot do

Inside `swap`, nothing is known about `T` except that it is free. You cannot add
two of them or print one, because not every type can be added or printed. This
is where type classes come in.

## 5. Type classes

A **type class** is a list of functions, called **methods**, which a type can
provide. An **instance** is how one type provides them. Save this as
`Describe.aum`:

<!-- file: Describe.aum -->
```ada
typeclass Describe(T: Free)
    method describe(value: T): Unit
end Describe

record Dog: Free
    age: Int32
end Dog

record Boat: Free
    length: Int32
end Boat

instance Describe(Dog)
    method describe(value: Dog): Unit
        print("A dog, aged ")
        printLn(value.age)
        return nil
    end describe
end Describe

instance Describe(Boat)
    method describe(value: Boat): Unit
        print("A boat, metres long: ")
        printLn(value.length)
        return nil
    end describe
end Describe

-- Works for any type which has a Describe instance.
generic [T: Free(Describe)]
function describeTwice(value: T): Unit
    describe(value)
    describe(value)
    return nil
end describeTwice

function main(): ExitCode
    describe(Dog(age => 3))
    describeTwice(Boat(length => 7))
    return ExitSuccess()
end main
```

    ./austral-c compile Describe.aum --entrypoint=Describe:main --output=describe
    ./describe

Output:

    A dog, aged 3
    A boat, metres long: 7
    A boat, metres long: 7

* `typeclass Describe(T: Free)` says: a type in this class has a method
  `describe`.
* Each `instance` writes that method for one type.
* Calling `describe(Dog(age => 3))` picks the dog's version. The choice is made
  when the program is compiled.
* `generic [T: Free(Describe)]` means "any free type which has a `Describe`
  instance". Now the function may call `describe`.

An instance ends with the name of its class: `end Describe`.

## 6. Mistakes

| Change to `Describe.aum` | Message |
|---|---|
| Call `describeTwice(10)` | ``No instance of `Describe` for Int32.`` |
| Write `generic [T: Free]` on `describeTwice` | `` `T` is not constrained to implement `Describe`. `` |

## 7. Where you have seen generics

`Option[Int32]` and `Either[Span[Nat8, Static], Ticket]` from earlier tutorials
are generic unions. `Buffer[Nat8]` in the standard library is a generic list.
The `[R: Region]` you write for borrowing is the same idea, applied to how long
a loan lasts.

Next: [Calling C](21-calling-c.md).
