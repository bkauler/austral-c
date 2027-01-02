/* Type checking of bodies, stages 3.3 and 4. Follows TypeCheckExpr.ml, TypingPass.ml,
 * ReturnCheck.ml and LinearityCheck.ml.
 *
 * A type of NULL means "not worked out". It is never reported as an error, so
 * that valid programs are not rejected while the checker is incomplete.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "type.h"

typedef enum { V_LET, V_VAR, V_PARAM } VarKind;
/* Linearity state, as in LinearityCheck.ml. */
typedef enum { UNCONSUMED, BORROWED_READ, BORROWED_WRITE, CONSUMED } State;
typedef struct {
    const char *name; Type *type; VarKind kind;
    State state;
    int depth;              /* loop depth at the declaration */
    int pending;            /* consumed in a loop, awaiting reassignment */
    int uses, reads, writes; /* appearances in the current expression */
} Var;
typedef struct { Type *t; int lit; const char *text; } Val; /* lit: 1 int, 2 float */

/* A loop being checked: the variables which were there when it began. */
typedef struct Loop {
    int nvar;
    const char *pending;    /* by variable: was it pending already */
    const char *gone;       /* by variable: had it been consumed */
    struct Loop *up;
} Loop;

typedef struct {
    Module *m;
    const char *file;
    Node typarams;          /* type parameters and borrow regions in scope */
    Var *var; int nvar, cap;
    Type *ret;
    Type *asserted;         /* type expected of the next call, if known */
    int depth;              /* loop depth */
    Loop *loop;             /* the innermost loop */
} Ctx;

static Val expr(Ctx *c, const Node *n);
static void block(Ctx *c, const Node *n);

/* ---- types ---- */

static Type *simple(TypeKind kind, const char *name) {
    Type *t = xrealloc(NULL, sizeof *t);
    *t = (Type){ kind, U_FREE, name, NULL, 0, NULL };
    return t;
}
static Type *unit(void) { return simple(TY_UNIT, "Unit"); }
static Type *boolean(void) { return simple(TY_BOOL, "Bool"); }
static Val val(Type *t) { return (Val){ t, 0, NULL }; }

static int is_region(const Type *t) {
    return t->kind == TY_STATIC || t->univ == U_REGION;
}

/* True if two types certainly differ. Regions and type variables are equal
 * only if they have the same name. */
static int differ(const Type *a, const Type *b) {
    if (!a || !b) return 0;
    if (is_region(a) != is_region(b)) return 1;
    if (a->kind != b->kind || a->n != b->n) return 1;
    if (a->kind == TY_NAMED && a->mod != b->mod) return 1;
    if ((a->kind == TY_NAMED || a->kind == TY_INT || a->kind == TY_FLOAT || a->kind == TY_VAR) &&
        strcmp(a->name, b->name)) return 1;
    for (int i = 0; i < a->n; i++)
        if (differ(a->arg[i], b->arg[i])) return 1;
    return 0;
}

static const char *show(const Type *t) {
    static const char *const ref[] = { "&[", "&![", "Span[", "Span![" };
    const char *head = t->kind >= TY_READ_REF && t->kind <= TY_SPAN_MUT ? ref[t->kind - TY_READ_REF]
        : t->kind == TY_ADDRESS ? "Address[" : t->kind == TY_POINTER ? "Pointer["
        : t->kind == TY_FNPTR ? "Fn[" : NULL;
    if (!head && !t->n)
        return t->kind == TY_VAR ? xstrndup(t->name, strcspn(t->name, "'")) : t->name;
    char *s = xrealloc(NULL, 512);
    size_t used = 0;
    const char *part = head ? head : t->name;
    for (int i = -1; i <= t->n; i++) {
        if (i >= 0) part = i == t->n ? "]" : show(t->arg[i]);
        const char *sep = i == -1 ? (head ? "" : "[") : (i > 0 && i < t->n ? ", " : "");
        const char *a = i == -1 ? part : sep, *b = i == -1 ? sep : part;
        size_t la = strlen(a), lb = strlen(b);
        if (used + la + lb >= 511) break;
        memcpy(s + used, a, la); used += la;
        memcpy(s + used, b, lb); used += lb;
    }
    s[used] = 0;
    return s;
}

static int fits(const char *text, const char *type) {
    static const struct { const char *name; unsigned long long max, min; } r[] = {
        {"Nat8", 255, 0}, {"Int8", 127, 128}, {"Nat16", 65535, 0}, {"Int16", 32767, 32768},
        {"Nat32", 4294967295ULL, 0}, {"Int32", 2147483647, 2147483648ULL},
        {"Nat64", ~0ULL, 0}, {"Int64", 9223372036854775807ULL, 9223372036854775808ULL},
        {"Index", ~0ULL, 0}, {"ByteSize", ~0ULL, 0} };
    int neg = *text == '-';
    if (*text == '-' || *text == '+') text++;
    errno = 0;
    unsigned long long v = strtoull(text, NULL, 10);
    for (size_t i = 0; i < sizeof r / sizeof *r; i++)
        if (!strcmp(type, r[i].name))
            return errno != ERANGE && v <= (neg ? r[i].min : r[i].max);
    return 1;
}

/* match_type_with_value: a literal takes on the numeric type expected. */
static void expect_type(Ctx *c, int line, Type *want, Val v) {
    if (!want) return;
    if (want->kind == TY_INT && v.lit == 1) {
        if (!fits(v.text, want->name))
            die(c->file, line, "The integer %s does not fit the type %s.", v.text, want->name);
        return;
    }
    if (want->kind == TY_FLOAT && v.lit == 2) return;
    if (differ(want, v.t))
        die(c->file, line, "Type mismatch: expected %s, got %s.", show(want), show(v.t));
}

/* ---- names ---- */

static Sym *global(const Ctx *c, const char *name) {
    Sym *s = find_sym(c->m, name);
    if (s) return s;
    for (int i = 0; i < c->m->body_imports.n; i++)
        if (!strcmp(c->m->body_imports.v[i].local, name)) return c->m->body_imports.v[i].sym;
    return NULL;
}

static Var *local(const Ctx *c, const char *name) {
    for (int i = c->nvar - 1; i >= 0; i--)
        if (!strcmp(c->var[i].name, name)) return &c->var[i];
    return NULL;
}

static void bind(Ctx *c, const char *name, Type *t, VarKind kind) {
    if (c->nvar == c->cap) c->var = xrealloc(c->var, (c->cap = c->cap * 2 + 16) * sizeof *c->var);
    c->var[c->nvar++] = (Var){ name, t, kind, UNCONSUMED, c->depth, 0, 0, 0, 0 };
}

static void new_var(Ctx *c, int line, const char *name, Type *t, VarKind kind) {
    if (local(c, name))
        die(c->file, line, "A variable named `%s` already exists.", name);
    if (global(c, name))
        die(c->file, line, "The variable `%s` collides with a declaration.", name);
    bind(c, name, t, kind);
}

static Type *written(Ctx *c, const Node *spec) {
    return resolve_type(c->m, &c->typarams, c->file, spec);
}

static void add_typaram(Ctx *c, Node *tp) {
    Node *s = &c->typarams;
    s->kid = xrealloc(s->kid, (s->n + 1) * sizeof *s->kid);
    s->kid[s->n++] = tp;
}

static void add_region(Ctx *c, const Node *name, const char *unique) {
    Node *universe = xrealloc(NULL, sizeof *universe), *tp = xrealloc(NULL, sizeof *tp);
    *universe = (Node){ .kind = "universe", .text = "Region", .line = name->line };
    *tp = (Node){ .kind = "typaram", .text = name->text, .line = name->line, .n = 1, .cap = 1,
                  .kid = xrealloc(NULL, sizeof *tp->kid), .fold = unique };
    tp->kid[0] = universe;
    add_typaram(c, tp);
}

/* ---- expressions ---- */

/* ---- linearity ---- */

static int linear(const Type *t) { return t && (t->univ == U_LINEAR || t->univ == U_TYPE); }

/* Write references and mutable spans need not be consumed. */
static int must_consume(const Type *t) {
    return linear(t) && t->kind != TY_WRITE_REF && t->kind != TY_SPAN_MUT;
}

static void begin_use(Ctx *c) {
    for (int i = 0; i < c->nvar; i++) c->var[i].uses = c->var[i].reads = c->var[i].writes = 0;
}

/* Apply the appearances counted in one expression. */
static void end_use(Ctx *c, int line) {
    for (int i = 0; i < c->nvar; i++) {
        Var *v = &c->var[i];
        if (v->reads || v->writes) { /* anonymous borrows last for the expression */
            if (v->state == CONSUMED)
                die(c->file, line, "Cannot borrow `%s`: it was already consumed.", v->name);
            if (v->state == BORROWED_WRITE || (v->writes && v->state != UNCONSUMED) ||
                v->writes > 1 || (v->writes && v->reads))
                die(c->file, line, "`%s` is already borrowed.", v->name);
            if (v->uses && linear(v->type))
                die(c->file, line, "`%s` is consumed while borrowed.", v->name);
        }
        if (!v->uses || !linear(v->type)) continue;
        if (v->state == CONSUMED)
            die(c->file, line, "`%s` was already consumed.", v->name);
        if (v->state != UNCONSUMED)
            die(c->file, line, "`%s` is consumed while borrowed.", v->name);
        if (v->uses > 1)
            die(c->file, line, "`%s` is consumed more than once in one expression.", v->name);
        v->state = CONSUMED;
        if (v->depth != c->depth) v->pending = 1;
    }
}

/* A variable goes out of scope. */
static void leave(Ctx *c, int mark, int line) {
    for (int i = mark; i < c->nvar; i++)
        if (must_consume(c->var[i].type) && c->var[i].state != CONSUMED)
            die(c->file, line, "The linear variable `%s` is never consumed.", c->var[i].name);
    c->nvar = mark;
}

static Var *snapshot(const Ctx *c) {
    Var *s = xrealloc(NULL, (c->nvar + 1) * sizeof *s);
    if (c->nvar) memcpy(s, c->var, c->nvar * sizeof *s);
    return s;
}

static void restore(Ctx *c, const Var *s, int n) {
    if (n) memcpy(c->var, s, n * sizeof *s);
    c->nvar = n;
}

/* Every branch must leave each linear variable in the same state. */
static void consistent(Ctx *c, const Var *first, int line) {
    for (int i = 0; i < c->nvar; i++)
        if (linear(c->var[i].type) && c->var[i].state != first[i].state)
            die(c->file, line, "`%s` is used inconsistently between branches.", c->var[i].name);
}

static void condition(Ctx *c, const Node *n);

/* Was it used up when `loop` began, and not now? */
static int revived(const Var *v, int i, const Loop *loop) {
    return linear(v->type) && v->state != CONSUMED && loop->gone[i];
}

static void loop_body(Ctx *c, const Node *body, const Node *again, int line) {
    int n = c->nvar;
    char *before = xrealloc(NULL, n + 1);
    char *gone = xrealloc(NULL, n + 1);
    for (int i = 0; i < n; i++) {
        before[i] = (char)c->var[i].pending;
        gone[i] = c->var[i].state == CONSUMED;
    }
    c->depth++;
    Loop loop = { n, before, gone, c->loop };
    c->loop = &loop;
    block(c, body);
    if (again) condition(c, again);
    c->loop = loop.up;
    c->depth--;
    for (int i = 0; i < n; i++)
        if (c->var[i].pending && !before[i])
            die(c->file, line, "`%s` is consumed in the loop without being reassigned.",
                c->var[i].name);
    /* the loop may run any number of times, including none */
    for (int i = 0; i < n; i++)
        if (revived(&c->var[i], i, &loop))
            die(c->file, line, "`%s` was consumed before the loop, and is given a new value "
                "inside it.", c->var[i].name);
}

static Var *local(const Ctx *c, const char *name);

static void note_borrow(Ctx *c, const char *name, const char *mode) {
    Var *v = local(c, name);
    if (!v) return;
    if (mode[1]) v->writes++; else v->reads++; /* "&!" and "&~" are writes */
}

/* ---- generics ---- */

static Univ universe_of(const Node *typaram) {
    const char *u = typaram->kid[0]->text;
    return !strcmp(u, "Linear") ? U_LINEAR : !strcmp(u, "Type") ? U_TYPE
         : !strcmp(u, "Region") ? U_REGION : U_FREE;
}

static void generics(Binds *b, const Node *list, Module *owner) {
    for (int i = 0; list && i < list->n && b->n < MAXBIND; i++) {
        b->param[b->n] = list->kid[i];
        b->owner[b->n] = owner;
        b->type[b->n++] = NULL;
    }
}

static int param_index(const Binds *b, const Type *t) {
    for (int i = 0; t->kind == TY_VAR && i < b->n; i++)
        if (!strcmp(b->param[i]->text, t->name)) return i;
    return -1;
}

static Module *owner_of(const Sym *s) {
    for (Module *m = all_modules(); m; m = m->next)
        if (s >= m->sym && s < m->sym + m->nsym) return m;
    return NULL;
}

static int listed(const Module *m, const Node *instance) {
    for (int i = 0; i < m->iface->n; i++)
        if (is(m->iface->kid[i], "instance") && same_instance(m->iface->kid[i], instance))
            return 1;
    return 0;
}

/* Is there an instance of the class for a type with this head? Every loaded
 * module is searched, which accepts a little more than the original does. */
/* Does `t` satisfy the universe constraints of a generic instance argument? */
static int universes_fit(const Node *typarams, const Type *pattern, const Type *t) {
    if (pattern->kind == TY_VAR) {
        for (int i = 0; typarams && i < typarams->n; i++) {
            const Node *p = typarams->kid[i];
            if (strcmp(p->text, pattern->name)) continue;
            const char *u = p->kid[0]->text;
            if (!strcmp(u, "Free")) return t->univ == U_FREE;
            if (!strcmp(u, "Linear")) return t->univ == U_LINEAR;
        }
        return 1;
    }
    for (int i = 0; i < pattern->n && i < t->n; i++)
        if (!universes_fit(typarams, pattern->arg[i], t->arg[i])) return 0;
    return 1;
}

static int has_instance(Module *current, const Sym *cls, const Type *t) {
    for (Module *m = all_modules(); ; m = m->next) {
        if (!m) m = current; /* the module being checked is not listed yet */
        for (const Instance *in = m->instances; in; in = in->next) {
            const Type *a = in->arg;
            if (in->cls != cls || a->kind != t->kind) continue;
            if (m != current && m->iface && !listed(m, in->decl)) continue;
            if (t->kind == TY_NAMED && (a->mod != t->mod || strcmp(a->name, t->name))) continue;
            if ((t->kind == TY_INT || t->kind == TY_FLOAT) && strcmp(a->name, t->name)) continue;
            if (!universes_fit(in->decl->kid[0], a, t)) continue;
            return 1;
        }
        if (m == current) return 0;
    }
}

/* Match a parameter type of a generic callee against an actual type. */
static void match(Ctx *c, int line, Binds *b, const Type *want, Type *got) {
    if (!got) return;
    int i = param_index(b, want);
    if (i >= 0) {
        if (b->type[i]) {
            if (differ(b->type[i], got))
                die(c->file, line, "Type parameter `%s` is both %s and %s.", want->name,
                    show(b->type[i]), show(got));
            return;
        }
        Univ u = universe_of(b->param[i]);
        if ((u == U_FREE || u == U_LINEAR) && got->univ != u)
            die(c->file, line, "Type parameter `%s` cannot be bound to %s: wrong universe.",
                want->name, show(got));
        b->type[i] = got;
        return;
    }
    if (is_region(want) || is_region(got) || want->kind == TY_VAR || got->kind == TY_VAR) {
        if (differ(want, got))
            die(c->file, line, "Type mismatch: expected %s, got %s.", show(want), show(got));
        return;
    }
    if (want->kind != got->kind || want->n != got->n ||
        (want->kind == TY_NAMED && (want->mod != got->mod || strcmp(want->name, got->name))) ||
        ((want->kind == TY_INT || want->kind == TY_FLOAT) && strcmp(want->name, got->name)))
        die(c->file, line, "Type mismatch: expected %s, got %s.", show(want), show(got));
    for (int k = 0; k < want->n; k++) match(c, line, b, want->arg[k], got->arg[k]);
}

/* Like match, for the expected result: fills in parameters, reports nothing. */
static void infer(Binds *b, const Type *want, Type *got) {
    int i = param_index(b, want);
    if (i >= 0) {
        if (!b->type[i]) b->type[i] = got;
        return;
    }
    for (int k = 0; want->kind == got->kind && k < want->n && k < got->n; k++)
        infer(b, want->arg[k], got->arg[k]);
}

/* Replace bound parameters. NULL if one is still unbound. */
static Type *subst(const Binds *b, Type *t) {
    if (!t || !b->n) return t;
    int i = param_index(b, t);
    if (i >= 0) return b->type[i];
    if (!t->n) return t;
    Type *r = xrealloc(NULL, sizeof *r);
    *r = *t;
    r->arg = xrealloc(NULL, t->n * sizeof *r->arg);
    int linear = 0, type = 0;
    for (int k = 0; k < t->n; k++) {
        if (!(r->arg[k] = subst(b, t->arg[k]))) return NULL;
        linear |= r->arg[k]->univ == U_LINEAR;
        type |= r->arg[k]->univ == U_TYPE;
    }
    if (t->kind == TY_NAMED) { /* a Type-universe declaration depends on its arguments */
        const Sym *s = find_sym(t->mod, t->name);
        if (s && s->node->n > 1 && !strcmp(s->node->kid[1]->text, "Type"))
            r->univ = linear ? U_LINEAR : type ? U_TYPE : U_FREE;
    }
    return r;
}

/* Constraints such as `T: Type(Printable)` on bound parameters. */
static void constraints(Ctx *c, int line, const Binds *b) {
    for (int i = 0; i < b->n; i++) {
        const Type *t = b->type[i];
        if (!t || t->kind == TY_VAR) continue;
        for (int k = 1; k < b->param[i]->n; k++) {
            const char *name = b->param[i]->kid[k]->text;
            Module *m = b->owner[i];
            const Sym *cls = find_sym(m, name);
            for (int j = 0; !cls && j < m->body_imports.n; j++)
                if (!strcmp(m->body_imports.v[j].local, name)) cls = m->body_imports.v[j].sym;
            if (cls && !has_instance(c->m, cls, t))
                die(c->file, line, "No instance of `%s` for %s.", name, show(t));
        }
    }
}

static Node *mut(const Node *n) { return (Node *)n; }

static void note_use(const Node *n, Sym *s, Module *owner, const Sym *cls, const Binds *b) {
    Use *u = xrealloc(NULL, sizeof *u);
    memset(u, 0, sizeof *u);
    u->sym = s;
    u->owner = owner;
    u->cls = cls;
    if (b) u->b = *b;
    mut(n)->use = u;
}

/* ---- calls ---- */

static void walk_arguments(Ctx *c, const Node *call) {
    for (int i = 0; i < call->n; i++)
        expr(c, is(call->kid[i], "named") ? call->kid[i]->kid[0] : call->kid[i]);
}

/* Positional or named arguments against a list of parameters. */
static void arguments(Ctx *c, const Node *call, const Sig *g, Binds *b, int need_named) {
    int named = call->n && is(call->kid[0], "named");
    if (need_named && call->n && !named)
        die(c->file, call->line, "The constructor `%s` needs named arguments.", call->text);
    if (call->n != g->n)
        die(c->file, call->line, "`%s` expects %d arguments, got %d.", call->text, g->n, call->n);
    for (int i = 0; i < call->n; i++) {
        const Node *a = call->kid[i];
        int j = i;
        if (named) {
            for (j = 0; j < g->n && strcmp(g->v[j].name, a->text); j++) {}
            if (j == g->n)
                die(c->file, a->line, "`%s` has no parameter named `%s`.", call->text, a->text);
            for (int k = 0; k < i; k++)
                if (!strcmp(call->kid[k]->text, a->text))
                    die(c->file, a->line, "Argument `%s` is given twice.", a->text);
            a = a->kid[0];
        }
        Val v = expr(c, a);
        Type *want = g->v[j].type, *known = subst(b, want);
        if (known) expect_type(c, a->line, known, v);
        else match(c, a->line, b, want, v.t);
    }
}

/* The typeclass that declares a method. */
static const Sym *class_of(Module *m, const Node *method) {
    for (int pass = 0; pass < 2; pass++) {
        const Node *tree = pass ? m->body : m->iface;
        for (int i = 0; tree && i < tree->n; i++)
            for (int k = 0; is(tree->kid[i], "typeclass") && k < tree->kid[i]->n; k++)
                if (tree->kid[i]->kid[k] == method) return find_sym(m, tree->kid[i]->text);
    }
    return NULL;
}

static int constrained(Ctx *c, const char *var, const Sym *cls) {
    for (int i = c->typarams.n - 1; i >= 0; i--) {
        const Node *tp = c->typarams.kid[i];
        if (strcmp(tp->text, var)) continue;
        for (int k = 1; k < tp->n; k++)
            if (global(c, tp->kid[k]->text) == cls) return 1;
        return 0;
    }
    return 1; /* a parameter of the class itself */
}

/* Is the inside of this type private to another module? An interface which says
 * only `type Name: Linear` keeps other modules from making one, taking it apart
 * or looking into it. */
static int hidden_here(Ctx *c, const Module *mod, const char *name) {
    if (mod == c->m || !mod->iface) return 0;
    for (int i = 0; i < mod->iface->n; i++)
        if (is(mod->iface->kid[i], "opaque-type") && !strcmp(mod->iface->kid[i]->text, name))
            return 1;
    return 0;
}

static Val call(Ctx *c, const Node *n) {
    Type *asserted = c->asserted;
    c->asserted = NULL;
    Var *v = local(c, n->text);
    if (v) { /* calling a function pointer */
        Type *f = v->type && v->type->kind == TY_FNPTR ? v->type : NULL;
        if (!f) { walk_arguments(c, n); return val(NULL); }
        mut(n)->base = f;
        if (n->n != f->n - 1 || (n->n && is(n->kid[0], "named"))) {
            walk_arguments(c, n);
            if (n->n != f->n - 1) die(c->file, n->line, "Wrong number of arguments.");
            return val(f->arg[f->n - 1]);
        }
        for (int i = 0; i < n->n; i++) expect_type(c, n->line, f->arg[i], expr(c, n->kid[i]));
        return val(f->arg[f->n - 1]);
    }
    Sym *s = global(c, n->text);
    if (!s || (strcmp(s->kind, "function") && strcmp(s->kind, "record") &&
               strcmp(s->kind, "variant") && strcmp(s->kind, "method")))
        die(c->file, n->line, "Nothing callable is named `%s`.", n->text);
    const Sig *g = s->sig;
    Module *owner = owner_of(s);
    if (!owner) owner = c->m;
    if (!g) { walk_arguments(c, n); return val(NULL); }

    Binds b = { 0, {0}, {0}, {0} };
    const Sym *cls = NULL;
    Type *ret = g->ret;
    Sig fields;
    if (!strcmp(s->kind, "method")) {
        cls = class_of(owner, s->node);
        if (cls && cls->sig) generics(&b, cls->sig->typarams, owner); /* parameter 0 */
        else cls = NULL;
    }
    generics(&b, g->typarams, owner);
    if (!strcmp(s->kind, "record")) {
        if (hidden_here(c, owner, s->name))
            die(c->file, n->line, "`%s` can only be made by the module which defines it.",
                s->name);
        /* the record type applied to its own parameters */
        ret = xrealloc(NULL, sizeof *ret);
        const char *u = s->node->kid[1]->text;
        *ret = (Type){ TY_NAMED, !strcmp(u, "Linear") ? U_LINEAR : !strcmp(u, "Type") ? U_TYPE
                       : U_FREE, s->name, owner, b.n, NULL };
        ret->arg = xrealloc(NULL, (b.n + 1) * sizeof *ret->arg);
        for (int i = 0; i < b.n; i++) {
            ret->arg[i] = simple(TY_VAR, b.param[i]->text);
            ret->arg[i]->univ = universe_of(b.param[i]);
        }
        fields = *g;
        g = &fields;
    }
    arguments(c, n, g, &b, !strcmp(s->kind, "record") || !strcmp(s->kind, "variant"));
    if (ret && asserted && !subst(&b, ret)) infer(&b, ret, asserted);
    constraints(c, n->line, &b);
    for (int i = 0; i < b.n; i++)
        if (!b.type[i] && universe_of(b.param[i]) != U_REGION)
            die(c->file, n->line, "Cannot tell what `%s` is in this call to `%s`.",
                b.param[i]->text, n->text);
    if (cls && b.type[0] && b.type[0]->kind != TY_VAR && !has_instance(c->m, cls, b.type[0]))
        die(c->file, n->line, "No instance of `%s` for %s.", cls->name, show(b.type[0]));
    if (cls && b.type[0] && b.type[0]->kind == TY_VAR && !constrained(c, b.type[0]->name, cls))
        die(c->file, n->line, "`%s` is not constrained to implement `%s`.",
            b.type[0]->name, cls->name);
    note_use(n, s, owner, cls, &b);
    return val(subst(&b, ret));
}

/* ---- paths and borrows ---- */

static int is_ref(const Type *t) { return t->kind == TY_READ_REF || t->kind == TY_WRITE_REF; }

static Type *make_ref(TypeKind kind, Type *target, Type *region) {
    Type *t = simple(kind, NULL);
    t->univ = kind == TY_WRITE_REF ? U_LINEAR : U_FREE;
    t->n = 2;
    t->arg = xrealloc(NULL, 2 * sizeof *t->arg);
    t->arg[0] = target;
    t->arg[1] = region;
    return t;
}

/* Every borrow has its own region. */
static const char *fresh(const char *name) {
    static int count;
    char *s = xrealloc(NULL, strlen(name) + 16);
    sprintf(s, "%s'%d", name, ++count);
    return s;
}

static Type *region(const char *name) {
    Type *t = simple(TY_VAR, name);
    t->univ = U_REGION;
    return t;
}

/* `&x`, `&!x` and `&~x`. A write borrow needs a mutable variable. */
static Type *borrow(Ctx *c, int line, const char *name, const char *mode) {
    Var *v = local(c, name);
    if (!v) die(c->file, line, "No variable named `%s`.", name);
    if (!strcmp(mode, "&!")) {
        if (v->kind == V_LET && v->type)
            die(c->file, line, "Cannot borrow the immutable variable `%s` mutably.", name);
        if (v->kind == V_PARAM && v->type && v->type->kind != TY_WRITE_REF)
            die(c->file, line, "Cannot borrow the parameter `%s` mutably.", name);
    }
    if (!v->type) return NULL;
    if (!strcmp(mode, "&~")) {
        if (v->type->kind != TY_WRITE_REF)
            die(c->file, line, "Cannot reborrow `%s`: it is not a mutable reference.", name);
        return make_ref(TY_WRITE_REF, v->type->arg[0], region(fresh("~")));
    }
    return make_ref(!strcmp(mode, "&!") ? TY_WRITE_REF : TY_READ_REF, v->type, region(fresh("~")));
}

/* The fields of a record type, checking that this module may see them. */
static const Sig *record_fields(Ctx *c, int line, const Type *t, Binds *b) {
    if (t->kind != TY_NAMED)
        die(c->file, line, "Cannot access a field of %s, which is not a record.", show(t));
    const Sym *s = find_sym(t->mod, t->name);
    if (!s || strcmp(s->kind, "record"))
        die(c->file, line, "Cannot access a field of %s, which is not a record.", show(t));
    if (t->mod != c->m) {
        if (!s->exported || hidden_here(c, t->mod, t->name)) die(c->file, line, "The fields of `%s` are not public.", t->name);
    }
    if (!s->sig) return NULL;
    generics(b, s->sig->typarams, t->mod);
    for (int i = 0; i < b->n && i < t->n; i++) b->type[i] = t->arg[i];
    return s->sig;
}

/* One path element applied to a value of type t. `write` is cleared when the
 * path goes through a read reference. */
static Type *step_(Ctx *c, const Node *e, Type *t, int *write, int ref_path) {
    if (is(e, "index")) {
        Val i = expr(c, e->kid[0]);
        if (i.t && i.lit != 1 && i.t->kind == TY_INT && strcmp(i.t->name, "Index"))
            die(c->file, e->line, "An index must be Index, not %s.", show(i.t));
        if (!t || t->kind == TY_VAR) return NULL;
        if (t->kind != TY_SPAN && t->kind != TY_SPAN_MUT)
            die(c->file, e->line, "Cannot index %s, which is not a span.", show(t));
        if (t->kind == TY_SPAN) *write = 0;
        return t->arg[0];
    }
    if (!t || t->kind == TY_VAR) return NULL;
    /* inside &(...) the head is already a reference, so `->` acts like `.` */
    if (is(e, "ptr-slot") && !ref_path) {
        if (!is_ref(t)) die(c->file, e->line, "`->` needs a reference, not %s.", show(t));
        *write = t->kind == TY_WRITE_REF;
        t = t->arg[0];
        if (t->kind == TY_VAR) return NULL;
    }
    Binds b = { 0, {0}, {0}, {0} };
    const Sig *g = record_fields(c, e->line, t, &b);
    if (!g) return NULL;
    for (int i = 0; i < g->n; i++)
        if (!strcmp(g->v[i].name, e->text)) return subst(&b, g->v[i].type);
    die(c->file, e->line, "`%s` has no field named `%s`.", t->name, e->text);
    return NULL;
}

static Type *step(Ctx *c, const Node *e, Type *t, int *write, int ref_path) {
    Type *r = step_(c, e, t, write, ref_path);
    mut(e)->ty = r;
    return r;
}

/* head.a->b[i]: a value path reads through the head; &(head...) is a
 * reference path, whose head is already a reference or span. */
static Val path(Ctx *c, const Node *n) {
    Var *v = local(c, n->text);
    Sym *s = v ? NULL : global(c, n->text);
    if (!v && !s) die(c->file, n->line, "No variable named `%s`.", n->text);
    Type *t = v ? v->type : s->sig && !strcmp(s->kind, "constant") ? s->sig->ret : NULL;
    int ref = is(n, "ref-path"), write = 1;
    Type *head = t;
    mut(n)->base = head;
    if (s) note_use(n, s, owner_of(s) ? owner_of(s) : c->m, NULL, NULL);
    if (ref && t) {
        if (is_ref(t)) { write = t->kind == TY_WRITE_REF; t = t->arg[0]; }
        else if (t->kind == TY_SPAN || t->kind == TY_SPAN_MUT) write = t->kind == TY_SPAN_MUT;
        else if (t->kind != TY_VAR)
            die(c->file, n->line, "`&(...)` needs a reference, not %s.", show(t));
    }
    Type *lives = NULL; /* region of the last read span indexed */
    for (int i = 0; i < n->n; i++) {
        if (ref && t && t->kind == TY_SPAN && is(n->kid[i], "index")) lives = t->arg[1];
        t = step(c, n->kid[i], t, &write, ref);
    }
    if (!t) return val(NULL);
    if (!ref) {
        if (t->univ == U_LINEAR || t->univ == U_TYPE)
            die(c->file, n->line, "Cannot copy the linear value of type %s out of a path.", show(t));
        return val(t);
    }
    return val(make_ref(write ? TY_WRITE_REF : TY_READ_REF, t,
                        lives ? lives : head && (is_ref(head) || head->kind == TY_SPAN || head->kind == TY_SPAN_MUT)
                        ? head->arg[1] : region(fresh("~"))));
}

/* `x.a := v` and friends. */
static void assign_path(Ctx *c, const Node *lhs, const Node *rhs) {
    Var *v = local(c, lhs->text);
    if (!v) die(c->file, lhs->line, "Cannot assign to `%s`: not a variable.", lhs->text);
    Type *t = v->type;
    mut(lhs)->base = t;
    /* any path assignment borrows its head mutably */
    if (lhs->n) borrow(c, lhs->line, lhs->text, "&!");
    begin_use(c);
    Val value = expr(c, rhs);
    end_use(c, lhs->line);
    begin_use(c);
    note_borrow(c, lhs->text, "&!");
    int write = 1;
    for (int i = 0; i < lhs->n; i++) t = step(c, lhs->kid[i], t, &write, 0);
    end_use(c, lhs->line);
    if (!write) die(c->file, lhs->line, "Cannot assign through a read reference.");
    if (t && (t->univ == U_LINEAR || t->univ == U_TYPE))
        die(c->file, lhs->line, "Cannot overwrite a linear value of type %s.", show(t));
    expect_type(c, lhs->line, t, value);
}

/* The original folds arithmetic on literals before type checking. It uses big
 * integers; 128 bits (a GCC/Clang extension) with overflow checks is used here. */
__extension__ typedef __int128 Wide;

static int fold(Ctx *c, const Node *n, Wide *out) {
    if (is(n, "int")) {
        const char *p = n->text;
        int neg = *p == '-';
        if (*p == '-' || *p == '+') p++;
        Wide v = 0;
        for (; *p; p++)
            if (__builtin_mul_overflow(v, 10, &v) || __builtin_add_overflow(v, *p - '0', &v))
                die(c->file, n->line, "Integer constant too large.");
        *out = neg ? -v : v;
        return 1;
    }
    Wide a, b;
    if (!is(n, "arith") || !fold(c, n->kid[0], &a) || !fold(c, n->kid[1], &b)) return 0;
    int bad = 0;
    switch (n->text[0]) {
    case '+': bad = __builtin_add_overflow(a, b, out); break;
    case '-': bad = __builtin_sub_overflow(a, b, out); break;
    case '*': bad = __builtin_mul_overflow(a, b, out); break;
    default:
        if (!b) die(c->file, n->line, "Division by zero in a constant.");
        *out = a / b;
    }
    if (bad) die(c->file, n->line, "Integer constant too large.");
    return 1;
}

static const char *decimal(Wide v) {
    char buf[48], *p = buf + sizeof buf;
    int neg = v < 0;
    *--p = 0;
    do {
        int d = (int)(v % 10);
        *--p = (char)('0' + (d < 0 ? -d : d));
        v /= 10;
    } while (v);
    if (neg) *--p = '-';
    return xstrndup(p, strlen(p));
}

static Val expr_(Ctx *c, const Node *n) {
    Wide folded;
    if (is(n, "arith") && fold(c, n, &folded)) {
        mut(n)->fold = decimal(folded);
        return (Val){ simple(TY_INT, "Int32"), 1, n->fold };
    }
    if (is(n, "nil")) return val(unit());
    if (is(n, "bool")) return val(boolean());
    if (is(n, "int")) return (Val){ simple(TY_INT, "Int32"), 1, n->text };
    if (is(n, "float")) return (Val){ simple(TY_FLOAT, "Float64"), 2, n->text };
    if (is(n, "string")) {
        Type *t = simple(TY_SPAN, NULL);
        t->n = 2;
        t->arg = xrealloc(NULL, 2 * sizeof *t->arg);
        t->arg[0] = simple(TY_INT, "Nat8");
        t->arg[1] = simple(TY_STATIC, "Static");
        return val(t);
    }
    if (is(n, "var")) {
        Var *v = local(c, n->text);
        if (v) { v->uses++; return val(v->type); }
        Sym *s = global(c, n->text);
        Module *owner = s && owner_of(s) ? owner_of(s) : c->m;
        if (s) note_use(n, s, owner, NULL, NULL);
        if (s && !strcmp(s->kind, "constant")) return val(s->sig ? s->sig->ret : NULL);
        if (s && !strcmp(s->kind, "function")) { /* function pointer */
            if (!s->sig || !s->sig->ret) return val(NULL);
            Type *f = simple(TY_FNPTR, NULL);
            f->n = s->sig->n + 1;
            f->arg = xrealloc(NULL, f->n * sizeof *f->arg);
            for (int i = 0; i < s->sig->n; i++) f->arg[i] = s->sig->v[i].type;
            f->arg[s->sig->n] = s->sig->ret;
            /* a generic function takes its type arguments from the expected type */
            Binds b = { 0, {0}, {0}, {0} };
            generics(&b, s->sig->typarams, owner);
            if (b.n && c->asserted && c->asserted->kind == TY_FNPTR)
                match(c, n->line, &b, f, c->asserted);
            if (b.n && !subst(&b, f))
                die(c->file, n->line, "`%s` is generic, so its type is ambiguous here.", n->text);
            note_use(n, s, owner, NULL, &b);
            return val(subst(&b, f));
        }
        die(c->file, n->line, "No variable named `%s`.", n->text);
    }
    if (is(n, "call")) return call(c, n);
    if (is(n, "arith")) {
        Val a = expr(c, n->kid[0]), b = expr(c, n->kid[1]);
        Type *t = a.t;
        if (!t) return val(NULL);
        if (a.lit && !b.lit && b.t) { /* the other operand decides the type */
            t = b.t;
            if (t->kind == TY_INT) expect_type(c, n->line, t, a);
        }
        if (differ(t, b.t) && !a.lit && !b.lit)
            die(c->file, n->line, "Arithmetic on different types: %s and %s.", show(t), show(b.t));
        if (t->kind != TY_INT && t->kind != TY_FLOAT && t->kind != TY_VAR)
            die(c->file, n->line, "Arithmetic needs numbers, not %s.", show(t));
        if (b.lit) expect_type(c, n->line, t, b);
        return val(t);
    }
    if (is(n, "compare")) {
        Val a = expr(c, n->kid[0]), b = expr(c, n->kid[1]);
        expect_type(c, n->line, a.t, b);
        return val(boolean());
    }
    if (is(n, "and") || is(n, "or") || is(n, "not")) {
        for (int i = 0; i < n->n; i++) {
            Type *t = expr(c, n->kid[i]).t;
            if (t && t->kind != TY_BOOL)
                die(c->file, n->line, "`%s` needs Bool operands, not %s.", n->kind, show(t));
        }
        return val(boolean());
    }
    if (is(n, "if-expr")) {
        Type *k = expr(c, n->kid[0]).t;
        Val a = expr(c, n->kid[1]), b = expr(c, n->kid[2]);
        if (k && k->kind != TY_BOOL)
            die(c->file, n->line, "The condition of `if` must be Bool, not %s.", show(k));
        if (differ(a.t, b.t))
            die(c->file, n->line, "The branches of `if` differ: %s and %s.", show(a.t), show(b.t));
        return val(a.t ? a.t : b.t);
    }
    if (is(n, "cast")) {
        Type *want = written(c, n->kid[1]);
        c->asserted = want;
        Val v = expr(c, n->kid[0]);
        c->asserted = NULL;
        if ((v.lit == 1 && want->kind == TY_INT) || (v.lit == 2 && want->kind == TY_FLOAT))
            return (Val){ want, v.lit, v.text };
        if (v.t && v.t->kind == TY_WRITE_REF) {
            if (want->kind != TY_READ_REF || differ(want->arg[0], v.t->arg[0]) ||
                differ(want->arg[1], v.t->arg[1]))
                die(c->file, n->line, "Cannot cast %s to %s.", show(v.t), show(want));
        } else if (differ(want, v.t))
            die(c->file, n->line, "Cannot cast %s to %s.", show(v.t), show(want));
        return val(want);
    }
    if (is(n, "sizeof")) {
        mut(n)->base = written(c, n->kid[0]);
        return val(simple(TY_INT, "ByteSize"));
    }
    if (is(n, "embed")) {
        for (int i = 1; i < n->n; i++) expr(c, n->kid[i]);
        return val(written(c, n->kid[0]));
    }
    if (is(n, "borrow-read") || is(n, "borrow-write") || is(n, "reborrow")) {
        const char *mode = is(n, "borrow-read") ? "&" : is(n, "borrow-write") ? "&!" : "&~";
        note_borrow(c, n->text, mode);
        return val(borrow(c, n->line, n->text, mode));
    }
    if (is(n, "path")) {
        note_borrow(c, n->text, "&"); /* a value path reads through a borrow */
        return path(c, n);
    }
    if (is(n, "ref-path")) { /* `&(x...)` uses the reference x itself */
        Var *v = local(c, n->text);
        if (v) v->uses++;
        return path(c, n);
    }
    if (is(n, "deref")) {
        Type *t = expr(c, n->kid[0]).t;
        if (!t || t->kind == TY_VAR) return val(NULL);
        if (!is_ref(t)) die(c->file, n->line, "Cannot dereference %s.", show(t));
        t = t->arg[0];
        if (t->univ == U_LINEAR || t->univ == U_TYPE)
            die(c->file, n->line, "Cannot dereference to the linear type %s.", show(t));
        return val(t);
    }
    return val(NULL);
}

static Val expr(Ctx *c, const Node *n) {
    Val v = expr_(c, n);
    if (!v.t) /* never skip silently: what is not typed is not checked */
        die(c->file, n->line, "Cannot work out the type of this expression.");
    mut(n)->ty = v.t;
    return v;
}

/* ---- statements ---- */

static void condition(Ctx *c, const Node *n) {
    begin_use(c);
    Type *t = expr(c, n).t;
    end_use(c, n->line);
    if (t && t->kind != TY_BOOL)
        die(c->file, n->line, "A condition must be Bool, not %s.", show(t));
}

static void bound(Ctx *c, const Node *n) {
    begin_use(c);
    Val v = expr(c, n);
    end_use(c, n->line);
    if (v.t && v.lit != 1 && (v.t->kind != TY_INT || strcmp(v.t->name, "Index")))
        die(c->file, n->line, "A `for` bound must be Index, not %s.", show(v.t));
}

/* How control can leave `n` other than by reaching its end: bit 1 by `return`
 * (or abort), bit 2 by `break` or `continue`. 0 if it may reach the end. */
static int leaves(const Node *n) {
    if (is(n, "block")) return n->n ? leaves(n->kid[n->n - 1]) : 0;
    if (is(n, "return")) return 1;
    if (is(n, "break") || is(n, "continue")) return 2;
    if (is(n, "discard"))
        return is(n->kid[0], "call") && !strcmp(n->kid[0]->text, "abort");
    if (is(n, "if")) {
        int a = leaves(n->kid[1]), b = leaves(n->kid[2]);
        return a && b ? a | b : 0;
    }
    if (is(n, "case")) {
        int all = 0;
        for (int i = 1; i < n->n; i++) {
            int one = leaves(n->kid[i]->kid[n->kid[i]->n - 1]);
            if (!one) return 0;
            all |= one;
        }
        return all;
    }
    if (is(n, "borrow")) return leaves(n->kid[4]);
    return 0;
}

/* A branch which ends in `return`, `abort`, `break` or `continue` does not go on
 * to what follows, so it need not agree with the other branches. Each of these
 * checks for itself that nothing is left behind. */
static int jumps_away(const Node *n) { return leaves(n) != 0; }

/* A `break` or `continue` must not skip past what has to be done. */
static void jump(Ctx *c, const Node *n) {
    const Loop *loop = c->loop;
    for (int i = 1; i < n->level; i++) loop = loop->up;
    for (int i = 0; i < c->nvar; i++) {
        const Var *v = &c->var[i];
        if (i < loop->nvar) { /* from outside the loop */
            if (v->pending && !loop->pending[i])
                die(c->file, n->line, "`%s` is consumed in the loop without being reassigned "
                    "before this %s.", v->name, n->kind);
            if (revived(v, i, loop))
                die(c->file, n->line, "`%s` was consumed before the loop, and is given a new "
                    "value before this %s.", v->name, n->kind);
        } else if (must_consume(v->type) && v->state != CONSUMED) /* from inside */
            die(c->file, n->line, "`%s` is not consumed before this %s.", v->name, n->kind);
    }
}

static void statement(Ctx *c, const Node *n) {
    if (is(n, "let") || is(n, "var-decl")) {
        if (local(c, n->text))
            die(c->file, n->line, "A variable named `%s` already exists.", n->text);
        if (global(c, n->text))
            die(c->file, n->line, "The variable `%s` collides with a declaration.", n->text);
        Type *t = written(c, n->kid[0]);
        mut(n)->ty = t;
        c->asserted = t;
        begin_use(c);
        expect_type(c, n->line, t, expr(c, n->kid[1]));
        end_use(c, n->line);
        c->asserted = NULL;
        bind(c, n->text, t, n->kind[0] == 'l' ? V_LET : V_VAR);
    } else if (is(n, "destructure")) {
        VarKind kind = n->text[0] == 'l' ? V_LET : V_VAR;
        begin_use(c);
        Type *t = expr(c, n->kid[n->n - 1]).t;
        end_use(c, n->line);
        mut(n)->ty = t;
        Binds tb = { 0, {0}, {0}, {0} };
        const Sig *g = NULL;
        if (t && t->kind != TY_VAR) {
            g = record_fields(c, n->line, t, &tb);
            if (g && g->n != n->n - 1)
                die(c->file, n->line, "Destructuring must name every field of %s.", show(t));
        }
        for (int i = 0; i < n->n - 1; i++) {
            const Node *b = n->kid[i]; /* name, optional rename, type */
            const char *name = b->n == 2 ? b->kid[0]->text : b->text;
            Type *declared = written(c, b->kid[b->n - 1]);
            mut(b)->ty = declared;
            if (g) {
                int j = 0;
                while (j < g->n && strcmp(g->v[j].name, b->text)) j++;
                if (j == g->n) die(c->file, b->line, "No field named `%s`.", b->text);
                Type *actual = subst(&tb, g->v[j].type);
                if (differ(declared, actual))
                    die(c->file, b->line, "`%s` is %s, not %s.", b->text, show(actual),
                        show(declared));
            }
            new_var(c, b->line, name, declared, kind);
        }
    } else if (is(n, "assign")) {
        const Node *lhs = n->kid[0];
        if (is(lhs, "var")) {
            begin_use(c);
            Val v = expr(c, n->kid[1]);
            end_use(c, n->line);
            Var *x = local(c, lhs->text);
            if (!x) die(c->file, n->line, "Cannot assign to `%s`: not a variable.", lhs->text);
            if (x->kind != V_VAR)
                die(c->file, n->line, "Cannot assign to the %s `%s`.",
                    x->kind == V_PARAM ? "parameter" : "immutable variable", lhs->text);
            expect_type(c, n->line, x->type, v);
            /* stricter than the original: a reference into x would be left dangling */
            if (x->state == BORROWED_READ || x->state == BORROWED_WRITE)
                die(c->file, n->line, "Cannot assign to `%s` while it is borrowed.", x->name);
            if (linear(x->type) && x->state != CONSUMED)
                die(c->file, n->line, "Assigning to `%s` would forget its linear value.", x->name);
            x->state = UNCONSUMED;
            x->pending = 0;
        } else assign_path(c, lhs, n->kid[1]);
    } else if (is(n, "discard")) {
        begin_use(c);
        Type *t = expr(c, n->kid[0]).t;
        end_use(c, n->line);
        if (t && (t->univ == U_LINEAR || t->univ == U_TYPE))
            die(c->file, n->line, "Cannot discard a value of the linear type %s.", show(t));
    } else if (is(n, "return")) {
        c->asserted = c->ret;
        begin_use(c);
        expect_type(c, n->line, c->ret, expr(c, n->kid[0]));
        end_use(c, n->line);
        c->asserted = NULL;
        for (int i = 0; i < c->nvar; i++)
            if (must_consume(c->var[i].type) && c->var[i].state != CONSUMED)
                die(c->file, n->line, "`%s` is not consumed before this return.", c->var[i].name);
    } else if (is(n, "if")) {
        condition(c, n->kid[0]);
        int count = c->nvar;
        Var *before = snapshot(c);
        block(c, n->kid[1]);
        Var *taken = snapshot(c);
        restore(c, before, count);
        if (is(n->kid[2], "block")) block(c, n->kid[2]);
        else if (is(n->kid[2], "if")) statement(c, n->kid[2]);
        if (jumps_away(n->kid[1])) return; /* go on from the other branch */
        if (!jumps_away(n->kid[2])) consistent(c, taken, n->line);
        restore(c, taken, count);
    } else if (is(n, "while")) {
        condition(c, n->kid[0]);
        loop_body(c, n->kid[1], n->kid[0], n->line);
    } else if (is(n, "for")) {
        bound(c, n->kid[0]);
        bound(c, n->kid[1]);
        int mark = c->nvar;
        new_var(c, n->line, n->text, simple(TY_INT, "Index"), V_LET);
        loop_body(c, n->kid[2], NULL, n->line);
        c->nvar = mark;
    } else if (is(n, "case")) {
        begin_use(c);
        Type *t = expr(c, n->kid[0]).t;
        end_use(c, n->line);
        mut(n)->ty = t;
        TypeKind through = TY_NAMED; /* or the kind of reference matched on */
        Type *from = NULL;           /* and its region */
        if (t && is_ref(t)) { through = t->kind; from = t->arg[1]; t = t->arg[0]; }
        const Node *un = NULL;
        if (t && t->kind == TY_NAMED) {
            Sym *s = find_sym(t->mod, t->name);
            if (s && !strcmp(s->kind, "union")) {
                if (hidden_here(c, t->mod, t->name))
                    die(c->file, n->line, "The cases of `%s` are not public.", t->name);
                un = s->node;
            }
        }
        if (un) {
            int cases = 0;
            for (int i = 0; i < un->n; i++) {
                if (!is(un->kid[i], "variant")) continue;
                int found = 0;
                for (int j = 1; j < n->n; j++) found += !strcmp(n->kid[j]->text, un->kid[i]->text);
                if (found != 1) die(c->file, n->line, "`case` is not exhaustive.");
                cases++;
            }
            if (cases != n->n - 1) die(c->file, n->line, "`case` has the wrong set of cases.");
        }
        int mark = c->nvar;
        Var *before = snapshot(c), *first = NULL;
        for (int i = 1; i < n->n; i++) {
            const Node *w = n->kid[i];
            restore(c, before, mark);
            for (int j = 0; j < w->n - 1; j++) {
                const Node *b = w->kid[j];
                const char *name = b->n == 2 ? b->kid[0]->text : b->text;
                Type *declared = written(c, b->kid[b->n - 1]);
                mut(b)->ty = declared;
                const Sym *cs = un ? find_sym(t->mod, w->text) : NULL;
                if (cs && cs->sig) {
                    Binds tb = { 0, {0}, {0}, {0} };
                    generics(&tb, cs->sig->typarams, t->mod);
                    for (int k = 0; k < tb.n && k < t->n; k++) tb.type[k] = t->arg[k];
                    int f = 0;
                    while (f < cs->sig->n && strcmp(cs->sig->v[f].name, b->text)) f++;
                    if (f == cs->sig->n) die(c->file, b->line, "No field named `%s`.", b->text);
                    Type *actual = subst(&tb, cs->sig->v[f].type);
                    if (actual && through != TY_NAMED) actual = make_ref(through, actual, from);
                    if (differ(declared, actual))
                        die(c->file, b->line, "`%s` is %s, not %s.", b->text, show(actual),
                            show(declared));
                }
                new_var(c, b->line, name, declared, V_LET);
            }
            block(c, w->kid[w->n - 1]);
            leave(c, mark, w->line);
            if (jumps_away(w->kid[w->n - 1])) continue;
            if (first) consistent(c, first, n->line);
            else first = snapshot(c);
        }
        if (first) restore(c, first, mark);
    } else if (is(n, "break") || is(n, "continue")) {
        jump(c, n);
    } else if (is(n, "borrow")) {
        /* kids: type, region, mode, original, block[, written mode] */
        const Node *orig = n->kid[3];
        Type *t = borrow(c, n->line, orig->text, n->kid[2]->text);
        const char *unique = fresh(n->kid[1]->text);
        if (t) t->arg[1] = region(unique);
        mut(n)->ty = t;
        int mark = c->nvar, regions = c->typarams.n;
        Var *o = local(c, orig->text);
        int at = (int)(o - c->var);
        int reading = !strcmp(n->kid[2]->text, "&");
        State was = o->state;
        if (was != UNCONSUMED && !(reading && was == BORROWED_READ))
            die(c->file, n->line, "Cannot borrow `%s`: it is consumed or already borrowed.",
                orig->text);
        o->state = reading ? BORROWED_READ : BORROWED_WRITE;
        add_region(c, n->kid[1], unique);
        if (n->n > 5 && t) { /* the written type must be the real one */
            const Type *w = written(c, n->kid[0]);
            int write = !strcmp(n->kid[5]->text, "&!");
            if (write != (t->kind == TY_WRITE_REF) || differ(w, t->arg[0]))
                die(c->file, n->line, "`%s` is declared as %s[%s, %s] but is %s[%s, %s].",
                    n->text, n->kid[5]->text, show(w), n->kid[1]->text,
                    t->kind == TY_WRITE_REF ? "&!" : "&", show(t->arg[0]), n->kid[1]->text);
        }
        new_var(c, n->line, n->text, t, V_LET);
        block(c, n->kid[4]);
        leave(c, mark, n->line);
        c->var[at].state = was;
        c->typarams.n = regions;
    }
}

static void block(Ctx *c, const Node *n) {
    int mark = c->nvar;
    for (int i = 0; i < n->n; i++) {
        const Node *s = n->kid[i];
        if (i + 1 < n->n && (is(s, "break") || is(s, "continue")))
            die(c->file, n->kid[i + 1]->line, "Nothing can follow `%s` in its block.", s->kind);
        statement(c, s);
    }
    leave(c, mark, n->line);
}

/* ---- declarations ---- */

static int ends_in_return(const Node *n) {
    if (is(n, "block")) return n->n && ends_in_return(n->kid[n->n - 1]);
    if (is(n, "return")) return 1;
    if (is(n, "discard"))
        return is(n->kid[0], "call") && !strcmp(n->kid[0]->text, "abort");
    if (is(n, "if")) {
        const Node *other = n->kid[2];
        int implicit = is(other, "skip") && other->text;
        return ends_in_return(n->kid[1]) && (implicit || ends_in_return(other));
    }
    if (is(n, "case")) {
        for (int i = 1; i < n->n; i++)
            if (!ends_in_return(n->kid[i]->kid[n->kid[i]->n - 1])) return 0;
        return 1;
    }
    /* a `break` or `continue` can get out of a loop without returning */
    if (is(n, "while")) return !n->jumps && ends_in_return(n->kid[1]);
    if (is(n, "for")) return !n->jumps && ends_in_return(n->kid[2]);
    if (is(n, "borrow")) return ends_in_return(n->kid[4]);
    return 0;
}

/* decl is a function or method node with a body; g is its signature. */
static void body(Ctx *c, const Node *decl, const Sig *g) {
    const Node *b = NULL;
    for (int i = 0; i < decl->n; i++)
        if (is(decl->kid[i], "block")) b = decl->kid[i];
    if (!b || !g) return;
    for (int i = 0; i < decl->n; i++) /* foreign functions have no body */
        for (int j = 0; is(decl->kid[i], "pragmas") && j < decl->kid[i]->n; j++)
            if (!strcmp(decl->kid[i]->kid[j]->text, "Foreign_Import")) return;
    c->nvar = c->depth = 0;
    c->ret = g->ret;
    int i = 0;
    for (int k = 0; k < decl->n; k++) /* the body's own parameter names */
        if (is(decl->kid[k], "param") && i < g->n)
            new_var(c, decl->line, decl->kid[k]->text, g->v[i++].type, V_PARAM);
    block(c, b);
    if (!ends_in_return(b))
        die(c->file, decl->line, "`%s` does not end in a return statement.", decl->text);
}

static void use_typarams(Ctx *c, const Node *list) {
    for (int i = 0; list && i < list->n; i++) add_typaram(c, list->kid[i]);
}

void check_bodies(Module *m) {
    Ctx c = { m, m->body_file, { .kind = "typarams" }, NULL, 0, 0, NULL, NULL, 0, NULL };
    for (int i = 0; i < m->body->n; i++) {
        const Node *d = m->body->kid[i];
        c.typarams.n = c.nvar = 0;
        if (is(d, "function")) {
            Sym *s = find_sym(m, d->text);
            use_typarams(&c, d->kid[0]);
            body(&c, d, s ? s->sig : NULL);
        } else if (is(d, "constant")) {
            Sym *s = find_sym(m, d->text);
            if (s && s->sig) expect_type(&c, d->line, s->sig->ret, expr(&c, d->kid[1]));
        }
    }
    for (const Instance *in = m->instances; in; in = in->next) {
        int k = 0;
        for (int i = 0; i < in->decl->n; i++) {
            const Node *meth = in->decl->kid[i];
            if (!is(meth, "method") || k >= in->n) continue;
            c.typarams.n = c.nvar = 0;
            use_typarams(&c, in->decl->kid[0]);
            use_typarams(&c, meth->kid[0]);
            body(&c, meth, in->method[k++]);
        }
    }
}
