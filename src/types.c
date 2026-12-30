/* Resolves the type names in declarations and checks arity, universes and
 * typeclass instances. Follows TypeParser.ml, TypeClasses.ml and parts of
 * ExtractionPass.ml.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <stdio.h>
#include <string.h>
#include "type.h"

typedef struct {
    Module *m;
    const Imports *im;  /* imports of the file being checked */
    const Imports *also; /* interface imports, for matched instances */
    const char *file;
    const Node *tp[2];  /* type parameter lists in scope */
} Scope;

static const char *const uname[] = { "Free", "Linear", "Type", "Region" };

static Univ univ_of(const Node *u) {
    for (int i = 0; i < 4; i++)
        if (!strcmp(u->text, uname[i])) return (Univ)i;
    return U_FREE;
}

static int compatible(Univ param, Univ arg) {
    return param == U_TYPE ? arg != U_REGION : param == arg;
}

static const Node *typaram(const Scope *s, const char *name) {
    for (int k = 0; k < 2; k++)
        for (int i = s->tp[k] ? s->tp[k]->n - 1 : -1; i >= 0; i--) /* innermost first */
            if (!strcmp(s->tp[k]->kid[i]->text, name)) return s->tp[k]->kid[i];
    return NULL;
}

/* Find a module-level name: local declarations first, then imports. */
static Sym *lookup(const Scope *s, const char *name, Module **from) {
    Sym *sym = find_sym(s->m, name);
    if (sym) { *from = s->m; return sym; }
    for (int i = 0; i < s->im->n; i++)
        if (!strcmp(s->im->v[i].local, name)) { *from = s->im->v[i].from; return s->im->v[i].sym; }
    for (int i = 0; s->also && i < s->also->n; i++)
        if (!strcmp(s->also->v[i].local, name)) {
            *from = s->also->v[i].from;
            return s->also->v[i].sym;
        }
    return NULL;
}

static Type *new_type(TypeKind kind, Univ univ, const char *name, int n) {
    Type *t = xrealloc(NULL, sizeof *t);
    *t = (Type){ kind, univ, name, NULL, n, NULL };
    if (n) t->arg = xrealloc(NULL, n * sizeof *t->arg);
    return t;
}

static Type *primitive(const char *name) {
    static const struct { const char *name; TypeKind kind; } prims[] = {
        {"Unit",TY_UNIT}, {"Bool",TY_BOOL}, {"Nat8",TY_INT}, {"Int8",TY_INT}, {"Nat16",TY_INT},
        {"Int16",TY_INT}, {"Nat32",TY_INT}, {"Int32",TY_INT}, {"Nat64",TY_INT},
        {"Int64",TY_INT}, {"Index",TY_INT}, {"ByteSize",TY_INT}, {"Float32",TY_FLOAT},
        {"Float64",TY_FLOAT} };
    for (size_t i = 0; i < sizeof prims / sizeof *prims; i++)
        if (!strcmp(name, prims[i].name)) return new_type(prims[i].kind, U_FREE, prims[i].name, 0);
    return NULL;
}

static Type *type_of(const Scope *s, const Node *n) {
    Type *t;
    if (!is(n, "type")) { /* references and spans */
        TypeKind k = is(n, "read-ref") ? TY_READ_REF : is(n, "write-ref") ? TY_WRITE_REF :
                     is(n, "span") ? TY_SPAN : TY_SPAN_MUT;
        t = new_type(k, k == TY_WRITE_REF || k == TY_SPAN_MUT ? U_LINEAR : U_FREE, NULL, 2);
        for (int i = 0; i < 2; i++) t->arg[i] = type_of(s, n->kid[i]);
        return t;
    }
    Type **args = xrealloc(NULL, (n->n + 1) * sizeof *args);
    for (int i = 0; i < n->n; i++) args[i] = type_of(s, n->kid[i]);
    if ((t = primitive(n->text))) return t;
    if (!strcmp(n->text, "Static")) return new_type(TY_STATIC, U_REGION, "Static", 0);
    if (!strcmp(n->text, "Fn")) {
        if (!n->n) die(s->file, n->line, "A function pointer type needs a return type.");
        t = new_type(TY_FNPTR, U_FREE, NULL, n->n);
        memcpy(t->arg, args, n->n * sizeof *args);
        return t;
    }
    const Node *tp = typaram(s, n->text);
    /* a borrow region carries a unique name in `fold` */
    if (tp) return new_type(TY_VAR, univ_of(tp->kid[0]), tp->fold ? tp->fold : tp->text, 0);

    Module *from = s->m;
    Sym *sym = lookup(s, n->text, &from);
    /* Address and Pointer are built in, declared by Austral.Memory. */
    const char *real = sym ? sym->name : n->text;
    if (!strcmp(from->name, "Austral.Memory") &&
        (!strcmp(real, "Pointer") || !strcmp(real, "Address"))) {
        if (n->n != 1) die(s->file, n->line, "`%s` takes exactly one type argument.", real);
        t = new_type(real[0] == 'P' ? TY_POINTER : TY_ADDRESS, U_FREE, NULL, 1);
        t->arg[0] = args[0];
        return t;
    }
    if (!sym || (strcmp(sym->kind, "record") && strcmp(sym->kind, "union") &&
                 strcmp(sym->kind, "opaque-type")))
        die(s->file, n->line, "No type named `%s`.", n->text);

    const Node *params = sym->node->kid[0];
    Univ declared = univ_of(sym->node->kid[1]);
    if (params->n != n->n)
        die(s->file, n->line, "Type `%s` expects %d type arguments, got %d.",
            n->text, params->n, n->n);
    int linear = 0, type = 0;
    for (int i = 0; i < n->n; i++) {
        Univ want = univ_of(params->kid[i]->kid[0]);
        if (!compatible(want, args[i]->univ))
            die(s->file, n->line, "Argument %d of `%s` must be in the %s universe, not %s.",
                i + 1, n->text, uname[want], uname[args[i]->univ]);
        linear |= args[i]->univ == U_LINEAR;
        type |= args[i]->univ == U_TYPE;
    }
    Univ u = declared != U_TYPE ? declared : linear ? U_LINEAR : type ? U_TYPE : U_FREE;
    t = new_type(TY_NAMED, u, sym->name, n->n);
    t->mod = from;
    if (n->n) memcpy(t->arg, args, n->n * sizeof *args);
    return t;
}

static Sig *new_sig(const Node *typarams) {
    Sig *g = xrealloc(NULL, sizeof *g);
    *g = (Sig){ typarams, NULL, 0, NULL };
    return g;
}

static void push(Sig *g, const char *name, Type *type) {
    g->v = xrealloc(g->v, (g->n + 1) * sizeof *g->v);
    g->v[g->n++] = (Field){ name, type };
}

static void keep(const Scope *s, const char *name, Sig *g) {
    Sym *sym = find_sym(s->m, name);
    if (sym) sym->sig = g;
}

static void distinct(const Scope *s, const Node *a, const Node *b) {
    for (int i = 0; a && i < a->n; i++) {
        for (int j = 0; j < i; j++)
            if (!strcmp(a->kid[i]->text, a->kid[j]->text))
                die(s->file, a->kid[i]->line, "Multiple type parameters named `%s`.", a->kid[i]->text);
        for (int j = 0; b && j < b->n; j++)
            if (!strcmp(a->kid[i]->text, b->kid[j]->text))
                die(s->file, a->kid[i]->line, "Multiple type parameters named `%s`.", a->kid[i]->text);
    }
}

/* Parameter and return types of a function or method. */
static Sig *signature(const Scope *s, const Node *f, const Node *typarams) {
    Sig *g = new_sig(typarams);
    for (int i = 1; i < f->n; i++) {
        const Node *k = f->kid[i];
        if (is(k, "param")) push(g, k->text, type_of(s, k->kid[0]));
        else if (!is(k, "block") && !is(k, "pragmas") && !is(k, "doc")) g->ret = type_of(s, k);
    }
    return g;
}

/* In a Free type, no field may be Linear or Type. */
static Sig *fields(const Scope *s, const Node *owner, const Node *holder, int is_free) {
    Sig *g = new_sig(owner->kid[0]);
    for (int i = 0; i < holder->n; i++) {
        const Node *f = holder->kid[i];
        if (!is(f, "field")) continue;
        Type *t = type_of(s, f->kid[0]);
        if (is_free && (t->univ == U_LINEAR || t->univ == U_TYPE))
            die(s->file, f->line, "`%s` is declared Free but field `%s` is %s.",
                owner->text, f->text, uname[t->univ]);
        push(g, f->text, t);
    }
    return g;
}

/* Does `have`, from an instance method, equal `want`, from the typeclass, once
 * the class parameter is replaced by the instance argument and the method's
 * type parameters are matched by position? */
static int fits_class(const Type *want, const Type *have, const char *param, const Type *arg,
                      const Node *mine, const Node *theirs) {
    if (want->kind == TY_VAR && !strcmp(want->name, param))
        return fits_class(arg, have, "", arg, NULL, NULL);
    if (want->kind != have->kind || want->n != have->n) return 0;
    if (want->kind == TY_VAR) {
        const char *name = want->name;
        for (int i = 0; mine && i < mine->n && i < theirs->n; i++)
            if (!strcmp(mine->kid[i]->text, name)) { name = theirs->kid[i]->text; break; }
        return !strcmp(name, have->name);
    }
    if (want->kind == TY_NAMED && want->mod != have->mod) return 0;
    if ((want->kind == TY_NAMED || want->kind == TY_INT || want->kind == TY_FLOAT) &&
        strcmp(want->name, have->name)) return 0;
    for (int i = 0; i < want->n; i++)
        if (!fits_class(want->arg[i], have->arg[i], param, arg, mine, theirs)) return 0;
    return 1;
}

static void same_as_class(const Scope *s, const Node *meth, const Sig *have, Module *class_mod,
                          const char *cls, const char *param, const Type *arg) {
    const Sym *m = find_sym(class_mod, meth->text);
    if (!m || !m->sig) return;
    const Sig *want = m->sig;
    const Node *mine = want->typarams, *theirs = have->typarams;
    int ok = want->n == have->n && (mine ? mine->n : 0) == (theirs ? theirs->n : 0);
    for (int i = 0; ok && mine && i < mine->n; i++)
        ok = !strcmp(mine->kid[i]->kid[0]->text, theirs->kid[i]->kid[0]->text);
    for (int i = 0; ok && i < want->n; i++)
        ok = fits_class(want->v[i].type, have->v[i].type, param, arg, mine, theirs);
    if (!ok || !fits_class(want->ret, have->ret, param, arg, mine, theirs))
        die(s->file, meth->line, "Method `%s` does not match its declaration in `%s`.",
            meth->text, cls);
}

static Sym *instance_class(const Scope *s, const Node *d, Module **from) {
    Sym *c = lookup(s, d->text, from);
    if (!c || strcmp(c->kind, "typeclass"))
        die(s->file, d->line, "`%s` is not a typeclass.", d->text);
    return c;
}

static void instance(Scope *s, const Node *d) {
    Module *class_mod = s->m;
    Sym *c = instance_class(s, d, &class_mod);
    const Node *param = c->node->kid[0];
    s->tp[0] = d->kid[0];
    distinct(s, d->kid[0], NULL);
    Type *arg = type_of(s, d->kid[1]);
    Univ want = univ_of(param->kid[0]);
    if (arg->univ == U_REGION) die(s->file, d->line, "Typeclass arguments cannot be regions.");
    if (!compatible(want, arg->univ))
        die(s->file, d->line, "Instance argument must be in the %s universe, not %s.",
            uname[want], uname[arg->univ]);
    if (typaram(s, param->text))
        die(s->file, d->line, "Instance type parameters cannot reuse the name `%s`.", param->text);
    if (class_mod != s->m && (arg->kind == TY_VAR || (arg->kind == TY_NAMED && arg->mod != s->m)))
        die(s->file, d->line, "Orphan rule broken: typeclass and type are both foreign.");
    Instance *in = xrealloc(NULL, sizeof *in);
    *in = (Instance){ class_mod, c, arg, d, NULL, NULL, 0, s->m->instances };
    in->method = xrealloc(NULL, (d->n + 1) * sizeof *in->method);
    in->method_name = xrealloc(NULL, (d->n + 1) * sizeof *in->method_name);
    /* The interface lists the instance without methods; keep the body's. */
    if (s->file == s->m->body_file) s->m->instances = in;
    for (int i = 2; i < d->n; i++) {
        const Node *meth = d->kid[i];
        if (!is(meth, "method")) continue;
        int found = 0;
        for (int j = 0; j < c->node->n; j++)
            found |= is(c->node->kid[j], "method") && !strcmp(c->node->kid[j]->text, meth->text);
        if (!found)
            die(s->file, meth->line, "Typeclass `%s` has no method `%s`.", d->text, meth->text);
        s->tp[1] = meth->kid[0];
        distinct(s, meth->kid[0], d->kid[0]);
        in->method_name[in->n] = meth->text;
        in->method[in->n] = signature(s, meth, meth->kid[0]);
        same_as_class(s, meth, in->method[in->n], class_mod, d->text, param->text, arg);
        in->n++;
    }
    /* the interface lists instances without their methods */
    for (int j = 0; s->file == s->m->body_file && j < c->node->n; j++) {
        if (!is(c->node->kid[j], "method")) continue;
        int found = 0;
        for (int k = 0; k < in->n; k++)
            found += !strcmp(in->method_name[k], c->node->kid[j]->text);
        if (found != 1)
            die(s->file, d->line, "Instance must define `%s` exactly once.", c->node->kid[j]->text);
    }
}

/* Like the original, a body instance that repeats one already matched to the
 * interface is ignored (Pervasive.aum has such a leftover Remainder(Nat8)). */
static int shadowed(const Module *m, int i) {
    const Node *a = m->body->kid[i];
    int listed = 0;
    for (int k = 0; m->iface && k < m->iface->n; k++) {
        const Node *d = m->iface->kid[k];
        listed |= is(d, "instance") && same_instance(d, a);
    }
    for (int j = 0; listed && j < i; j++)
        if (is(m->body->kid[j], "instance") && same_instance(m->body->kid[j], a)) return 1;
    return 0;
}

/* Two instances of one class overlap if their arguments have the same head. */
static void overlaps(const Scope *s, const Node *body) {
    for (int i = 0; i < body->n; i++) {
        const Node *a = body->kid[i];
        if (!is(a, "instance") || shadowed(s->m, i)) continue;
        for (int j = 0; j < i; j++) {
            const Node *b = body->kid[j];
            if (!is(b, "instance") || shadowed(s->m, j)) continue;
            Module *ma = s->m, *mb = s->m;
            if (instance_class(s, a, &ma) != instance_class(s, b, &mb)) continue;
            const char *x = a->kid[1]->text, *y = b->kid[1]->text;
            if (x && y && !strcmp(x, y))
                die(s->file, a->line, "Instance overlaps.");
        }
    }
}

static void declaration(Module *m, const Imports *im, const Imports *also,
                        const char *file, const Node *d) {
    Scope s = { m, im, also, file, { NULL, NULL } };
    if (is(d, "constant")) {
        Sig *g = new_sig(NULL);
        g->ret = type_of(&s, d->kid[0]);
        keep(&s, d->text, g);
    } else if (is(d, "function")) {
        s.tp[0] = d->kid[0];
        distinct(&s, d->kid[0], NULL);
        keep(&s, d->text, signature(&s, d, d->kid[0]));
    } else if (is(d, "record") || is(d, "union")) {
        int is_free = univ_of(d->kid[1]) == U_FREE;
        s.tp[0] = d->kid[0];
        distinct(&s, d->kid[0], NULL);
        if (univ_of(d->kid[1]) == U_TYPE && !d->kid[0]->n)
            die(s.file, d->line, "`%s` has no type parameters, so it must be Free or Linear.",
                d->text);
        int builtin = !strcmp(m->name, "Austral.Memory") &&
            (!strcmp(d->text, "Pointer") || !strcmp(d->text, "Address"));
        for (int i = 0; is_free && !builtin && i < d->kid[0]->n; i++) {
            Univ u = univ_of(d->kid[0]->kid[i]->kid[0]);
            if (u == U_LINEAR || u == U_TYPE)
                die(file, d->line, "Free type `%s` cannot have a %s type parameter.",
                    d->text, uname[u]);
        }
        keep(&s, d->text, fields(&s, d, d, is_free));
        Sym *self = find_sym(m, d->text);
        for (int i = 0; i < d->n; i++) {
            const Node *c = d->kid[i];
            if (!is(c, "variant")) continue;
            Sig *g = fields(&s, d, c, is_free);
            /* the union applied to its own type parameters */
            Univ u = univ_of(d->kid[1]);
            g->ret = new_type(TY_NAMED, u, self->name, d->kid[0]->n);
            g->ret->mod = m;
            for (int j = 0; j < d->kid[0]->n; j++) {
                const Node *tp = d->kid[0]->kid[j];
                g->ret->arg[j] = new_type(TY_VAR, univ_of(tp->kid[0]), tp->text, 0);
            }
            keep(&s, c->text, g);
        }
    } else if (is(d, "typeclass")) {
        Node one = *d;
        one.n = 1;
        s.tp[0] = &one;
        Node *kept = xrealloc(NULL, sizeof *kept); /* outlives this scope */
        *kept = one;
        keep(&s, d->text, new_sig(kept));
        for (int i = 1; i < d->n; i++) {
            const Node *meth = d->kid[i];
            if (!is(meth, "method")) continue;
            s.tp[1] = meth->kid[0];
            distinct(&s, meth->kid[0], &one);
            keep(&s, meth->text, signature(&s, meth, meth->kid[0]));
        }
    } else if (is(d, "instance")) {
        instance(&s, d);
    }
}

void check_types(Module *m) {
    for (int i = 0; m->iface && i < m->iface->n; i++)
        declaration(m, &m->iface_imports, NULL, m->int_file, m->iface->kid[i]);
    for (int i = 0; i < m->body->n; i++) {
        const Node *d = m->body->kid[i];
        const Imports *also = NULL;
        if (is(d, "instance") && shadowed(m, i)) continue;
        int matched = 0;
        for (int k = 0; m->iface && k < m->iface->n; k++) {
            const Node *x = m->iface->kid[k];
            if (is(d, "instance"))
                matched |= is(x, "instance") && same_instance(x, d);
            else if (is(d, "function") || is(d, "constant"))
                matched |= is(x, d->kind) && !strcmp(x->text, d->text);
        }
        /* The signature of a function or constant listed in the interface was
         * checked there; the body file need not import the names it uses. */
        if (matched && !is(d, "instance")) continue;
        if (matched) also = &m->iface_imports;
        declaration(m, &m->body_imports, also, m->body_file, d);
    }
    Scope s = { m, &m->body_imports, &m->iface_imports, m->body_file, { NULL, NULL } };
    overlaps(&s, m->body);
}

Type *resolve_type(Module *m, const Node *typarams, const char *file, const Node *spec) {
    Scope s = { m, &m->body_imports, &m->iface_imports, file, { typarams, NULL } };
    return type_of(&s, spec);
}

static void print_type(const Type *t) {
    static const char *const open[] = { "&[", "&![", "Span[", "Span![" };
    int i = 0;
    switch (t->kind) {
    case TY_READ_REF: case TY_WRITE_REF: case TY_SPAN: case TY_SPAN_MUT:
        fputs(open[t->kind - TY_READ_REF], stdout);
        break;
    case TY_ADDRESS: fputs("Address[", stdout); break;
    case TY_POINTER: fputs("Pointer[", stdout); break;
    case TY_FNPTR: fputs("Fn[", stdout); break;
    default:
        fputs(t->name, stdout);
        if (!t->n) return;
        putchar('[');
    }
    for (; i < t->n; i++) {
        if (i) fputs(", ", stdout);
        print_type(t->arg[i]);
    }
    putchar(']');
}

static void print_typarams(const Node *tp) {
    if (!tp || !tp->n) return;
    for (int i = 0; i < tp->n; i++)
        printf("%s%s: %s", i ? ", " : "[", tp->kid[i]->text, tp->kid[i]->kid[0]->text);
    putchar(']');
}

void print_sym(const Sym *s) {
    const Sig *g = s->sig;
    if (!g) return;
    int call = !strcmp(s->kind, "function") || !strcmp(s->kind, "method");
    int braces = !strcmp(s->kind, "record") || !strcmp(s->kind, "variant");
    if (strcmp(s->kind, "variant")) print_typarams(g->typarams);
    if (call || (braces && g->n)) {
        putchar(call ? '(' : '{');
        for (int i = 0; i < g->n; i++) {
            printf("%s%s: ", i ? ", " : "", g->v[i].name);
            print_type(g->v[i].type);
        }
        putchar(call ? ')' : '}');
    }
    if (g->ret) {
        fputs(!strcmp(s->kind, "variant") ? " of " : ": ", stdout);
        print_type(g->ret);
    }
}
