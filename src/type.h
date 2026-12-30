/* Resolved types and declaration signatures.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#ifndef TYPE_H
#define TYPE_H
#include "ast.h"

typedef enum { U_FREE, U_LINEAR, U_TYPE, U_REGION } Univ;

typedef enum {
    TY_UNIT, TY_BOOL, TY_INT, TY_FLOAT,
    TY_NAMED,      /* record, union or opaque type; arg = type arguments */
    TY_VAR,        /* type parameter, identified by name */
    TY_STATIC,     /* the static region */
    TY_READ_REF, TY_WRITE_REF, TY_SPAN, TY_SPAN_MUT,  /* arg = target, region */
    TY_ADDRESS, TY_POINTER,                           /* arg = target */
    TY_FNPTR       /* arg = parameter types followed by the return type */
} TypeKind;

typedef struct Type {
    TypeKind kind;
    Univ univ;
    const char *name;  /* primitive, named type or variable name */
    Module *mod;       /* TY_NAMED: defining module */
    int n;
    struct Type **arg;
} Type;

typedef struct { const char *name; Type *type; } Field;

struct Sig {
    const Node *typarams; /* may be NULL */
    Field *v;             /* parameters, or fields of a record or union case */
    int n;
    Type *ret;            /* return type, constant type, or a case's union */
};

struct Instance {
    Module *class_mod;
    Sym *cls;
    Type *arg;
    const Node *decl;
    Sig **method;         /* in the order of the method nodes in decl */
    const char **method_name;
    int n;
    struct Instance *next;
};

/* Type parameters of a generic callee and what they have been bound to. */
#define MAXBIND 32
typedef struct {
    int n;
    const Node *param[MAXBIND];
    Module *owner[MAXBIND];     /* where the constraint names are looked up */
    Type *type[MAXBIND];
} Binds;

/* A reference from a body to a global declaration. */
typedef struct Use {
    Sym *sym;
    Module *owner;
    const Sym *cls;             /* the typeclass, for a method */
    Binds b;
} Use;

/* Resolve a type written inside a body of module m. */
Type *resolve_type(Module *m, const Node *typarams, const char *file, const Node *spec);
void check_bodies(Module *m);  /* check.c */
void print_sym(const Sym *s); /* writes the signature to stdout */
#endif
