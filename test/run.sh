#!/bin/sh
# Run all tests. Usage: sh test/run.sh (from anywhere)
root=$(cd "$(dirname "$0")/.." && pwd)
bin=$root/austral-c
tmp=$(mktemp -d)
status=0

report() { echo "$1: $2 passed, $3 failed"; [ "$3" -eq 0 ] || status=1; }

# Programs that must be rejected: each is unsafe or ill-typed.
pass=0 fail=0
for f in "$root"/test/reject/*.aum; do
    "$bin" check "$f" >/dev/null 2>&1
    if [ $? -eq 1 ]; then pass=$((pass + 1))
    else fail=$((fail + 1)); echo "not rejected: $f"; fi
done
report reject $pass $fail

# Programs that must compile, run and print what NAME.out says.
pass=0 fail=0
for f in "$root"/test/accept/*.aum; do
    n=$(basename "$f" .aum)
    if "$bin" compile "$f" --entrypoint=Test:main --output="$tmp/$n" &&
            "$tmp/$n" >"$tmp/$n.out" && cmp -s "$tmp/$n.out" "${f%.aum}.out"; then
        pass=$((pass + 1))
    else fail=$((fail + 1)); echo "failed: $f"; fi
done
report accept $pass $fail

# Suites: a test with austral-stderr.txt must not get as far as a binary if it
# is a declaration error; the rest must pass `check`.
pass=0 fail=0
for d in "$root"/test/suites/*/*/; do
    specs=
    for m in "$d"*.aum; do
        b=${m%.aum}
        [ "$(basename "$b")" = Test ] && continue
        if [ -f "$b.aui" ]; then specs="$specs $b.aui,$m"; else specs="$specs $m"; fi
    done
    if [ -f "${d}Test.aui" ]; then specs="$specs ${d}Test.aui,${d}Test.aum"
    else specs="$specs ${d}Test.aum"; fi
    if "$bin" check $specs >/dev/null 2>&1; then accepted=1; else accepted=0; fi
    if [ -f "${d}austral-stderr.txt" ]; then
        # only declaration errors are certain to be found by `check`
        if [ $accepted -eq 0 ] || ! grep -q 'Declaration Error' "${d}austral-stderr.txt"
        then pass=$((pass + 1))
        else fail=$((fail + 1)); echo "not rejected: $d"; fi
    elif [ $accepted -eq 1 ]; then pass=$((pass + 1))
    else fail=$((fail + 1)); echo "rejected: $d"; fi
done
report check $pass $fail

# Suites that should run: compare output with what is expected.
pass=0 fail=0
for dir in "$root"/test/suites/*/*/; do
    dir=${dir%/}
    [ -f "$dir/austral-stderr.txt" ] && continue
    id=$(basename "$(dirname "$dir")")_$(basename "$dir")
    if [ -f "$dir/cli.txt" ]; then
        files=$(sed -e 's/.*--target-type=c//' -e 's/--entrypoint.*//' -e "s|\$DIR|$dir|g" "$dir/cli.txt")
    elif [ -f "$dir/Test.aui" ]; then files="$dir/Test.aui,$dir/Test.aum"
    else files="$dir/Test.aum"; fi
    ok=0
    if "$bin" compile $files --entrypoint=Test:main --target-type=c --output="$tmp/$id.c" 2>/dev/null &&
            ${CC:-cc} -w -o "$tmp/$id.bin" "$tmp/$id.c"; then
        # one test prints its own name, as given by the original test runner
        run=/tmp/austral_e2e_$id.bin
        cp "$tmp/$id.bin" "$run"
        timeout 20 "$run" >"$tmp/$id.out" 2>"$tmp/$id.err"
        code=$?
        rm -f "$run"
        if [ -f "$dir/program-stderr.txt" ]; then
            [ $code -ne 0 ] && [ "$(cat "$tmp/$id.err")" = "$(cat "$dir/program-stderr.txt")" ] && ok=1
        elif [ $code -eq 0 ]; then
            if [ -f "$dir/program-stdout.txt" ]; then
                [ "$(cat "$tmp/$id.out")" = "$(cat "$dir/program-stdout.txt")" ] && ok=1
            else ok=1; fi
        fi
    fi
    if [ $ok -eq 1 ]; then pass=$((pass + 1))
    else fail=$((fail + 1)); echo "failed: $dir"; fi
done
report run $pass $fail

# The standard library and its own tests.
pass=0 fail=0
if (cd "$root/standard" && "$bin" compile \
        $(sed -n '/^MODULES/,/Main.aum/p' Makefile | grep -o '[^[:space:]]*\.aui,[^[:space:]]*\.aum') \
        --entrypoint=Standard.Test:Main --output="$tmp/std") &&
        (cd "$tmp" && ./std >std.log 2>&1); then pass=1
else fail=1; tail -5 "$tmp/std.log" 2>/dev/null; fi
report standard $pass $fail

# The syntax converter: check its output, and that a second run changes nothing.
pass=0 fail=0
for f in "$root"/test/convert/*.in; do
    n=${f%.in}
    cp "$f" "$tmp/c.${n##*.}"
    "$root/convert-syntax" "$tmp/c.${n##*.}" >/dev/null
    "$root/convert-syntax" "$tmp/c.${n##*.}" >/dev/null
    if cmp -s "$tmp/c.${n##*.}" "$n.out"; then pass=$((pass + 1))
    else fail=$((fail + 1)); echo "failed: $f"; fi
done
report convert $pass $fail

# Mistakes that must stay errors now that `;` is optional.
pass=0 fail=0
for body in 'let t: Int32 := a b' 'a' 'let t: Int32 := a\n-b'; do
    printf 'module body T\n function main(): ExitCode\n let a: Int32 := 1\n let b: Int32 := 2\n '"$body"'\n return ExitSuccess()\n end\nend module body\n' >"$tmp/s.aum"
    if "$bin" check "$tmp/s.aum" >/dev/null 2>&1; then fail=$((fail + 1)); echo "accepted: $body"
    else pass=$((pass + 1)); fi
done
report syntax $pass $fail

# `body` is optional in a .aum file, and still not allowed in a .aui file.
pass=0 fail=0
printf 'module T\n function main(): ExitCode\n return ExitSuccess()\n end\nend module\n' >"$tmp/s.aum"
if "$bin" check "$tmp/s.aum" >/dev/null 2>&1; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "rejected: module without body"; fi
printf 'module body T\nend module\n' >"$tmp/s.aui"
if "$bin" check "$tmp/s.aui,$tmp/s.aum" >/dev/null 2>&1; then fail=$((fail + 1)); echo "accepted: module body in .aui"
else pass=$((pass + 1)); fi
report body $pass $fail

# The `module` line is optional: the file name then names the module.
pass=0 fail=0
printf 'function main(): ExitCode\n return ExitSuccess()\n end\n' >"$tmp/Bare.aum"
printf '"""doc"""\nfunction main(): ExitCode\n' >"$tmp/Bare.aui"
if "$bin" compile "$tmp/Bare.aum" --entrypoint=Bare:main --output="$tmp/bare" && "$tmp/bare"
then pass=$((pass + 1)); else fail=$((fail + 1)); echo "failed: no module line"; fi
if "$bin" check "$tmp/Bare.aui,$tmp/Bare.aum"; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: no module line, with interface"; fi
# `end module` may be left out after a `module` line, not used without one.
printf 'module T\n function main(): ExitCode\n return ExitSuccess()\n end\n' >"$tmp/s.aum"
if "$bin" check "$tmp/s.aum"; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: no end module"; fi
printf 'function main(): ExitCode\n return ExitSuccess()\n end\nend module\n' >"$tmp/s.aum"
cp "$tmp/Bare.aum" "$tmp/two-words.aum"
for f in s.aum two-words.aum; do
    if "$bin" check "$tmp/$f" >/dev/null 2>&1; then fail=$((fail + 1)); echo "accepted: $f"
    else pass=$((pass + 1)); fi
done
# A pragma on the first function stays with that function.
printf 'pragma Unsafe_Module\npragma Foreign_Import(External_Name => "abs")\nfunction cAbs(x: Int32): Int32\nend\nfunction main(): ExitCode\n printLn(cAbs(-7))\n return ExitSuccess()\nend\n' >"$tmp/Ffi.aum"
if "$bin" compile "$tmp/Ffi.aum" --entrypoint=Ffi:main --output="$tmp/ffi" &&
        [ "$("$tmp/ffi")" = 7 ]; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: foreign import without module line"; fi
# A module docstring followed by the first declaration's own.
printf '"""module"""\n"""main"""\nfunction main(): ExitCode\n return ExitSuccess()\n end\n' >"$tmp/Doc.aum"
if "$bin" check "$tmp/Doc.aum"; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: two docstrings without module line"; fi
report module $pass $fail

# `end` may name what it closes; a wrong name is an error.
pass=0 fail=0
cat >"$tmp/s.aum" <<'EOF'
module T
    record R: Free
        x: Int32
    end R
    union U: Free
        case A
    end U
    typeclass C(X: Type)
        method m(x: X): Unit
    end C
    instance C(Int32)
        method m(x: Int32): Unit
            return nil
        end m
    end C
    function main(): ExitCode
        return ExitSuccess()
    end main
end module T
EOF
if "$bin" check "$tmp/s.aum"; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: named ends"; fi
for name in R U C m main T; do
    sed "s/end \(module \)\{0,1\}$name\$/end \1wrong/" "$tmp/s.aum" >"$tmp/w.aum"
    if ! cmp -s "$tmp/s.aum" "$tmp/w.aum" && ! "$bin" check "$tmp/w.aum" >/dev/null 2>&1
    then pass=$((pass + 1)); else fail=$((fail + 1)); echo "accepted: wrong name for $name"; fi
done
report end-names $pass $fail

# `+` and `-` need no spaces, and signed numbers still work.
pass=0 fail=0
cat >"$tmp/Minus.aum" <<'EOF'
function main(): ExitCode
    let n: Int32 := 10
    let m: Int32 := -1
    printLn(n-1)
    printLn(n+1)
    printLn((n)-2)
    printLn(20-3)
    printLn(n - -1)
    printLn(n*-1)
    printLn(m)
    return ExitSuccess()
end main
EOF
if "$bin" compile "$tmp/Minus.aum" --entrypoint=Minus:main --output="$tmp/minus" &&
        [ "$("$tmp/minus" | tr '\n' ' ')" = "9 11 8 17 11 -10 -1 " ]; then pass=1
else fail=1; echo "failed: minus without spaces"; fi
report minus $pass $fail

# A `\` at the end of a line joins it to the next.
pass=0 fail=0
cat >"$tmp/Join.aum" <<'EOF'
function add(a: Int32, \
             b: Int32): Int32
    return a + b
end add

function main(): ExitCode
    let total: Int32 := add \
        (1, 2) \
        + 10
    printLn(total \
        - 1)
    if total = 0 then
        skip
    else \
    if total = 13 then
        printLn(total)
    end \
        if
    return ExitSuccess()
end \
    main
EOF
if "$bin" compile "$tmp/Join.aum" --entrypoint=Join:main --output="$tmp/join" &&
        [ "$("$tmp/join" | tr '\n' ' ')" = "12 13 " ]; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: joined lines"; fi
sed 's/$/\r/' "$tmp/Join.aum" >"$tmp/w.aum"
if "$bin" check "$tmp/w.aum" >/dev/null 2>&1; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: joined lines with CRLF"; fi
# a space after the `\` is an error
sed 's/add \\$/add \\ /' "$tmp/Join.aum" >"$tmp/w.aum"
if "$bin" check "$tmp/w.aum" 2>&1 | grep -q 'w.aum:7: A `' ; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: space after a backslash"; fi
report join $pass $fail

# `break n` and `continue n`.
pass=0 fail=0
cat >"$tmp/Jump.aum" <<'EOF'
record Token: Linear
    n: Int32
end Token

function use(t: Token): Unit
    let { n: Int32 } := t
    return nil
end use

union Colour: Free
    case Red
    case Green
end Colour

-- The first loop only returns, but `break` gets out of it.
function first(limit: Index): Index
    var i: Index := 0
    while true do
        if i = limit then
            break
        end if
        i := i + 1
    end while
    return i
end first

function main(): ExitCode
    -- break 2, as in the shell
    for i from 1 to 2 do
        for j from 1 to 3 do
            if j = 2 then
                break 2
            end if
            printLn((i * 10) + j)
        end for
    end for
    -- continue in a `for` still counts up; continue 2 goes to the outer loop
    for i from 1 to 3 do
        for j from 1 to 3 do
            if i = 2 then
                continue 2
            end if
            if j = 2 then
                continue
            end if
            printLn((i * 10) + j)
        end for
    end for
    -- `continue` re-tests a `while`, and both work inside `case`
    var k: Index := 0
    while k < 10 do
        k := k + 1
        let c: Colour := if_red(k)
        case c of
            when Red do
                continue
            when Green do
                if k > 5 then
                    break
                end if
        end case
        printLn(k)
    end while
    -- a branch which jumps may use up a value which the other keeps
    var m: Index := 0
    while m < 4 do
        m := m + 1
        let t: Token := Token(n => 1)
        if m = 2 then
            use(t)
            continue
        else
            if m = 3 then
                use(t)
                break
            end if
        end if
        use(t)
        printLn(m + 100)
    end while
    printLn(first(7))
    return ExitSuccess()
end main

function if_red(k: Index): Colour
    if k = 2 then
        return Red()
    else
        return Green()
    end if
end if_red
EOF
want="11 11 13 31 33 1 3 4 5 101 7 "
for flags in "" "--keep-c"; do
    if "$bin" compile "$tmp/Jump.aum" --entrypoint=Jump:main --output="$tmp/jump" $flags &&
            [ "$("$tmp/jump" | tr '\n' ' ')" = "$want" ]; then pass=$((pass + 1))
    else fail=$((fail + 1)); echo "failed: break and continue $flags"; fi
done
# each of these must be refused, with this message
refuse() {
    cat >"$tmp/Bad.aum" <<EOF
record Token: Linear
    n: Int32
end Token

function use(t: Token): Unit
    let { n: Int32 } := t
    return nil
end use

function f(b: Bool): Unit
$1
    return nil
end f
EOF
    if "$bin" check "$tmp/Bad.aum" 2>&1 | grep -q "$2"; then pass=$((pass + 1))
    else fail=$((fail + 1)); echo "not refused: $2"; "$bin" check "$tmp/Bad.aum"; fi
}
refuse 'break' 'not inside a loop'
refuse 'while b do
break 2
end while' 'needs 2 loops'
refuse 'while b do
continue 0
end while' 'from 1 upwards'
refuse 'while b do
break
skip
end while' 'Nothing can follow'
refuse 'while b do
let t: Token := Token(n => 1)
if b then
break
end if
use(t)
end while' 'not consumed before this break'
refuse 'while b do
let t: Token := Token(n => 1)
while b do
continue 2
end while
use(t)
end while' 'not consumed before this continue'
refuse 'var t: Token := Token(n => 1)
while b do
use(t)
if b then
break
end if
t := Token(n => 2)
end while
use(t)' 'without being reassigned before this break'
refuse 'let t: Token := Token(n => 1)
while b do
if b then
use(t)
break
end if
end while
use(t)' 'without being reassigned'
refuse 'let t: Token := Token(n => 1)
while b do
if b then
use(t)
continue
end if
end while
use(t)' 'without being reassigned'
refuse 'var t: Token := Token(n => 1)
use(t)
while b do
t := Token(n => 2)
end while' 'given a new value inside it'
refuse 'var t: Token := Token(n => 1)
use(t)
while b do
if b then
t := Token(n => 2)
break
end if
end while' 'given a new value before this break'
report break $pass $fail

# A type which an interface only names can be made by its own module alone.
pass=0 fail=0
printf 'module K\n type Key: Linear\n function drop(key: Key): Unit\nend module\n' >"$tmp/K.aui"
printf 'module K\n record Key: Linear\n end\n function drop(key: Key): Unit\n  let { } := key\n  return nil\n end\nend module\n' >"$tmp/K.aum"
printf 'import K (Key, drop)\nfunction main(): ExitCode\n drop(Key())\n return ExitSuccess()\nend\n' >"$tmp/Forge.aum"
printf 'import K (drop)\nfunction main(): ExitCode\n return ExitSuccess()\nend\n' >"$tmp/Use.aum"
if "$bin" check "$tmp/K.aui,$tmp/K.aum" "$tmp/Use.aum"; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: opaque type, honest use"; fi
if "$bin" check "$tmp/K.aui,$tmp/K.aum" "$tmp/Forge.aum" >/dev/null 2>&1; then
    fail=$((fail + 1)); echo "accepted: forged opaque value"
else pass=$((pass + 1)); fi
report opaque $pass $fail

# What was printed before the program stops is not lost when piped.
pass=0 fail=0
printf 'function main(): ExitCode\n printLn("before")\n abort("stop")\n return ExitSuccess()\nend\n' >"$tmp/Stop.aum"
if "$bin" compile "$tmp/Stop.aum" --entrypoint=Stop:main --output="$tmp/stop" &&
        [ "$("$tmp/stop" 2>/dev/null)" = before ]; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: output lost on abort"; fi
report abort $pass $fail

# A branch which returns need not match the others, but must leave nothing.
pass=0 fail=0
early() {
    printf 'record T: Linear\n n: Int32\n end\nfunction drop(t: T): Unit\n let { n: Int32 } := t\n return nil\n end\nfunction f(x: Int32): Unit\n let t: T := T(n => x)\n%b return nil\n end\nfunction main(): ExitCode\n f(1)\n return ExitSuccess()\n end\n' "$1" >"$tmp/Early.aum"
    "$bin" check "$tmp/Early.aum" >/dev/null 2>&1
}
if early ' if x > 0 then\n  drop(t)\n  return nil\n end if\n drop(t)\n'; then pass=$((pass + 1))
else fail=$((fail + 1)); echo "failed: early return"; fi
for body in ' if x > 0 then\n  return nil\n end if\n drop(t)\n' \
        ' if x > 0 then\n  drop(t)\n  return nil\n end if\n' \
        ' if x > 0 then\n  drop(t)\n end if\n drop(t)\n' \
        ' while x > 0 do\n  if x > 1 then\n   break\n  else\n   drop(t)\n   return nil\n  end if\n end while\n'; do
    if early "$body"; then fail=$((fail + 1)); echo "accepted: $body"; else pass=$((pass + 1)); fi
done
report early-return $pass $fail

# A program which starts a thread links, runs and leaves cleanly.
pass=0 fail=0
for cc in "${CC:-cc}" "diet gcc"; do
    command -v ${cc%% *} >/dev/null 2>&1 || continue
    if CC=$cc "$bin" compile test/thread/Thread.aum --entrypoint=Thread:main --output="$tmp/thread" >/dev/null 2>&1 &&
            [ "$("$tmp/thread" | tr '\n' ' ')" = "in the thread 42 " ]; then pass=$((pass + 1))
    else fail=$((fail + 1)); echo "failed: thread with $cc"; fi
    if CC=$cc "$bin" compile standard/src/Thread.aui,standard/src/Thread.aum examples/threads/Threads.aum \
            --entrypoint=Threads:main --output="$tmp/threads" >/dev/null 2>&1 &&
            [ "$("$tmp/threads" | tr '\n' ' ')" = "500500 2001000 20000 " ]; then pass=$((pass + 1))
    else fail=$((fail + 1)); echo "failed: Standard.Thread with $cc"; fi
done
report thread $pass $fail

rm -rf "$tmp"
exit $status
