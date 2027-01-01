# Syntax {#syntax}

This section describes the syntax accepted by austral-c, using EBNF. It was
written from austral-c's parser, `src/parser.c`, and lexer, `src/lexer.c`. It
differs from the syntax of the original compiler; see [the rationale](#rationale-syntax).

## Meta-Language {#syntax-meta}

A definition is written with `=`. A space between items means one follows the
other. `|` separates alternatives, `[...]` is optional, `{...}` is zero or more
repetitions, `(...)` groups, and text in double quotes is literal. `(* ... *)`
is a comment.

## Ending Statements and Lines {#syntax-lines}

Most declarations and statements must be ended. Below, this is written `eos`:

```
eos = ";"
    | (* the end of the line *)
    | (* nothing, when the next word is "end", "else", "else if" or "when",
         or the file ends *) ;
```

Line breaks are otherwise ignored, with these exceptions, which stop one line
from being read as a continuation of the line before:

1. A binary operator, or the `:` of a type conversion, must be on the same line
   as the last word of its left operand. To split an expression, break after the
   operator.
2. The `(` of a call must be on the same line as the name being called.

A `\` which is the very last character of a line joins that line to the next,
as in a shell. The two count as one line for all the rules above, so a statement
may be split between any two words or symbols. It cannot split a word, a number
or a symbol such as `:=`, and it has no effect inside a comment or a string.

A semicolon ends one thing only, so `;;` is an error, as is a `;` before `then`
or `do`.

## Modules {#syntax-modules}

The syntax has two start symbols: one for interface files, and one for module
body files. Without a module line, the file name gives the module's name; see
[the module line](#module-line). In a file without one, `pragma Unsafe_Module`
may also follow the imports, and a single docstring at the top belongs to the
first declaration.

```
module interface = [docstring] {import} [module line]
                   {declaration} [module end] ;

module body = [docstring] {pragma} {import} [module line]
              {declaration} [module end] ;

module line = "module" ["body"] module name ["is"] ;
              (* "body" in a module body file only *)

module end = "end" "module" ["body"] [module name] ["."] ;
             (* only after a module line *)

import = "import" module name "(" [imported symbol {"," imported symbol}] ")" eos ;

imported symbol = identifier ["as" identifier] ;
```

## Declarations {#syntax-declarations}

An identifier after `end` must be on the same line, and must be the name of what
is being closed (for an instance, the name of the typeclass).

```
declaration = [docstring] {pragma}
              ( constant | opaque type | record | union
              | function | typeclass | instance ) ;

constant = "constant" identifier ":" type [":=" expression] eos ;
           (* the value appears in a module body, not in an interface *)

opaque type = "type" identifier [type parameters] ":" universe eos ;
              (* interface only *)

record = "record" identifier [type parameters] ":" universe ["is"]
         {slot} "end" [identifier] eos ;

slot = [docstring] identifier ":" type eos ;

union = "union" identifier [type parameters] ":" universe ["is"]
        {variant} "end" [identifier] eos ;

variant = [docstring] "case" identifier (";" | ["is"] {slot}) ;

function = ["generic" type parameters] "function" identifier
           parameters ":" type [function body] eos ;
           (* the body appears in a module body, not in an interface *)

function body = ["is"] {statement} "end" [identifier] ;

parameters = "(" [parameter {"," parameter}] ")" ;

parameter = identifier ":" type ;

typeclass = "typeclass" identifier "(" type parameter ")" ["is"]
            {method declaration} "end" [identifier] eos ;

method declaration = [docstring] ["generic" type parameters] "method"
                     identifier parameters ":" type eos ;

instance = ["generic" type parameters] "instance" identifier "(" type ")"
           [["is"] {method definition} "end" [identifier]] eos ;
           (* the methods appear in a module body, not in an interface *)

method definition = [docstring] ["generic" type parameters] "method"
                    identifier parameters ":" type
                    ["is"] block "end" [identifier] eos ;

pragma = "pragma" identifier ["(" arguments ")"] eos ;
```

## Types {#syntax-types}

```
type = ("&" | "&!" | "Span" | "Span!") "[" type "," type "]"
     | identifier ["[" [type {"," type}] "]"] ;

type parameters = "[" [type parameter {"," type parameter}] "]" ;

type parameter = identifier ":" universe
                 ["(" [identifier {"," identifier}] ")"] ;

universe = "Free" | "Linear" | "Type" | "Region" ;
```

## Statements {#syntax-statements}

```
block = statement {statement} ;

statement = let | destructure | assignment | if | case | while | for
          | borrow | call statement | return | break | continue | skip ;

let = ("let" | "var") identifier ":" type ":=" expression eos ;

destructure = ("let" | "var") "{" [binding {"," binding}] "}"
              ":=" expression eos ;

binding = identifier ["as" identifier] ":" type ;

assignment = identifier {path element} ":=" expression eos ;

if = "if" expression "then" block
     {"else if" expression "then" block}
     ["else" block]
     "end" "if" eos ;
     (* "else if", written on one line, continues the same statement *)

case = "case" expression "of"
       {"when" identifier ["(" [binding {"," binding}] ")"] "do" block}
       "end" "case" eos ;

while = "while" expression "do" block "end" "while" eos ;

for = "for" identifier "from" expression "to" expression "do"
      block "end" "for" eos ;

borrow = "borrow" identifier ":" ("&" | "&!") "[" type "," identifier "]"
         ":=" ("&" | "&!" | "&~") identifier "do" block "end" "borrow" eos ;

call statement = expression eos ;
                 (* only a call, a borrow expression or @embed *)

return = "return" expression eos ;

break = "break" [decimal literal] eos ;      (* the number is on the same line *)

continue = "continue" [decimal literal] eos ;

skip = "skip" eos ;
```

The older borrow statement is also accepted:

```
older borrow = ("borrow" | "borrow!" | "borrow~") identifier "as" identifier
               "in" identifier "do" block "end" ["borrow"] eos ;
```

## Expressions {#syntax-expressions}

There is no operator precedence: an expression has at most one binary operator
unless parentheses are used.

```
expression = "if" expression "then" expression "else" expression
           | "not" atom
           | "-" atom
           | atom [binary operator atom | ":" type] ;

binary operator = "=" | "/=" | "<" | "<=" | ">" | ">="
                | "+" | "-" | "*" | "/" | "and" | "or" ;

atom = "nil" | "true" | "false"
     | integer constant | float constant | character constant
     | string constant | docstring
     | "(" expression ")"
     | "!" atom
     | ("&" | "&!" | "&~") identifier
     | "&(" identifier path element {path element} ")"
     | "sizeof" "(" type ")"
     | "@embed" "(" type "," string constant {"," expression} ")"
     | identifier "(" [arguments] ")"
     | identifier {path element} ;

arguments = expression {"," expression}
          | identifier "=>" expression {"," identifier "=>" expression} ;

path element = "." identifier | "->" identifier | "[" expression "]" ;
```

## Identifiers {#syntax-identifiers}

```
module name = identifier {"." identifier} ;

identifier = letter {letter | digit | "_"} ;
```

Keywords cannot be used as identifiers. This includes `break` and `continue`,
which austral-c adds to those of the original Austral.

## Comments and Documentation {#syntax-comments}

```
comment = "--" {any character} end of line ;

docstring = '"""' {any character} '"""' ;
```

## Literals {#syntax-literals}

```
digits = digit {digit | "'"} ;

integer constant = ["+" | "-"] digits
                 | "#x" hexadecimal digits
                 | "#b" binary digits
                 | "#o" octal digits ;

float constant = ["+" | "-"] digits "." [digits]
                 ["e" ["+" | "-"] digits] ;

character constant = "'" (printable ASCII character
                          | "\n" | "\r" | "\t" | "\\") "'" ;

string constant = '"' {any character other than '"' | '\"'} '"' ;
```

A `+` or `-` that touches its digits is the sign of a number, except directly
after a name, a literal, `)` or `]`, where it is an operator: `n-1` subtracts
one from `n`.

## Auxiliary Non-Terminals {#syntax-aux}

```
letter = "A" | ... | "Z" | "a" | ... | "z" ;

digit = "0" | ... | "9" ;
```
