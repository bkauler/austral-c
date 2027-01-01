/* Recursive-descent parser following Parser.mly.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"

typedef struct {
    const char *file; Token *t;
    Node *loop[64]; int loops;     /* the loops around the current statement */
} P;

static Node *expr(P *p);
static Node *atom(P *p);
static Node *block(P *p);
static Node *typespec(P *p);

static TokKind peek(P *p) { return p->t->kind; }
static void fail(P *p, const char *want) {
    die(p->file, p->t->line, "Error during parse: expected %s.", want);
}
static Token *next(P *p) {
    Token *t = p->t;
    if (t->kind != T_EOF_) p->t++;
    return t;
}
static int eat(P *p, TokKind k) {
    if (peek(p) != k) return 0;
    next(p);
    return 1;
}
static Token *expect(P *p, TokKind k, const char *want) {
    if (peek(p) != k) fail(p, want);
    return next(p);
}
/* A statement ends at `;`, at the end of its line, or before a closing word. */
#define SEMI() (eat(p, T_SEMI) || !SAME_LINE(p) || peek(p) == T_END || peek(p) == T_ELSE || \
                peek(p) == T_ELSE_IF || peek(p) == T_WHEN || peek(p) == T_EOF_ || (fail(p, "a new line"), 0))
#define IS() eat(p, T_IS)
/* is the next token on the same line as the one before it? */
#define SAME_LINE(p) ((p)->t->row == (p)->t[-1].row)

static Node *node(P *p, const char *kind, const char *text) {
    Node *n = xrealloc(NULL, sizeof *n);
    *n = (Node){ .kind = kind, .text = text, .line = p->t->line };
    return n;
}
static Node *add(Node *n, Node *k) {
    if (n->n == n->cap) n->kid = xrealloc(n->kid, (n->cap = n->cap * 2 + 4) * sizeof *n->kid);
    n->kid[n->n++] = k;
    return n;
}
static const char *ident(P *p) { return expect(p, T_IDENT, "an identifier")->text; }
static Node *name(P *p) {
    Node *n = node(p, "name", NULL);
    n->text = ident(p);
    return n;
}

/* ---- literals ---- */

/* Same trimming rules as Util.process_triple_string. */
static const char *docstring(const char *s) {
    const char *nl = strchr(s, '\n');
    if (!nl) return s;
    const char *last = strrchr(s, '\n') + 1;
    size_t first_len = nl - s, last_len = strlen(last);
    if (strspn(s, " \t\r\f") >= first_len) first_len = 0;
    if (strspn(last, " \t\r\f") == last_len) last_len = 0;
    size_t body_len = last - 1 > nl ? (size_t)(last - 1 - (nl + 1)) : 0;
    size_t len = first_len + body_len + last_len;
    char *j = xrealloc(NULL, len + 1);
    memcpy(j, s, first_len);
    memcpy(j + first_len, nl + 1, body_len);
    memcpy(j + first_len + body_len, last, last_len);
    j[len] = 0;
    size_t min = (size_t)-1;
    for (char *l = j; l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        size_t w = strspn(l, " ");
        if (w < min) min = w;
    }
    char *out = j, *in = j;
    for (;;) {
        in += min;
        while (*in && *in != '\n') *out++ = *in++;
        if (!*in) break;
        *out++ = *in++;
    }
    *out = 0;
    return j;
}

/* Integer literals are normalised to decimal. */
static const char *number(P *p, const Token *t) {
    char *s = xstrndup(t->text, strlen(t->text)), *o = s;
    for (char *i = s; *i; i++) if (*i != '\'') *o++ = *i;
    *o = 0;
    if (t->kind == T_DEC || t->kind == T_FLOAT) return s;
    errno = 0;
    int base = t->kind == T_HEX ? 16 : t->kind == T_BIN ? 2 : 8;
    unsigned long long v = strtoull(s + 2, NULL, base);
    if (errno || v > 0x7fffffffffffffffULL) die(p->file, t->line, "Integer literal too large.");
    char buf[32];
    snprintf(buf, sizeof buf, "%llu", v);
    return xstrndup(buf, strlen(buf));
}

/* ---- types ---- */

static Node *typespec(P *p) {
    Node *n;
    TokKind k = peek(p);
    if (k == T_BORROW_READ || k == T_BORROW_WRITE || k == T_SPAN_READ || k == T_SPAN_WRITE) {
        n = node(p, k == T_BORROW_READ ? "read-ref" : k == T_BORROW_WRITE ? "write-ref" :
                    k == T_SPAN_READ ? "span" : "span-write", NULL);
        next(p);
        expect(p, T_LBRACKET, "'['");
        add(n, typespec(p));
        expect(p, T_COMMA, "','");
        add(n, typespec(p));
        expect(p, T_RBRACKET, "']'");
        return n;
    }
    n = node(p, "type", NULL);
    n->text = ident(p);
    if (eat(p, T_LBRACKET) && !eat(p, T_RBRACKET)) {
        do add(n, typespec(p)); while (eat(p, T_COMMA));
        expect(p, T_RBRACKET, "']'");
    }
    return n;
}

static const char *universe(P *p) {
    TokKind k = peek(p);
    if (k != T_FREE && k != T_LINEAR && k != T_UTYPE && k != T_REGION) fail(p, "a universe");
    return next(p)->text;
}

static Node *type_param(P *p) {
    Node *n = node(p, "typaram", NULL);
    n->text = ident(p);
    expect(p, T_COLON, "':'");
    add(n, node(p, "universe", p->t->text));
    universe(p);
    if (eat(p, T_LPAREN) && !eat(p, T_RPAREN)) {
        do add(n, name(p)); while (eat(p, T_COMMA));
        expect(p, T_RPAREN, "')'");
    }
    return n;
}

static Node *type_params(P *p) {
    Node *n = node(p, "typarams", NULL);
    if (eat(p, T_LBRACKET) && !eat(p, T_RBRACKET)) {
        do add(n, type_param(p)); while (eat(p, T_COMMA));
        expect(p, T_RBRACKET, "']'");
    }
    return n;
}

/* ---- expressions ---- */

static Node *path_rest(P *p, Node *n) {
    for (;;) {
        if (eat(p, T_PERIOD)) add(n, node(p, "slot", ident(p)));
        else if (eat(p, T_HYPHEN_RIGHT)) add(n, node(p, "ptr-slot", ident(p)));
        else if (peek(p) == T_LBRACKET) {
            Node *i = node(p, "index", NULL);
            next(p);
            add(i, expr(p));
            expect(p, T_RBRACKET, "']'");
            add(n, i);
        } else return n;
    }
}

static int starts_atom(TokKind k) {
    switch (k) {
    case T_NIL: case T_TRUE: case T_FALSE: case T_DEC: case T_HEX: case T_BIN: case T_OCT:
    case T_CHR: case T_FLOAT: case T_STRING: case T_TRIPLE: case T_IDENT: case T_LPAREN:
    case T_REF_TRANSFORM: case T_EMBED: case T_SIZEOF: case T_BORROW_READ:
    case T_BORROW_WRITE: case T_REBORROW: case T_DEREF: return 1;
    default: return 0;
    }
}

static Node *atom(P *p) {
    Node *n;
    Token *t = p->t;
    if (!starts_atom(t->kind)) fail(p, "an expression");
    switch (t->kind) {
    case T_NIL: n = node(p, "nil", NULL); next(p); return n;
    case T_TRUE: case T_FALSE: n = node(p, "bool", t->text); next(p); return n;
    case T_DEC: case T_HEX: case T_BIN: case T_OCT:
        n = node(p, "int", number(p, t)); next(p); return n;
    case T_CHR: {
        const char *s = t->text;
        int c = s[0] != '\\' ? (unsigned char)s[0] :
                s[1] == 'n' ? 10 : s[1] == 'r' ? 13 : s[1] == 't' ? 9 : 92;
        /* The original deletes quote characters first, so ''' is an error. */
        if (c == '\'') die(p->file, t->line, "Bad character constant.");
        char buf[8];
        snprintf(buf, sizeof buf, "%d", c);
        n = node(p, "int", xstrndup(buf, strlen(buf))); next(p); return n;
    }
    case T_FLOAT: n = node(p, "float", number(p, t)); next(p); return n;
    case T_STRING: n = node(p, "string", t->text); next(p); return n;
    case T_TRIPLE: n = node(p, "string", docstring(t->text)); next(p); return n;
    case T_LPAREN:
        next(p);
        n = expr(p);
        expect(p, T_RPAREN, "')'");
        return n;
    case T_DEREF: n = node(p, "deref", NULL); next(p); return add(n, atom(p));
    case T_BORROW_READ: case T_BORROW_WRITE: case T_REBORROW:
        n = node(p, t->kind == T_BORROW_READ ? "borrow-read" :
                    t->kind == T_BORROW_WRITE ? "borrow-write" : "reborrow", NULL);
        next(p);
        n->text = ident(p);
        return n;
    case T_SIZEOF:
        n = node(p, "sizeof", NULL);
        next(p);
        expect(p, T_LPAREN, "'('");
        add(n, typespec(p));
        expect(p, T_RPAREN, "')'");
        return n;
    case T_EMBED:
        n = node(p, "embed", NULL);
        next(p);
        expect(p, T_LPAREN, "'('");
        add(n, typespec(p));
        expect(p, T_COMMA, "','");
        n->text = expect(p, T_STRING, "a string")->text;
        if (eat(p, T_COMMA) && peek(p) != T_RPAREN) {
            do add(n, expr(p)); while (eat(p, T_COMMA));
        }
        expect(p, T_RPAREN, "')'");
        return n;
    case T_REF_TRANSFORM:
        n = node(p, "ref-path", NULL);
        next(p);
        n->text = ident(p);
        path_rest(p, n);
        if (!n->n) fail(p, "a path element");
        expect(p, T_RPAREN, "')'");
        return n;
    default: break;
    }
    /* identifier: variable, call or path */
    n = node(p, "var", NULL);
    n->text = ident(p);
    if (peek(p) == T_LPAREN && SAME_LINE(p)) {
        next(p);
        n->kind = "call";
        if (eat(p, T_RPAREN)) return n;
        int named = peek(p) == T_IDENT && p->t[1].kind == T_RIGHT_ARROW;
        do {
            if (named) {
                Node *a = node(p, "named", NULL);
                a->text = ident(p);
                expect(p, T_RIGHT_ARROW, "'=>'");
                add(n, add(a, expr(p)));
            } else add(n, expr(p));
        } while (eat(p, T_COMMA));
        expect(p, T_RPAREN, "')'");
        return n;
    }
    path_rest(p, n);
    if (n->n) n->kind = "path";
    return n;
}

static Node *expr(P *p) {
    Node *n, *lhs;
    if (peek(p) == T_IF) {
        n = node(p, "if-expr", NULL);
        next(p);
        add(n, expr(p));
        expect(p, T_THEN, "'then'");
        add(n, expr(p));
        expect(p, T_ELSE, "'else'");
        return add(n, expr(p));
    }
    if (peek(p) == T_NOT) {
        n = node(p, "not", NULL);
        next(p);
        return add(n, atom(p));
    }
    if (peek(p) == T_MINUS) { /* -x is 0 - x */
        n = node(p, "arith", "-");
        next(p);
        add(n, node(p, "int", "0"));
        return add(n, atom(p));
    }
    lhs = atom(p);
    const char *kind;
    if (!SAME_LINE(p)) return lhs;
    switch (peek(p)) {
    case T_EQ: case T_NEQ: case T_LT: case T_LTE: case T_GT: case T_GTE: kind = "compare"; break;
    case T_PLUS: case T_MINUS: case T_MUL: case T_DIV: kind = "arith"; break;
    case T_AND: kind = "and"; break;
    case T_OR: kind = "or"; break;
    case T_COLON:
        n = add(node(p, "cast", NULL), lhs);
        next(p);
        return add(n, typespec(p));
    default: return lhs;
    }
    n = node(p, kind, p->t->text);
    next(p);
    add(n, lhs);
    return add(n, atom(p)); /* no precedence: one operator only */
}

/* ---- statements ---- */

static Node *binding(P *p) {
    Node *n = node(p, "binding", NULL);
    n->text = ident(p);
    if (eat(p, T_AS)) add(n, name(p));
    expect(p, T_COLON, "':'");
    return add(n, typespec(p));
}

static void bindings(P *p, Node *n, TokKind close) {
    if (eat(p, close)) return;
    do add(n, binding(p)); while (eat(p, T_COMMA));
    expect(p, close, "a closing bracket");
}

static void end_kw(P *p, TokKind k, const char *what) {
    expect(p, T_END, "'end'");
    expect(p, k, what);
    SEMI();
}

/* `end` may name what it closes, on the same line: `end main`. */
static void end_name(P *p, const char *want) {
    if (peek(p) != T_IDENT || !SAME_LINE(p)) return;
    if (strcmp(p->t->text, want))
        die(p->file, p->t->line, "`end %s` does not close `%s`.", p->t->text, want);
    next(p);
}

/* The part of an if statement after `if` or `else if`. */
static Node *if_tail(P *p) {
    Node *n = node(p, "if", NULL);
    add(n, expr(p));
    expect(p, T_THEN, "'then'");
    add(n, block(p));
    if (eat(p, T_ELSE_IF)) add(n, if_tail(p));
    else if (eat(p, T_ELSE)) { add(n, block(p)); end_kw(p, T_IF, "'if'"); }
    else { add(n, node(p, "skip", "implicit")); end_kw(p, T_IF, "'if'"); }
    return n;
}

/* The block of the loop `loop`, which `break` and `continue` in it can name. */
static Node *loop_block(P *p, Node *loop) {
    static int labels;
    if (p->loops == 64) die(p->file, loop->line, "Loops are nested too deeply.");
    loop->label = ++labels;
    p->loop[p->loops++] = loop;
    Node *b = block(p);
    p->loops--;
    return b;
}

static Node *statement(P *p) {
    Node *n;
    switch (peek(p)) {
    case T_IF: next(p); return if_tail(p);
    case T_LET: case T_VAR: {
        const char *mut = next(p)->text;
        if (eat(p, T_LCURLY)) {
            n = node(p, "destructure", mut);
            bindings(p, n, T_RCURLY);
        } else {
            n = node(p, mut[0] == 'l' ? "let" : "var-decl", NULL);
            n->text = ident(p);
            expect(p, T_COLON, "':'");
            add(n, typespec(p));
        }
        expect(p, T_ASSIGN, "':='");
        add(n, expr(p));
        SEMI();
        return n;
    }
    case T_CASE:
        n = node(p, "case", NULL);
        next(p);
        add(n, expr(p));
        expect(p, T_OF, "'of'");
        while (peek(p) == T_WHEN) {
            Node *w = node(p, "when", NULL);
            next(p);
            w->text = ident(p);
            if (eat(p, T_LPAREN)) bindings(p, w, T_RPAREN);
            expect(p, T_DO, "'do'");
            add(n, add(w, block(p)));
        }
        end_kw(p, T_CASE, "'case'");
        return n;
    case T_WHILE:
        n = node(p, "while", NULL);
        next(p);
        add(n, expr(p));
        expect(p, T_DO, "'do'");
        add(n, loop_block(p, n));
        end_kw(p, T_WHILE, "'while'");
        return n;
    case T_FOR:
        n = node(p, "for", NULL);
        next(p);
        n->text = ident(p);
        expect(p, T_FROM, "'from'");
        add(n, expr(p));
        expect(p, T_TO, "'to'");
        add(n, expr(p));
        expect(p, T_DO, "'do'");
        add(n, loop_block(p, n));
        end_kw(p, T_FOR, "'for'");
        return n;
    case T_BORROW: {
        /* Current: borrow r: &[T, R] := &x do ... end borrow;
         * Older:   borrow x as r in R do ... end;   (borrow! / borrow~)
         * Both give the same node: type, region, mode, original, block and,
         * for the current form only, the reference mode written in the type. */
        const char *kw = next(p)->text;
        n = node(p, "borrow", NULL);
        const char *first = ident(p);
        if (!strcmp(kw, "borrow") && eat(p, T_COLON)) {
            n->text = first;
            const char *written = p->t->text;
            if (!eat(p, T_BORROW_READ) && !eat(p, T_BORROW_WRITE)) fail(p, "'&' or '&!'");
            expect(p, T_LBRACKET, "'['");
            add(n, typespec(p));
            expect(p, T_COMMA, "','");
            add(n, name(p)); /* region */
            expect(p, T_RBRACKET, "']'");
            expect(p, T_ASSIGN, "':='");
            TokKind m = peek(p);
            if (m != T_BORROW_READ && m != T_BORROW_WRITE && m != T_REBORROW) fail(p, "a borrow mode");
            add(n, node(p, "mode", next(p)->text));
            add(n, name(p)); /* original */
            expect(p, T_DO, "'do'");
            add(n, block(p));
            add(n, node(p, "written-mode", written));
            end_kw(p, T_BORROW, "'borrow'");
        } else {
            expect(p, T_AS, "':' or 'as'");
            n->text = ident(p);
            if (peek(p) != T_IDENT || strcmp(p->t->text, "in")) fail(p, "'in'");
            next(p);
            add(n, node(p, "no-type", NULL));
            add(n, name(p)); /* region */
            add(n, node(p, "mode", !strcmp(kw, "borrow!") ? "&!" : !strcmp(kw, "borrow~") ? "&~" : "&"));
            add(n, node(p, "name", first)); /* original */
            expect(p, T_DO, "'do'");
            add(n, block(p));
            expect(p, T_END, "'end'");
            if (peek(p) == T_BORROW && SAME_LINE(p)) next(p);
            SEMI();
        }
        return n;
    }
    case T_BREAK:
    case T_CONTINUE: {
        int brk = peek(p) == T_BREAK, level = 1;
        const char *word = brk ? "break" : "continue";
        n = node(p, word, NULL);
        next(p);
        if (peek(p) == T_DEC && SAME_LINE(p)) { /* how many loops out */
            const char *s = next(p)->text;
            if (s[strspn(s, "0123456789")] || (level = atoi(s)) < 1)
                die(p->file, n->line, "`%s` takes a number from 1 upwards.", word);
        }
        if (!p->loops) die(p->file, n->line, "`%s` is not inside a loop.", word);
        if (level > p->loops)
            die(p->file, n->line, "`%s %d` needs %d loops around it, not %d.", word, level, level,
                p->loops);
        n->level = level;
        n->target = p->loop[p->loops - level];
        n->target->jumps |= brk ? 1 : 2;
        SEMI();
        return n;
    }
    case T_RETURN:
        n = node(p, "return", NULL);
        next(p);
        add(n, expr(p));
        SEMI();
        return n;
    case T_SKIP:
        n = node(p, "skip", NULL);
        next(p);
        SEMI();
        return n;
    default: {
        int bare = peek(p) == T_IDENT;
        Node *e = expr(p);
        if (peek(p) == T_ASSIGN) {
            if (!bare || (strcmp(e->kind, "var") && strcmp(e->kind, "path"))) fail(p, "';'");
            n = add(node(p, "assign", NULL), e);
            next(p);
            add(n, expr(p));
        } else {
            if (strcmp(e->kind, "call") && strcmp(e->kind, "embed") && strcmp(e->kind, "borrow-read") &&
                strcmp(e->kind, "borrow-write") && strcmp(e->kind, "reborrow")) fail(p, "':=' or a function call");
            n = add(node(p, "discard", NULL), e);
        }
        SEMI();
        return n;
    }
    }
}

static Node *block(P *p) {
    Node *n = node(p, "block", NULL);
    do add(n, statement(p));
    while (peek(p) != T_END && peek(p) != T_ELSE && peek(p) != T_ELSE_IF &&
           peek(p) != T_WHEN && peek(p) != T_EOF_);
    return n;
}

/* ---- declarations ---- */

static Node *doc(P *p) {
    if (peek(p) != T_TRIPLE) return NULL;
    Node *n = node(p, "doc", docstring(p->t->text));
    next(p);
    return n;
}

static void params(P *p, Node *n) {
    expect(p, T_LPAREN, "'('");
    if (!eat(p, T_RPAREN)) {
        do {
            Node *a = node(p, "param", NULL);
            a->text = ident(p);
            expect(p, T_COLON, "':'");
            add(n, add(a, typespec(p)));
        } while (eat(p, T_COMMA));
        expect(p, T_RPAREN, "')'");
    }
    expect(p, T_COLON, "':'");
    add(n, typespec(p));
}

static void slots(P *p, Node *n) {
    for (;;) {
        /* a docstring here may belong to the following `case` instead */
        int skip = peek(p) == T_TRIPLE;
        if (p->t[skip].kind != T_IDENT) return;
        Node *d = doc(p), *s = node(p, "field", NULL);
        s->text = ident(p);
        expect(p, T_COLON, "':'");
        add(s, typespec(p));
        if (d) add(s, d);
        SEMI();
        add(n, s);
    }
}

static Node *method(P *p, int is_body) {
    Node *d = doc(p), *n = node(p, "method", NULL);
    Node *g = eat(p, T_GENERIC) ? type_params(p) : node(p, "typarams", NULL);
    expect(p, T_METHOD, "'method'");
    n->text = ident(p);
    add(n, g);
    params(p, n);
    if (is_body) {
        IS();
        add(n, block(p));
        expect(p, T_END, "'end'");
        end_name(p, n->text);
    }
    SEMI();
    if (d) add(n, d);
    return n;
}

static Node *pragma(P *p) {
    Node *n = node(p, "pragma", NULL);
    next(p);
    n->text = ident(p);
    Node *args = NULL;
    if (eat(p, T_LPAREN)) {
        /* reuse the call parser: rewind to the pragma name */
        p->t -= 2;
        args = atom(p);
    }
    int foreign = !strcmp(n->text, "Foreign_Import") || !strcmp(n->text, "Foreign_Export");
    if (foreign) {
        Node *a = args && args->n == 1 ? args->kid[0] : NULL;
        if (!a || strcmp(a->kind, "named") || strcmp(a->text, "External_Name") ||
            strcmp(a->kid[0]->kind, "string"))
            die(p->file, n->line, "Bad argument to pragma %s.", n->text);
        add(n, a->kid[0]);
    } else if (!strcmp(n->text, "Unsafe_Module")) {
        if (args && args->n) die(p->file, n->line, "Bad argument to pragma Unsafe_Module.");
    } else die(p->file, n->line, "Unknown pragma: %s.", n->text);
    SEMI();
    return n;
}

static Node *decl(P *p, int is_body) {
    Node *d = doc(p), *n, *prag = node(p, "pragmas", NULL);
    while (peek(p) == T_PRAGMA) add(prag, pragma(p));
    Node *g = NULL;
    if (eat(p, T_GENERIC)) g = type_params(p);
    TokKind k = peek(p);
    if (g && k != T_FUNCTION && k != T_INSTANCE) fail(p, "'function' or 'instance'");
    switch (k) {
    case T_CONSTANT:
        n = node(p, "constant", NULL);
        next(p);
        n->text = ident(p);
        expect(p, T_COLON, "':'");
        add(n, typespec(p));
        if (is_body) { expect(p, T_ASSIGN, "':='"); add(n, expr(p)); }
        SEMI();
        break;
    case T_TYPE:
        if (is_body) fail(p, "a definition");
        n = node(p, "opaque-type", NULL);
        next(p);
        n->text = ident(p);
        add(n, type_params(p));
        expect(p, T_COLON, "':'");
        add(n, node(p, "universe", p->t->text));
        universe(p);
        SEMI();
        break;
    case T_RECORD: case T_UNION:
        n = node(p, k == T_RECORD ? "record" : "union", NULL);
        next(p);
        n->text = ident(p);
        add(n, type_params(p));
        expect(p, T_COLON, "':'");
        add(n, node(p, "universe", p->t->text));
        universe(p);
        IS();
        if (k == T_RECORD) slots(p, n);
        else while (peek(p) == T_CASE || (peek(p) == T_TRIPLE && p->t[1].kind == T_CASE)) {
            Node *cd = doc(p), *c = node(p, "variant", NULL);
            next(p);
            c->text = ident(p);
            if (!eat(p, T_SEMI)) { IS(); slots(p, c); }
            if (cd) add(c, cd);
            add(n, c);
        }
        expect(p, T_END, "'end'");
        end_name(p, n->text);
        SEMI();
        break;
    case T_FUNCTION:
        n = node(p, "function", NULL);
        next(p);
        n->text = ident(p);
        add(n, g ? g : node(p, "typarams", NULL));
        params(p, n);
        if (is_body) {
            IS();
            add(n, peek(p) == T_END ? node(p, "block", NULL) : block(p));
            expect(p, T_END, "'end'");
            end_name(p, n->text);
        }
        SEMI();
        break;
    case T_TYPECLASS:
        n = node(p, "typeclass", NULL);
        next(p);
        n->text = ident(p);
        expect(p, T_LPAREN, "'('");
        add(n, type_param(p));
        expect(p, T_RPAREN, "')'");
        IS();
        while (peek(p) != T_END && peek(p) != T_EOF_) add(n, method(p, 0));
        expect(p, T_END, "'end'");
        end_name(p, n->text);
        SEMI();
        break;
    case T_INSTANCE:
        n = node(p, "instance", NULL);
        next(p);
        n->text = ident(p);
        add(n, g ? g : node(p, "typarams", NULL));
        expect(p, T_LPAREN, "'('");
        add(n, typespec(p));
        expect(p, T_RPAREN, "')'");
        if (is_body) {
            IS();
            while (peek(p) != T_END && peek(p) != T_EOF_) add(n, method(p, 1));
            expect(p, T_END, "'end'");
            end_name(p, n->text);
        }
        SEMI();
        break;
    default:
        fail(p, "a declaration");
        return NULL;
    }
    if (prag->n) add(n, prag);
    if (d) add(n, d);
    return n;
}

static const char *module_name(P *p) {
    char *s = xstrndup("", 0);
    for (;;) {
        const char *part = ident(p);
        s = xrealloc(s, strlen(s) + strlen(part) + 2);
        strcat(s, part);
        if (!eat(p, T_PERIOD)) return s;
        /* `end module.` is handled by the caller; here a name must follow */
        strcat(s, ".");
    }
}

/* Without a `module` line, `dir/Name.aum` holds the module `Name`. */
static const char *name_from_file(const char *file) {
    const char *base = strrchr(file, '/');
    base = base ? base + 1 : file;
    const char *ext = strrchr(base, '.');
    char *name = xstrndup(base, ext ? (size_t)(ext - base) : strlen(base));
    int ok = *name != 0;
    /* each part between full stops must be an identifier, not a keyword */
    for (const char *s = name; ok;) {
        size_t n = strcspn(s, ".");
        ok = n && isalpha((unsigned char)*s);
        for (size_t i = 1; ok && i < n; i++) ok = isalnum((unsigned char)s[i]) || s[i] == '_';
        if (ok) {
            char *part = xstrndup(s, n);
            ok = lex(file, part, n)->kind == T_IDENT;
        }
        if (!s[n]) break;
        s += n + 1;
    }
    if (!ok)
        die(file, 1, "The file name `%s` can't be used as a module name. Add a `module` line.", name);
    return name;
}

/* Other pragmas belong to the declaration that follows them. */
#define MODULE_PRAGMA(p) (peek(p) == T_PRAGMA && !strcmp((p)->t[1].text, "Unsafe_Module"))

Node *parse(const char *file, Token *toks, int is_body) {
    P s = { .file = file, .t = toks }, *p = &s;
    Node *d = doc(p), *m = node(p, is_body ? "module-body" : "module-interface", NULL);
    while (is_body && MODULE_PRAGMA(p)) add(m, pragma(p));
    while (peek(p) == T_IMPORT) {
        Node *im = node(p, "import", NULL);
        next(p);
        im->text = module_name(p);
        expect(p, T_LPAREN, "'('");
        if (!eat(p, T_RPAREN)) {
            do {
                Node *sym = name(p);
                if (eat(p, T_AS)) add(sym, name(p));
                add(im, sym);
            } while (eat(p, T_COMMA));
            expect(p, T_RPAREN, "')'");
        }
        SEMI();
        add(m, im);
    }
    /* The `module` line is optional, and so then is `end module`. */
    int header = eat(p, T_MODULE);
    if (header) {
        if (is_body) eat(p, T_BODY); /* optional: the file is a .aum anyway */
        m->text = module_name(p);
        IS();
    } else {
        /* a module pragma may also follow the imports */
        while (is_body && MODULE_PRAGMA(p)) add(m, pragma(p));
        /* A lone docstring before the first declaration belongs to that
         * declaration. With a second one after it, it is the module's. */
        if (d && !m->n && peek(p) != T_TRIPLE && peek(p) != T_EOF_) { p->t = toks; d = NULL; }
        m->text = name_from_file(file);
    }
    while (peek(p) != T_END && peek(p) != T_EOF_) add(m, decl(p, is_body));
    if (!header && peek(p) == T_END) fail(p, "a declaration");
    if (header && eat(p, T_END)) {
        expect(p, T_MODULE, "'module'");
        if (is_body) eat(p, T_BODY);
        if (peek(p) == T_IDENT && SAME_LINE(p)) {
            int line = p->t->line;
            const char *closed = module_name(p);
            if (strcmp(closed, m->text))
                die(p->file, line, "`end module %s` does not close `%s`.", closed, m->text);
        }
        eat(p, T_PERIOD);
    }
    expect(p, T_EOF_, "end of file");
    if (d) add(m, d);
    return m;
}
