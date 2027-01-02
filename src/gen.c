/* C code generation with monomorphization. Follows Monomorphize.ml,
 * CodeGen.ml and Entrypoint.ml, but works from the annotated syntax tree.
 * Only what is reachable from the entry point (and foreign exports) is emitted.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "type.h"
#include "gen.h"
#include "prelude_data.h"
#include "os_helpers.h"

static int needs_os_helpers, needs_serial_helpers, needs_gtk_helpers;
static int needs_threads; /* a pthread_ function is imported */
static int needs_thread_helpers;

const char *gen_libraries(void) {
    if (needs_gtk_helpers) /* GTK brings the thread library with it */
        return " -lgtk-3 -lgobject-2.0 -lglib-2.0";
    return needs_threads ? " -lpthread" : "";
}

typedef struct { char *p; size_t n, cap; } Buf;

static void put(Buf *b, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int need = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (b->n + need + 1 > b->cap) b->p = xrealloc(b->p, b->cap = (b->n + need + 1) * 2);
    va_start(ap, fmt);
    vsnprintf(b->p + b->n, need + 1, fmt, ap);
    va_end(ap);
    b->n += need;
}

static char *fm(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int need = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    char *s = xrealloc(NULL, need + 1);
    va_start(ap, fmt);
    vsnprintf(s, need + 1, fmt, ap);
    va_end(ap);
    return s;
}

static const char *text(const Buf *b) { return b->p ? b->p : ""; }

/* The type arguments in force while one instantiation is being emitted. */
typedef struct { const char *name; Type *type; } Arg;
typedef struct { Arg v[2 * MAXBIND]; int n; } Env;

typedef struct {
    Module *m;
    const char *file;
    const Env *env;
    Buf *out;
    int tmp;
} Gen;

typedef struct Fn {
    const char *key, *name;
    Module *m;
    const Node *decl;
    const Sig *sig;
    Env env;
    struct Fn *next;
} Fn;

typedef struct Named {
    const char *key, *name;
    Type *type;
    int state; /* 0 declared, 1 being defined, 2 defined */
    struct Named *next;
} Named;

typedef struct Const { const Sym *sym; const char *name; struct Const *next; } Const;

static Fn *fns, *last_fn;
static Named *nameds, *last_named;
static Const *consts;
static Buf typedefs, structs, globals, protos, bodies, inits, exports;
static int counter;

static char *expr(Gen *g, const Node *n);
static void block(Gen *g, const Node *n);
static void define(Named *t);

static void unsupported(const Gen *g, const Node *n, const char *what) {
    die(g->file, n ? n->line : 0, "Cannot generate code for %s yet.", what);
}

/* ---- names ---- */

static char *flat(const char *s) {
    char *r = xstrndup(s, strlen(s));
    for (char *p = r; *p; p++) if (*p == '.') *p = '_';
    return r;
}

static const char *ident(const char *s) {
    static const char *const kw[] = { "auto", "break", "case", "char", "const", "continue",
        "default", "do", "double", "else", "enum", "extern", "float", "for", "goto", "if",
        "inline", "int", "long", "register", "restrict", "return", "short", "signed", "sizeof",
        "static", "struct", "switch", "typedef", "union", "unsigned", "void", "volatile",
        "while", "asm", "typeof", "main" };
    for (size_t i = 0; i < sizeof kw / sizeof *kw; i++)
        if (!strcmp(s, kw[i])) return fm("au_ckw_%s", s);
    return s;
}

/* ---- types ---- */

static int region_type(const Type *t) { return t->kind == TY_STATIC || t->univ == U_REGION; }

/* A string that identifies a type once regions are erased. */
static void type_key(Buf *b, const Type *t) {
    if (region_type(t)) { put(b, "R"); return; }
    put(b, "%d", (int)t->kind);
    if (t->kind == TY_NAMED) put(b, ":%s.%s", t->mod->name, t->name);
    if (t->kind == TY_INT || t->kind == TY_FLOAT) put(b, ":%s", t->name);
    if (t->n) {
        put(b, "(");
        for (int i = 0; i < t->n; i++) { type_key(b, t->arg[i]); put(b, ","); }
        put(b, ")");
    }
}

/* Replace type variables by the arguments of the current instantiation. */
static Type *mono(const Gen *g, const Node *at, Type *t) {
    if (!t) unsupported(g, at, "an expression whose type was not worked out");
    if (region_type(t)) return t;
    if (t->kind == TY_VAR) {
        for (int i = g->env->n - 1; i >= 0; i--)
            if (!strcmp(g->env->v[i].name, t->name)) return g->env->v[i].type;
        unsupported(g, at, "an unbound type variable");
    }
    if (!t->n) return t;
    Type *r = xrealloc(NULL, sizeof *r);
    *r = *t;
    r->arg = xrealloc(NULL, t->n * sizeof *r->arg);
    for (int i = 0; i < t->n; i++) r->arg[i] = mono(g, at, t->arg[i]);
    return r;
}

static Named *named_type(Type *t) {
    Buf k = { 0 };
    type_key(&k, t);
    for (Named *x = nameds; x; x = x->next)
        if (!strcmp(x->key, k.p)) return x;
    Named *x = xrealloc(NULL, sizeof *x);
    *x = (Named){ k.p, fm("au_t_%s__%s_%d", flat(t->mod->name), t->name, ++counter), t, 0, NULL };
    if (last_named) last_named->next = x; else nameds = x;
    last_named = x;
    put(&typedefs, "typedef struct %s %s;\n", x->name, x->name);
    return x;
}

/* The C spelling of a type that has no type variables left. */
static const char *ctype(Type *t) {
    if (region_type(t)) return "au_region_t";
    switch (t->kind) {
    case TY_UNIT: return "au_unit_t";
    case TY_BOOL: return "au_bool_t";
    case TY_INT:
        if (!strcmp(t->name, "Index")) return "au_index_t";
        if (!strcmp(t->name, "ByteSize")) return "size_t";
        return fm("au_%s%s_t", t->name[0] == 'N' ? "nat" : "int", t->name + 3);
    case TY_FLOAT: return !strcmp(t->name, "Float32") ? "float" : "double";
    case TY_NAMED: return named_type(t)->name;
    case TY_READ_REF: case TY_WRITE_REF: case TY_ADDRESS: case TY_POINTER:
        return fm("%s*", ctype(t->arg[0]));
    case TY_SPAN: case TY_SPAN_MUT: return "au_span_t";
    case TY_FNPTR: return "au_fnptr_t";
    default: return "au_region_t";
    }
}

static const char *type_of(Gen *g, const Node *at, Type *t) { return ctype(mono(g, at, t)); }

/* The environment binding a declaration's parameters to a type's arguments. */
static void type_env(Env *env, const Node *typarams, const Type *t) {
    env->n = 0;
    for (int i = 0; typarams && i < typarams->n && i < t->n && i < MAXBIND; i++)
        env->v[env->n++] = (Arg){ typarams->kid[i]->text, t->arg[i] };
}

static void struct_fields(Buf *b, Gen *g, const Sig *sig, const char *indent) {
    for (int i = 0; i < sig->n; i++) {
        Type *ft = mono(g, NULL, sig->v[i].type);
        if (ft->kind == TY_NAMED && !region_type(ft)) define(named_type(ft));
        put(b, "%s%s %s;\n", indent, ctype(ft), ident(sig->v[i].name));
    }
    if (!sig->n) put(b, "%sau_unit_t au_empty;\n", indent);
}

static void define(Named *x) {
    if (x->state == 2) return;
    Type *t = x->type;
    if (x->state == 1) die(t->mod->body_file, 0, "Type `%s` contains itself.", t->name);
    x->state = 1;
    const Sym *s = find_sym(t->mod, t->name);
    if (!s || !s->sig) die(t->mod->body_file, 0, "No definition of type `%s`.", t->name);
    const Node *d = s->node;
    Env env;
    type_env(&env, d->kid[0], t);
    Gen g = { t->mod, t->mod->body_file, &env, NULL, 0 };
    Buf b = { 0 };
    if (!strcmp(s->kind, "record")) {
        put(&b, "struct %s {\n", x->name);
        struct_fields(&b, &g, s->sig, "    ");
        put(&b, "};\n");
    } else {
        put(&b, "enum %s_tag {", x->name);
        for (int i = 0; i < d->n; i++)
            if (is(d->kid[i], "variant")) put(&b, " %s_tag_%s,", x->name, d->kid[i]->text);
        put(&b, " };\nstruct %s {\n    enum %s_tag tag;\n    union {\n", x->name, x->name);
        for (int i = 0; i < d->n; i++) {
            if (!is(d->kid[i], "variant")) continue;
            const Sym *v = find_sym(t->mod, d->kid[i]->text);
            if (!v || !v->sig) die(t->mod->body_file, 0, "No definition of a case of `%s`.", t->name);
            put(&b, "        struct {\n");
            struct_fields(&b, &g, v->sig, "            ");
            put(&b, "        } %s;\n", ident(d->kid[i]->text));
        }
        put(&b, "    } data;\n};\n");
    }
    put(&structs, "%s", b.p);
    x->state = 2;
}

/* ---- functions ---- */

static const Node *child(const Node *n, const char *kind) {
    for (int i = 0; i < n->n; i++)
        if (is(n->kid[i], kind)) return n->kid[i];
    return NULL;
}

static const Node *pragma(const Node *decl, const char *name) {
    const Node *p = child(decl, "pragmas");
    for (int i = 0; p && i < p->n; i++)
        if (!strcmp(p->kid[i]->text, name)) return p->kid[i];
    return NULL;
}

/* The parser leaves the External_Name string as the pragma's only child. */
static const char *external_name(const Node *p) { return p->kid[0]->text; }

/* Find or queue one instantiation of a function or method. */
static const char *instantiate(Module *m, const Node *decl, const Sig *sig, const Env *env) {
    Buf k = { 0 };
    put(&k, "%p", (const void *)decl);
    for (int i = 0; i < env->n; i++) { put(&k, "|"); type_key(&k, env->v[i].type); }
    for (Fn *f = fns; f; f = f->next)
        if (!strcmp(f->key, k.p)) return f->name;
    Fn *f = xrealloc(NULL, sizeof *f);
    int plain = !env->n && is(decl, "function");
    *f = (Fn){ k.p, NULL, m, decl, sig, *env, NULL };
    f->name = plain ? fm("au_f_%s__%s", flat(m->name), decl->text)
                    : fm("au_f_%s__%s_%d", flat(m->name), decl->text, ++counter);
    if (last_fn) last_fn->next = f; else fns = f;
    last_fn = f;
    return f->name;
}

static void add_arg(Env *env, const char *name, Type *t) {
    if (env->n < 2 * MAXBIND) env->v[env->n++] = (Arg){ name, t };
}

static int is_region_param(const Node *tp) { return !strcmp(tp->kid[0]->text, "Region"); }

/* Bind the type variables of an instance's argument against a concrete type. */
static void unify(Env *env, const Type *pattern, Type *t) {
    if (region_type(pattern)) return;
    if (pattern->kind == TY_VAR) { add_arg(env, pattern->name, t); return; }
    for (int i = 0; i < pattern->n && i < t->n; i++) unify(env, pattern->arg[i], t->arg[i]);
}

/* The instantiation implementing a method call. */
static const char *method(Gen *g, const Node *at, const Use *u) {
    if (!u->b.type[0]) unsupported(g, at, "a method call with an unknown instance");
    Type *t = mono(g, at, u->b.type[0]);
    for (Module *m = all_modules(); m; m = m->next)
        for (const Instance *in = m->instances; in; in = in->next) {
            const Type *a = in->arg;
            if (in->cls != u->cls || a->kind != t->kind) continue;
            if (t->kind == TY_NAMED && (a->mod != t->mod || strcmp(a->name, t->name))) continue;
            if ((t->kind == TY_INT || t->kind == TY_FLOAT) && strcmp(a->name, t->name)) continue;
            int index = 0, k = 0;
            while (index < in->n && strcmp(in->method_name[index], u->sym->name)) index++;
            if (index == in->n) unsupported(g, at, "a method missing from its instance");
            const Node *meth = NULL;
            for (int i = 0; i < in->decl->n && !meth; i++)
                if (is(in->decl->kid[i], "method") && k++ == index) meth = in->decl->kid[i];
            Env env;
            env.n = 0;
            unify(&env, a, t);
            for (int i = 0; i < meth->kid[0]->n; i++) {
                const Node *tp = meth->kid[0]->kid[i];
                if (is_region_param(tp)) continue;
                if (1 + i >= u->b.n || !u->b.type[1 + i])
                    unsupported(g, at, "a method with an unknown type argument");
                add_arg(&env, tp->text, mono(g, at, u->b.type[1 + i]));
            }
            return instantiate(m, meth, in->method[index], &env);
        }
    unsupported(g, at, "a method without a matching instance");
    return NULL;
}

static const char *function(Gen *g, const Node *at, const Use *u) {
    if (u->cls) return method(g, at, u);
    Env env;
    env.n = 0;
    for (int i = 0; i < u->b.n; i++) {
        if (is_region_param(u->b.param[i])) continue;
        if (!u->b.type[i]) unsupported(g, at, "a generic call with an unknown type argument");
        add_arg(&env, u->b.param[i]->text, mono(g, at, u->b.type[i]));
    }
    return instantiate(u->owner, u->sym->node, u->sym->sig, &env);
}

static const char *constant(Gen *g, const Node *at, const Use *u) {
    for (Const *c = consts; c; c = c->next)
        if (c->sym == u->sym) return c->name;
    Const *c = xrealloc(NULL, sizeof *c);
    *c = (Const){ u->sym, fm("au_c_%s__%s", flat(u->owner->name), u->sym->name), consts };
    consts = c;
    const Node *d = u->sym->node;
    if (child(d, "pragmas") || d->n < 2) unsupported(g, at, "this constant");
    static const Env none;
    Buf unused = { 0 };
    Gen in = { u->owner, u->owner->body_file, &none, &unused, 0 };
    Type *t = mono(&in, d, u->sym->sig->ret);
    put(&globals, "static %s %s;\n", ctype(t), c->name);
    /* constants it depends on are initialised first */
    char *value = expr(&in, d->kid[1]);
    put(&inits, "    %s = %s;\n", c->name, value);
    return c->name;
}

/* ---- expressions ---- */

/* Decode the escapes of a string literal, as Escape.ml does. */
static char *unescape(const Gen *g, const Node *n, size_t *len) {
    const char *s = n->text;
    char *r = xrealloc(NULL, strlen(s) + 1);
    size_t k = 0;
    while (*s) {
        if (*s != '\\') { r[k++] = *s++; continue; }
        char c = s[1];
        if (!c) { r[k++] = '\\'; break; }
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t') { /* whitespace gap */
            s++;
            while (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t') s++;
            if (*s != '\\') unsupported(g, n, "a string with a bad whitespace escape");
            s++;
            continue;
        }
        if (c == 'n') r[k++] = '\n';
        else if (c == 'r') r[k++] = '\r';
        else if (c == 't') r[k++] = '\t';
        else if (c == '\'' || c == '"' || c == '\\') r[k++] = c;
        else { r[k++] = '\\'; s++; continue; }
        s += 2;
    }
    r[k] = 0;
    *len = k;
    return r;
}

static char *string_literal(const char *s, size_t len) {
    Buf b = { 0 };
    put(&b, "\"");
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\' || c == '?') put(&b, "\\%c", c);
        else if (c >= 32 && c < 127) put(&b, "%c", c);
        else put(&b, "\\%03o", c);
    }
    put(&b, "\"");
    return b.p;
}

static char *integer(const char *t) {
    int neg = *t == '-';
    const char *digits = t + (*t == '-' || *t == '+');
    while (*digits == '0' && digits[1]) digits++; /* not octal */
    unsigned long long v = strtoull(digits, NULL, 10);
    if (neg && v > 9223372036854775807ULL) return fm("(-9223372036854775807LL - 1)");
    if (v > 9223372036854775807ULL) return fm("%sULL", digits);
    if (neg) return fm("(-%s%s)", digits, v > 2147483647ULL ? "LL" : "");
    return fm("%s%s", digits, v > 2147483647ULL ? "LL" : "");
}

/* The arguments of a call, in the order of the parameters. */
static const Node *argument(const Node *call, const Sig *sig, int i) {
    if (!call->n || !is(call->kid[0], "named")) return call->kid[i];
    for (int k = 0; k < call->n; k++)
        if (!strcmp(call->kid[k]->text, sig->v[i].name)) return call->kid[k]->kid[0];
    return call->kid[i];
}

static char *call(Gen *g, const Node *n) {
    Buf b = { 0 };
    if (n->base) { /* through a function pointer held in a variable */
        Type *f = mono(g, n, n->base);
        put(&b, "((%s(*)(", ctype(f->arg[f->n - 1]));
        for (int i = 0; i < f->n - 1; i++) put(&b, "%s%s", i ? ", " : "", ctype(f->arg[i]));
        put(&b, "%s))%s)(", f->n > 1 ? "" : "void", ident(n->text));
        for (int i = 0; i < n->n; i++) {
            const Node *a = is(n->kid[i], "named") ? n->kid[i]->kid[0] : n->kid[i];
            put(&b, "%s%s", i ? ", " : "", expr(g, a));
        }
        put(&b, ")");
        return b.p;
    }
    const Use *u = n->use;
    if (!u || !u->sym->sig) unsupported(g, n, "this call");
    const Sig *sig = u->sym->sig;
    if (!strcmp(u->sym->kind, "record")) {
        const char *t = type_of(g, n, n->ty);
        put(&b, "((%s){ ", t);
        for (int i = 0; i < sig->n; i++)
            put(&b, ".%s = %s, ", ident(sig->v[i].name), expr(g, argument(n, sig, i)));
        put(&b, "%s})", sig->n ? "" : "0 ");
    } else if (!strcmp(u->sym->kind, "variant")) {
        const char *t = type_of(g, n, n->ty);
        put(&b, "((%s){ .tag = %s_tag_%s", t, t, u->sym->name);
        if (sig->n) {
            put(&b, ", .data = { .%s = { ", ident(u->sym->name));
            for (int i = 0; i < sig->n; i++)
                put(&b, ".%s = %s, ", ident(sig->v[i].name), expr(g, argument(n, sig, i)));
            put(&b, "} }");
        }
        put(&b, " })");
    } else {
        put(&b, "%s(", function(g, n, u));
        for (int i = 0; i < n->n; i++)
            put(&b, "%s%s", i ? ", " : "", expr(g, argument(n, sig, i)));
        put(&b, ")");
    }
    return b.p;
}

/* `$1` .. `$n` in the template are replaced by the arguments. */
static char *embed(Gen *g, const Node *n) {
    /* As in Lexer.mll, only \" is decoded; C sees the other escapes as written. */
    char *t = xrealloc(NULL, strlen(n->text) + 1);
    size_t len = 0;
    for (const char *p = n->text; *p; p++) {
        if (p[0] == '\\' && p[1] == '"') continue;
        t[len++] = *p;
    }
    t[len] = 0;
    char **arg = xrealloc(NULL, n->n * sizeof *arg);
    for (int i = 1; i < n->n; i++) arg[i] = expr(g, n->kid[i]);
    Buf b = { 0 };
    put(&b, "%s", "");
    for (size_t i = 0; i < len; i++) {
        if (t[i] == '$' && t[i + 1] >= '1' && t[i + 1] <= '9') {
            size_t j = i + 1;
            long k = 0;
            while (t[j] >= '0' && t[j] <= '9' && k < 100000) k = k * 10 + (t[j++] - '0');
            if (k < n->n) { put(&b, "%s", arg[k]); i = j - 1; continue; }
        }
        put(&b, "%c", t[i]);
    }
    return b.p;
}

/* head.a->b[i] as a C lvalue. */
static char *lvalue(Gen *g, const Node *n, int ref_path) {
    if (!n->base) unsupported(g, n, "a path whose type was not worked out");
    Type *t = mono(g, n, n->base);
    const char *cur = !n->use ? ident(n->text) : constant(g, n, n->use);
    if (ref_path && (t->kind == TY_READ_REF || t->kind == TY_WRITE_REF)) {
        cur = fm("(*%s)", cur);
        t = t->arg[0];
    }
    for (int i = 0; i < n->n; i++) {
        const Node *e = n->kid[i];
        Type *next = mono(g, e, e->ty);
        if (is(e, "index"))
            cur = fm("(*(%s*)au_array_index(&(%s), %s, sizeof(%s)))", ctype(next), cur,
                     expr(g, e->kid[0]), ctype(next));
        else if (is(e, "ptr-slot") && !ref_path)
            cur = fm("(%s)->%s", cur, ident(e->text));
        else
            cur = fm("%s.%s", cur, ident(e->text));
        t = next;
    }
    return (char *)cur;
}

static const char *operator(const char *op) {
    return !strcmp(op, "=") ? "==" : !strcmp(op, "/=") ? "!=" : op;
}

static char *expr(Gen *g, const Node *n) {
    if (n->fold) return integer(n->fold);
    if (is(n, "nil")) return "0";
    if (is(n, "bool")) return !strcmp(n->text, "true") ? "1" : "0";
    if (is(n, "int")) return integer(n->text);
    if (is(n, "float")) return (char *)n->text;
    if (is(n, "string")) {
        size_t len;
        const char *s = unescape(g, n, &len);
        return fm("au_make_span_from_string(%s, %zu)", string_literal(s, len), len);
    }
    if (is(n, "var")) {
        if (!n->use) return (char *)ident(n->text);
        if (!strcmp(n->use->sym->kind, "constant")) return (char *)constant(g, n, n->use);
        if (!strcmp(n->use->sym->kind, "function")) {
            return fm("((au_fnptr_t) %s)", function(g, n, n->use));
        }
        unsupported(g, n, "this name");
    }
    if (is(n, "call")) return call(g, n);
    if (is(n, "arith")) { /* a method of TrappingArithmetic */
        Module *p = find_module("Austral.Pervasive");
        const char *name = n->text[0] == '+' ? "trappingAdd" : n->text[0] == '-' ? "trappingSubtract"
                         : n->text[0] == '*' ? "trappingMultiply" : "trappingDivide";
        Use u;
        memset(&u, 0, sizeof u);
        u.sym = p ? find_sym(p, name) : NULL;
        u.cls = p ? find_sym(p, "TrappingArithmetic") : NULL;
        if (!u.sym || !u.cls) unsupported(g, n, "arithmetic");
        u.b.n = 1;
        u.b.type[0] = n->ty;
        const char *f = method(g, n, &u);
        char *a = expr(g, n->kid[0]);
        return fm("%s(%s, %s)", f, a, expr(g, n->kid[1]));
    }
    if (is(n, "compare")) {
        char *a = expr(g, n->kid[0]);
        return fm("(%s %s %s)", a, operator(n->text), expr(g, n->kid[1]));
    }
    if (is(n, "and") || is(n, "or")) {
        char *a = expr(g, n->kid[0]);
        return fm("(%s %s %s)", a, is(n, "and") ? "&&" : "||", expr(g, n->kid[1]));
    }
    if (is(n, "not")) return fm("(!%s)", expr(g, n->kid[0]));
    if (is(n, "if-expr")) {
        char *k = expr(g, n->kid[0]), *a = expr(g, n->kid[1]);
        return fm("(%s ? %s : %s)", k, a, expr(g, n->kid[2]));
    }
    if (is(n, "cast")) {
        const char *to = type_of(g, n, n->ty);
        char *v = expr(g, n->kid[0]);
        if (!strcmp(to, "au_span_t")) return v; /* Span![..] to Span[..] */
        if (to[strlen(to) - 1] != '*' && mono(g, n, n->ty)->kind == TY_NAMED) return v;
        return fm("((%s) %s)", to, v);
    }
    if (is(n, "sizeof")) return fm("sizeof(%s)", type_of(g, n, n->base));
    if (is(n, "embed")) return embed(g, n);
    if (is(n, "borrow-read") || is(n, "borrow-write")) return fm("(&%s)", ident(n->text));
    if (is(n, "reborrow")) return (char *)ident(n->text);
    if (is(n, "path")) return lvalue(g, n, 0);
    if (is(n, "ref-path")) return fm("(&%s)", lvalue(g, n, 1));
    if (is(n, "deref")) return fm("(*%s)", expr(g, n->kid[0]));
    unsupported(g, n, n->kind);
    return NULL;
}

/* ---- statements ---- */

static void statement(Gen *g, const Node *n) {
    Buf *o = g->out;
    if (is(n, "let") || is(n, "var-decl")) {
        const char *t = type_of(g, n, n->ty);
        put(o, "%s %s = %s;\n", t, ident(n->text), expr(g, n->kid[1]));
    } else if (is(n, "destructure")) {
        const char *t = type_of(g, n, n->ty);
        int tmp = ++g->tmp;
        put(o, "%s au_tmp%d = %s;\n", t, tmp, expr(g, n->kid[n->n - 1]));
        for (int i = 0; i < n->n - 1; i++) {
            const Node *b = n->kid[i];
            put(o, "%s %s = au_tmp%d.%s;\n", type_of(g, b, b->ty),
                ident(b->n == 2 ? b->kid[0]->text : b->text), tmp, ident(b->text));
        }
    } else if (is(n, "assign")) {
        const Node *lhs = n->kid[0];
        if (is(lhs, "var")) {
            put(o, "%s = %s;\n", ident(lhs->text), expr(g, n->kid[1]));
        } else { /* the value is evaluated before the place */
            Type *t = mono(g, n, lhs->n ? lhs->kid[lhs->n - 1]->ty : lhs->base);
            int tmp = ++g->tmp;
            put(o, "{ %s au_tmp%d = %s;\n", ctype(t), tmp, expr(g, n->kid[1]));
            put(o, "%s = au_tmp%d; }\n", lvalue(g, lhs, 0), tmp);
        }
    } else if (is(n, "discard")) {
        put(o, "%s;\n", expr(g, n->kid[0]));
    } else if (is(n, "return")) {
        put(o, "return %s;\n", expr(g, n->kid[0]));
    } else if (is(n, "if")) {
        put(o, "if (%s) {\n", expr(g, n->kid[0]));
        block(g, n->kid[1]);
        if (is(n->kid[2], "block")) {
            put(o, "} else {\n");
            block(g, n->kid[2]);
        } else if (is(n->kid[2], "if")) {
            put(o, "} else {\n");
            statement(g, n->kid[2]);
        }
        put(o, "}\n");
    } else if (is(n, "while")) {
        put(o, "while (%s) {\n", expr(g, n->kid[0]));
        block(g, n->kid[1]);
        if (n->jumps & 2) put(o, "au_continue%d:;\n", n->label);
        put(o, "}\n");
        if (n->jumps & 1) put(o, "au_break%d:;\n", n->label);
    } else if (is(n, "for")) { /* bounds are evaluated once, inclusive */
        int tmp = ++g->tmp;
        const char *i = ident(n->text);
        put(o, "{ au_index_t au_from%d = %s;\n", tmp, expr(g, n->kid[0]));
        put(o, "au_index_t au_to%d = %s;\n", tmp, expr(g, n->kid[1]));
        put(o, "for (au_index_t %s = au_from%d; %s <= au_to%d; %s++) {\n", i, tmp, i, tmp, i);
        block(g, n->kid[2]);
        if (n->jumps & 2) put(o, "au_continue%d:;\n", n->label);
        put(o, "}\n");
        if (n->jumps & 1) put(o, "au_break%d:;\n", n->label);
        put(o, "}\n");
    } else if (is(n, "case")) {
        Type *t = mono(g, n, n->ty);
        int ref = t->kind == TY_READ_REF || t->kind == TY_WRITE_REF;
        const char *un = ctype(ref ? t->arg[0] : t);
        const char *acc = ref ? "->" : ".";
        int tmp = ++g->tmp;
        put(o, "{ %s au_tmp%d = %s;\n", ctype(t), tmp, expr(g, n->kid[0]));
        put(o, "switch (au_tmp%d%stag) {\n", tmp, acc);
        for (int i = 1; i < n->n; i++) {
            const Node *w = n->kid[i];
            put(o, "case %s_tag_%s: {\n", un, w->text);
            for (int j = 0; j < w->n - 1; j++) {
                const Node *b = w->kid[j];
                put(o, "%s %s = %sau_tmp%d%sdata.%s.%s;\n", type_of(g, b, b->ty),
                    ident(b->n == 2 ? b->kid[0]->text : b->text), ref ? "&" : "", tmp, acc,
                    ident(w->text), ident(b->text));
            }
            block(g, w->kid[w->n - 1]);
            put(o, "} break;\n");
        }
        put(o, "} }\n");
    } else if (is(n, "borrow")) {
        /* kids: type, region, mode, original, block */
        const char *t = type_of(g, n, n->ty);
        int again = !strcmp(n->kid[2]->text, "&~");
        put(o, "{ %s %s = %s%s;\n", t, ident(n->text), again ? "" : "&", ident(n->kid[3]->text));
        block(g, n->kid[4]);
        put(o, "}\n");
    } else if (is(n, "break") || is(n, "continue")) {
        /* `goto`, because C's `break` would only leave a `switch` */
        put(o, "goto au_%s%d;\n", n->kind, n->target->label);
    } else if (!is(n, "skip")) {
        unsupported(g, n, n->kind);
    }
}

static void block(Gen *g, const Node *n) {
    put(g->out, "{\n");
    for (int i = 0; i < n->n; i++) statement(g, n->kid[i]);
    put(g->out, "}\n");
}

/* ---- one function ---- */

static void emit_function(Fn *f) {
    Buf head = { 0 }, params = { 0 }, args = { 0 }, decls = { 0 };
    Gen g = { f->m, f->m->body_file, &f->env, &bodies, 0 };
    const char *ret = type_of(&g, f->decl, f->sig->ret);
    put(&head, "%s %s(", ret, f->name);
    int i = 0;
    for (int k = 0; k < f->decl->n; k++) {
        if (!is(f->decl->kid[k], "param") || i >= f->sig->n) continue;
        const char *t = type_of(&g, f->decl, f->sig->v[i].type);
        const char *name = ident(f->decl->kid[k]->text);
        put(&params, "%s%s %s", i ? ", " : "", t, name);
        put(&args, "%s%s", i ? ", " : "", name);
        put(&decls, "%s%s", i ? ", " : "", t);
        i++;
    }
    put(&head, "%s)", i ? text(&params) : "void");
    if (!i) put(&decls, "void");
    put(&protos, "static %s;\n", head.p);
    const Node *foreign = pragma(f->decl, "Foreign_Import");
    const Node *export = pragma(f->decl, "Foreign_Export");
    if (foreign) {
        const char *ext = external_name(foreign);
        if (!strncmp(ext, "au_os_", 6) && strncmp(ext, "au_os_thread_", 13)) needs_os_helpers = 1;
        if (!strncmp(ext, "au_os_serial_", 13)) needs_serial_helpers = 1;
        if (!strncmp(ext, "au_os_gtk_", 10)) needs_gtk_helpers = 1;
        if (!strncmp(ext, "pthread_", 8)) needs_threads = 1;
        int thread_helper = !strncmp(ext, "au_os_thread_", 13);
        if (thread_helper) needs_threads = needs_thread_helpers = 1;
        /* C sees a span as a pointer to its first element, not as au_span_t. */
        Buf cdecls = {0}, cargs = {0};
        int j = 0;
        for (int k = 0; k < f->decl->n; k++) {
            if (!is(f->decl->kid[k], "param") || j >= f->sig->n) continue;
            Type *t = mono(&g, f->decl, f->sig->v[j].type);
            const char *name = ident(f->decl->kid[k]->text);
            const char *sep = j++ ? ", " : "";
            if (t->kind == TY_SPAN || t->kind == TY_SPAN_MUT) {
                put(&cdecls, "%s%s *", sep, ctype(t->arg[0]));
                put(&cargs, "%s%s.data", sep, name);
            } else {
                put(&cdecls, "%s%s", sep, ctype(t));
                put(&cargs, "%s%s", sep, name);
            }
        }
        /* The thread helpers take any pointer as void *, and are already
         * declared, so they get no prototype made from the Austral types. */
        if (thread_helper)
            put(&bodies, "static %s {\n    return %s(%s);\n}\n\n", head.p, ext, text(&cargs));
        else
            put(&bodies, "static %s {\n    extern %s %s(%s);\n    return %s(%s);\n}\n\n",
                head.p, ret, ext, j ? cdecls.p : "void", ext, text(&cargs));
        return;
    }
    const Node *body = child(f->decl, "block");
    if (!body) unsupported(&g, f->decl, "a function without a body");
    put(&bodies, "static %s ", head.p);
    block(&g, body);
    put(&bodies, "\n");
    if (export)
        put(&exports, "%s %s(%s) {\n    return %s(%s);\n}\n", ret,
            external_name(export), i ? text(&params) : "void", f->name, text(&args));
}

/* ---- the program ---- */

/* The C main(), as far as running the entry point. generate() ends it once it
 * is known whether the program uses threads; entry_status is its exit status. */
static const char *entry_status;

static const char *entry_main(const char *module, const char *name) {
    Module *m = find_module(module);
    if (!m) die(module, 0, "Entrypoint module not found.");
    Sym *s = find_sym(m, name);
    if (!s || strcmp(s->kind, "function") || !s->sig)
        die(m->body_file, 0, "Entrypoint function `%s` not found.", name);
    if (!s->exported) die(m->body_file, 0, "The entrypoint function `%s` is not public.", name);
    if (s->node->kid[0]->n) die(m->body_file, 0, "The entrypoint function cannot be generic.");
    const Type *ret = s->sig->ret;
    Module *p = find_module("Austral.Pervasive");
    if (ret->kind != TY_NAMED || ret->mod != p || strcmp(ret->name, "ExitCode"))
        die(m->body_file, 0, "The entrypoint function must return ExitCode.");
    if (s->sig->n > 1 || (s->sig->n == 1 && (s->sig->v[0].type->kind != TY_NAMED ||
        s->sig->v[0].type->mod != p || strcmp(s->sig->v[0].type->name, "RootCapability"))))
        die(m->body_file, 0, "The entrypoint function takes nothing or a RootCapability.");
    static const Env none;
    const char *f = instantiate(m, s->node, s->sig, &none);
    const char *code = ctype(s->sig->ret);
    const char *arg = s->sig->n ? fm("(%s){ .value = 0 }", ctype(s->sig->v[0].type)) : "";
    entry_status = fm("result.tag == %s_tag_ExitSuccess ? 0 : 1", code);
    return fm("int main(int argc, char** argv) {\n"
              "    au_store_cli_args(argc, argv);\n"
              "    au_init_constants();\n"
              "    %s result = %s(%s);\n", code, f, arg);
}

void generate(FILE *out, const char *entry_module, const char *entry_name, int user_modules) {
    const char *main_text = entry_module ? entry_main(entry_module, entry_name) : NULL;
    /* foreign exports are roots too; the built-ins have none */
    int skip = user_modules;
    for (Module *m = all_modules(); m; m = m->next) {
        if (skip-- > 0) continue;
        for (int i = 0; i < m->nsym; i++) {
            Sym *s = &m->sym[i];
            static const Env none;
            if (!strcmp(s->kind, "function") && s->sig && pragma(s->node, "Foreign_Export"))
                instantiate(m, s->node, s->sig, &none);
        }
    }
    /* both lists grow while they are walked */
    for (Fn *f = fns; f; f = f->next) emit_function(f);
    for (Named *t = nameds; t; t = t->next) define(t);
    if (needs_os_helpers) fputs(os_helpers, out);
    if (needs_serial_helpers) fputs(os_serial_helpers, out);
    if (needs_gtk_helpers) fputs(os_gtk_helpers, out);
    if (needs_thread_helpers) fputs(os_thread_helpers, out);
    fputs("#ifdef __dietlibc__\n#define _Exit _exit /* dietlibc has only _exit */\n#endif\n", out);
    fputs((const char *)prelude_c, out);
    fprintf(out, "\n/* --- types --- */\n%s%s", text(&typedefs), text(&structs));
    fprintf(out, "\n/* --- declarations --- */\n%s%s", text(&globals), text(&protos));
    fprintf(out, "static void au_init_constants(void) {\n%s}\n\n", text(&inits));
    fprintf(out, "/* --- functions --- */\n%s%s", text(&bodies), text(&exports));
    if (main_text) {
        fputs(main_text, out);
        if (needs_threads) /* dietlibc: exit() crashes once a thread has run */
            fprintf(out, "#ifdef __dietlibc__\n"
                         "    {\n"
                         "        extern int fflush(void *stream);\n"
                         "        extern void _exit(int status);\n"
                         "        fflush(0);\n"
                         "        _exit(%s);\n"
                         "    }\n"
                         "#endif\n", entry_status);
        fprintf(out, "    return %s;\n}\n", entry_status);
    }
}
