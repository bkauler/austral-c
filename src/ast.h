/* Part of an in-progress C port of the Austral bootstrapping compiler.
 * Derived from https://github.com/austral/austral (Lexer.mll, Parser.mly).
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#ifndef AST_H
#define AST_H
#include <stddef.h>

#define TOKENS(X) \
 X(EOF_) X(IDENT) X(DEC) X(HEX) X(BIN) X(OCT) X(CHR) X(FLOAT) X(STRING) X(TRIPLE) \
 X(LPAREN) X(RPAREN) X(LBRACKET) X(RBRACKET) X(LCURLY) X(RCURLY) \
 X(PLUS) X(MINUS) X(MUL) X(DIV) X(EQ) X(NEQ) X(LT) X(LTE) X(GT) X(GTE) \
 X(BORROW_WRITE) X(BORROW_READ) X(SPAN_READ) X(SPAN_WRITE) X(REBORROW) X(REF_TRANSFORM) \
 X(SEMI) X(COMMA) X(PERIOD) X(COLON) X(HYPHEN_RIGHT) X(RIGHT_ARROW) X(ASSIGN) X(DEREF) \
 X(EMBED) X(ELSE_IF) \
 X(AND) X(OR) X(NOT) X(MODULE) X(IS) X(BODY) X(IMPORT) X(AS) X(END) X(CONSTANT) X(TYPE) \
 X(FUNCTION) X(GENERIC) X(RECORD) X(UNION) X(CASE) X(OF) X(WHEN) X(TYPECLASS) X(INSTANCE) \
 X(METHOD) X(IF) X(THEN) X(ELSE) X(LET) X(VAR) X(WHILE) X(FOR) X(DO) X(FROM) X(TO) \
 X(BORROW) X(RETURN) X(BREAK) X(CONTINUE) X(SKIP) X(FREE) X(LINEAR) X(UTYPE) X(REGION) X(PRAGMA) X(SIZEOF) \
 X(NIL) X(TRUE) X(FALSE)

typedef enum {
#define X(n) T_##n,
    TOKENS(X)
#undef X
} TokKind;

/* `row` is the line as the parser sees it: lines joined by `\` are one row. */
typedef struct { TokKind kind; const char *text; int line, row; } Token;

/* One generic tree node. `kind` is a static name, `text` is an identifier,
 * literal or operator (may be NULL). */
typedef struct Node {
    const char *kind;
    const char *text;
    int line;
    int n, cap;
    struct Node **kid;
    /* filled in by check.c for the code generator */
    struct Type *ty;       /* type of an expression or binding */
    struct Type *base;     /* path head type, sizeof operand, fn pointer called */
    struct Use *use;       /* global declaration referred to */
    const char *fold;      /* folded constant arithmetic */
    /* loops: `jumps` 1 if a `break` aims here, 2 if a `continue` does, and
     * `label` numbers it. `break`, `continue`: `level` loops out, at `target`. */
    int jumps, label, level;
    struct Node *target;
} Node;

void die(const char *file, int line, const char *fmt, ...);
void *xrealloc(void *p, size_t n);
char *xstrndup(const char *s, size_t n);
Token *lex(const char *file, const char *src, size_t len);
Node *parse(const char *file, Token *toks, int is_body);
/* ---- modules (stage 2) ---- */

typedef struct Module Module;
typedef struct Sig Sig;                /* type.h */
typedef struct Instance Instance;      /* type.h */
typedef struct {
    const char *name;
    const char *kind;      /* node kind: function, record, variant, method ... */
    int exported;
    Node *node;            /* the body definition, or the interface declaration */
    Sig *sig;              /* set by check_types */
} Sym;
typedef struct { const char *local; Module *from; Sym *sym; } Import;
typedef struct { Import *v; int n, cap; } Imports;
struct Module {
    const char *name, *int_file, *body_file;
    int is_unsafe;
    Node *iface, *body;    /* iface may be NULL */
    Sym *sym; int nsym, symcap;
    Imports iface_imports, body_imports;
    Instance *instances;
    Module *next;
};

int is(const Node *n, const char *kind);
Module *find_module(const char *name);
Sym *find_sym(Module *m, const char *name);
int same_instance(const Node *a, const Node *b);
void check_types(Module *m);    /* types.c */
Module *load_module(const char *int_file, const char *int_src, const char *body_file,
                    const char *body_src);
void load_builtins(void);
Module *all_modules(void);
#endif
