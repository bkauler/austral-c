/* Module loading: import resolution and interface/body matching.
 * Follows ImportResolution.ml and CombiningPass.ml.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <string.h>
#include "type.h"
#include "builtins.h"

static Module *modules, **tail = &modules;
Module *all_modules(void) { return modules; }

int is(const Node *n, const char *kind) { return !strcmp(n->kind, kind); }

Module *find_module(const char *name) {
    for (Module *m = modules; m; m = m->next)
        if (!strcmp(m->name, name)) return m;
    return NULL;
}

Sym *find_sym(Module *m, const char *name) {
    for (int i = 0; i < m->nsym; i++)
        if (!strcmp(m->sym[i].name, name)) return &m->sym[i];
    return NULL;
}

/* Structural equality, ignoring line numbers and docstrings. */
static int same(const Node *a, const Node *b) {
    if (strcmp(a->kind, b->kind)) return 0;
    if (!a->text != !b->text || (a->text && strcmp(a->text, b->text))) return 0;
    int i = 0, j = 0;
    for (;;) {
        while (i < a->n && is(a->kid[i], "doc")) i++;
        while (j < b->n && is(b->kid[j], "doc")) j++;
        if (i == a->n || j == b->n) return i == a->n && j == b->n;
        if (!same(a->kid[i++], b->kid[j++])) return 0;
    }
}

/* Same typarams and same type argument. */
int same_instance(const Node *a, const Node *b) {
    return !strcmp(a->text, b->text) && same(a->kid[0], b->kid[0]) && same(a->kid[1], b->kid[1]);
}

static void add_sym(Module *m, const char *file, const char *kind, Node *n, int exported) {
    if (find_sym(m, n->text))
        die(file, n->line, "A declaration named `%s` already exists in module %s.",
            n->text, m->name);
    if (m->nsym == m->symcap)
        m->sym = xrealloc(m->sym, (m->symcap = m->symcap * 2 + 16) * sizeof *m->sym);
    m->sym[m->nsym++] = (Sym){ n->text, kind, exported, n, NULL };
}

/* Add a declaration plus the names it brings with it (cases, methods). */
static void declare(Module *m, const char *file, Node *d, int exported, int opaque) {
    if (is(d, "instance")) return; /* instances are anonymous */
    add_sym(m, file, d->kind, d, exported || opaque);
    for (int i = 0; i < d->n; i++)
        if (is(d->kid[i], "variant") || is(d->kid[i], "method"))
            add_sym(m, file, d->kid[i]->kind, d->kid[i], exported);
}

static void add_import(Module *m, Imports *im, const char *file, int line,
                       const char *from, const char *name, const char *local) {
    Module *src = find_module(from);
    if (!src) die(file, line, "Unknown module: %s (modules must be listed after their imports).", from);
    Sym *s = find_sym(src, name);
    if (!s) die(file, line, "No declaration with the name `%s` in the module %s.", name, from);
    if (!s->exported) die(file, line, "`%s` is private and cannot be imported.", name);
    for (int i = 0; i < im->n; i++)
        if (!strcmp(im->v[i].local, local))
            die(file, line, "Colliding imports: `%s` has already been imported.", local);
    if (!m->is_unsafe && !strcmp(from, "Austral.Memory"))
        die(file, line, "Cannot import from Austral.Memory in a safe module.");
    if (im->n == im->cap) im->v = xrealloc(im->v, (im->cap = im->cap * 2 + 32) * sizeof *im->v);
    im->v[im->n++] = (Import){ local, src, s };
}

static void resolve(Module *m, Imports *im, const Node *tree, const char *file) {
    if (strcmp(m->name, "Austral.Pervasive"))
        for (size_t i = 0; i < sizeof pervasive_names / sizeof *pervasive_names; i++)
            add_import(m, im, file, 0, "Austral.Pervasive", pervasive_names[i], pervasive_names[i]);
    for (int i = 0; i < tree->n; i++) {
        const Node *d = tree->kid[i];
        if (!is(d, "import")) continue;
        for (int j = 0; j < d->n; j++) {
            const Node *s = d->kid[j];
            add_import(m, im, file, s->line, d->text, s->text, s->n ? s->kid[0]->text : s->text);
        }
    }
}

static int is_decl(const Node *n) {
    return !is(n, "import") && !is(n, "pragma") && !is(n, "doc");
}

static Node *find_def(Node *body, const Node *decl) {
    for (int i = 0; i < body->n; i++) {
        Node *d = body->kid[i];
        if (!is_decl(d)) continue;
        if (is(decl, "instance")) {
            if (is(d, "instance") && same_instance(decl, d)) return d;
        } else if (!is(d, "instance") && !strcmp(d->text, decl->text)) return d;
    }
    return NULL;
}

static void must_match(Module *m, const Node *decl, const Node *def) {
    const char *file = m->body_file, *name = decl->text;
    int sig; /* number of leading children that must agree */
    if (is(decl, "constant")) {
        if (!is(def, "constant")) goto kind;
        sig = 1;
    } else if (is(decl, "opaque-type")) {
        if (!is(def, "record") && !is(def, "union")) goto kind;
        if (!same(decl->kid[1], def->kid[1]))
            die(file, def->line, "Interface and implementation of `%s` have different universes.", name);
        sig = 1;
    } else if (is(decl, "function")) {
        if (!is(def, "function")) goto kind;
        sig = 2;
        for (int i = 0; i < decl->n; i++) sig += is(decl->kid[i], "param");
        int defsig = 2;
        for (int i = 0; i < def->n; i++) defsig += is(def->kid[i], "param");
        if (!same(decl->kid[0], def->kid[0]))
            die(file, def->line, "`%s`: interface and body have different type parameters.", name);
        if (sig != defsig)
            die(file, def->line, "`%s`: interface and body have different parameters.", name);
        for (int i = 1; i < sig - 1; i++)
            if (!same(decl->kid[i], def->kid[i]))
                die(file, def->line, "`%s`: interface and body have different parameters.", name);
        if (!same(decl->kid[sig - 1], def->kid[sig - 1]))
            die(file, def->line, "`%s`: interface and body have different return types.", name);
        return;
    } else return; /* instances were matched by find_def */
    for (int i = 0; i < sig; i++)
        if (!same(decl->kid[i], def->kid[i]))
            die(file, def->line, "Interface and implementation of `%s` have different types.", name);
    return;
kind:
    die(file, def->line, "`%s` is declared differently in the interface.", name);
}

/* Does a type named `name` occur anywhere in this type expression? */
static int mentions(const Node *t, const char *name) {
    if (is(t, "type") && !strcmp(t->text, name)) return 1;
    for (int i = 0; i < t->n; i++)
        if (mentions(t->kid[i], name)) return 1;
    return 0;
}

static int primitive(const char *t) {
    static const char *const names[] = { "Unit", "Bool", "Nat8", "Int8", "Nat16", "Int16",
        "Nat32", "Int32", "Nat64", "Int64", "Index", "ByteSize", "Float32", "Float64" };
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (!strcmp(t, names[i])) return 1;
    return 0;
}

/* Declaration rules that need no type information (from ExtractionPass.ml
 * and TypeClasses.ml). */
static void check_rules(const char *file, const Node *d) {
    if (is(d, "record") || is(d, "union")) {
        if (!strcmp(d->kid[1]->text, "Region"))
            die(file, d->line, "The %s `%s` cannot be in the Region universe.", d->kind, d->text);
    } else if (is(d, "typeclass")) {
        if (!strcmp(d->kid[0]->kid[0]->text, "Region"))
            die(file, d->line, "The parameter of typeclass `%s` cannot be in the Region universe.",
                d->text);
    } else if (is(d, "function")) {
        const Node *tps = d->kid[0];
        for (int i = 0; i < tps->n; i++) {
            int found = 0;
            for (int j = 1; j < d->n; j++) {
                const Node *k = d->kid[j];
                if (is(k, "param")) found |= mentions(k->kid[0], tps->kid[i]->text);
                else if (!is(k, "block") && !is(k, "pragmas") && !is(k, "doc"))
                    found |= mentions(k, tps->kid[i]->text);
            }
            if (!found)
                die(file, d->line, "The type parameter `%s` does not appear anywhere in the "
                    "signature of the function.", tps->kid[i]->text);
        }
    } else if (is(d, "instance")) {
        const Node *tps = d->kid[0], *arg = d->kid[1];
        if (!is(arg, "type") || primitive(arg->text)) return;
        for (int i = 0; i < arg->n; i++) {
            int var = 0;
            for (int j = 0; j < tps->n; j++)
                var |= is(arg->kid[i], "type") && !arg->kid[i]->n &&
                       !strcmp(arg->kid[i]->text, tps->kid[j]->text);
            if (!var) die(file, d->line, "Instance arguments must be type variables.");
            for (int j = 0; j < i; j++)
                if (!strcmp(arg->kid[i]->text, arg->kid[j]->text))
                    die(file, d->line, "Generic instances can only use each type parameter once.");
        }
        if (arg->n != tps->n)
            die(file, d->line, "Every type parameter of an instance must appear in its argument.");
    }
}

static void combine(Module *m) {
    Node *iface = m->iface, *body = m->body;
    for (int i = 0; iface && i < iface->n; i++) {
        Node *decl = iface->kid[i], *def;
        if (!is_decl(decl)) continue;
        check_rules(m->int_file, decl);
        if (is(decl, "record") || is(decl, "union") || is(decl, "typeclass")) {
            declare(m, m->int_file, decl, 1, 0); /* complete in the interface */
            continue;
        }
        def = find_def(body, decl);
        if (!def)
            die(m->int_file, decl->line, "`%s` has no corresponding body implementation.", decl->text);
        must_match(m, decl, def);
        if (is(decl, "opaque-type")) declare(m, m->body_file, def, 0, 1);
        else declare(m, m->body_file, def, 1, 0);
    }
    for (int i = 0; i < body->n; i++) {
        Node *def = body->kid[i];
        if (!is_decl(def)) continue;
        check_rules(m->body_file, def);
        int in_iface = 0;
        for (int j = 0; iface && j < iface->n; j++) {
            Node *d = iface->kid[j];
            if (!is_decl(d)) continue;
            if (is(def, "instance")) in_iface |= is(d, "instance") && same_instance(d, def);
            else in_iface |= !is(d, "instance") && !strcmp(d->text, def->text);
        }
        /* A module without an interface exports everything. */
        if (!in_iface) declare(m, m->body_file, def, !iface, 0);
    }
}

static Node *parse_source(const char *file, const char *src, int is_body) {
    return parse(file, lex(file, src, strlen(src)), is_body);
}

static int trusted; /* set while the built-in modules load */

/* Raw C and foreign functions bypass every safety rule, so only a module that
 * says `pragma Unsafe_Module;` may contain them. This walks the whole tree, so
 * it does not depend on which parts the type checker visits. */
static void check_safe(const Node *n, const char *file) {
    if (is(n, "embed"))
        die(file, n->line, "Can't embed C code in a safe module.");
    if (is(n, "pragma") && !strcmp(n->text, "Foreign_Import"))
        die(file, n->line, "Can't declare a foreign function in a safe module.");
    for (int i = 0; i < n->n; i++) check_safe(n->kid[i], file);
}

Module *load_module(const char *int_file, const char *int_src, const char *body_file,
                    const char *body_src) {
    Module *m = xrealloc(NULL, sizeof *m);
    memset(m, 0, sizeof *m);
    m->int_file = int_file;
    m->body_file = body_file;
    if (int_src) m->iface = parse_source(int_file, int_src, 0);
    m->body = parse_source(body_file, body_src, 1);
    m->name = m->body->text;
    if (m->iface && strcmp(m->iface->text, m->name))
        die(body_file, m->body->line, "Interface and body have different names: %s and %s.",
            m->iface->text, m->name);
    if (find_module(m->name)) die(body_file, m->body->line, "Module %s defined twice.", m->name);
    for (int i = 0; i < m->body->n; i++)
        if (is(m->body->kid[i], "pragma") && !strcmp(m->body->kid[i]->text, "Unsafe_Module"))
            m->is_unsafe = 1;
    if (m->iface) resolve(m, &m->iface_imports, m->iface, int_file);
    resolve(m, &m->body_imports, m->body, body_file);
    combine(m);
    if (!trusted && !m->is_unsafe) check_safe(m->body, body_file);
    check_types(m);
    check_bodies(m);
    *tail = m;
    tail = &m->next;
    return m;
}

void load_builtins(void) {
    trusted = 1;
    load_module("Pervasive.aui", (const char *)pervasive_aui,
                "Pervasive.aum", (const char *)pervasive_aum);
    load_module("Memory.aui", (const char *)memory_aui,
                "Memory.aum", (const char *)memory_aum);
    trusted = 0;
}
