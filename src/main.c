/* Command line: parse files, or check modules.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "type.h"
#include "gen.h"

void die(const char *file, int line, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "%s:%d: ", file, line);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(1);
}

/* Memory is never freed: the compiler runs once and exits. */
void *xrealloc(void *p, size_t n) {
    p = realloc(p, n);
    if (!p) { fputs("out of memory\n", stderr); exit(2); }
    return p;
}

char *xstrndup(const char *s, size_t n) {
    char *d = xrealloc(NULL, n + 1);
    memcpy(d, s, n);
    d[n] = 0;
    return d;
}

static void dump(const Node *n, int depth) {
    printf("%*s(%s", depth * 2, "", n->kind);
    if (n->text) {
        fputs(" \"", stdout);
        for (const char *c = n->text; *c; c++) {
            if (*c == '\n') fputs("\\n", stdout);
            else { if (*c == '"') putchar('\\'); putchar(*c); }
        }
        putchar('"');
    }
    for (int i = 0; i < n->n; i++) { putchar('\n'); dump(n->kid[i], depth + 1); }
    putchar(')');
}

static char *slurp(const char *path, const char *ext) {
    const char *dot = strrchr(path, '.');
    if (!dot || strcmp(dot, ext)) die(path, 0, "expected a %s file", ext);
    FILE *f = fopen(path, "rb");
    if (!f) die(path, 0, "cannot open file");
    char *src = NULL;
    size_t len = 0, got;
    do {
        src = xrealloc(src, len + 65536 + 1);
        got = fread(src + len, 1, 65536, f);
        len += got;
    } while (got);
    fclose(f);
    src[len] = 0;
    return src;
}

static void parse_one(const char *path, int want_dump) {
    const char *dot = strrchr(path, '.');
    int is_body = dot && !strcmp(dot, ".aum");
    char *src = slurp(path, is_body ? ".aum" : ".aui");
    Node *tree = parse(path, lex(path, src, strlen(src)), is_body);
    if (want_dump) { dump(tree, 0); putchar('\n'); }
}

/* "Iface.aui,Body.aum" or "Body.aum" */
static void check_one(char *spec, int list) {
    char *comma = strchr(spec, ',');
    Module *m;
    if (comma) {
        *comma = 0;
        m = load_module(spec, slurp(spec, ".aui"), comma + 1, slurp(comma + 1, ".aum"));
    } else m = load_module(NULL, NULL, spec, slurp(spec, ".aum"));
    if (!list) return;
    printf("module %s%s\n", m->name, m->is_unsafe ? " (unsafe)" : "");
    for (int i = 0; i < m->nsym; i++) {
        printf("  %-7s %-10s %s", m->sym[i].exported ? "public" : "private",
               m->sym[i].kind, m->sym[i].name);
        print_sym(&m->sym[i]);
        putchar('\n');
    }
}

/* compile [X.aui,]X.aum... --entrypoint=Module:name [--output=prog] [--keep-c] */
static int compile(int argc, char **argv) {
    const char *entry = NULL, *output = NULL;
    int c_only = 0, none = 0, keep_c = 0;
    load_builtins();
    int builtins = 0;
    for (Module *m = all_modules(); m; m = m->next) builtins++;
    for (int i = 2; i < argc; i++) {
        if (!strncmp(argv[i], "--entrypoint=", 13)) entry = argv[i] + 13;
        else if (!strncmp(argv[i], "--output=", 9)) output = argv[i] + 9;
        else if (!strcmp(argv[i], "--target-type=c")) c_only = 1;
        else if (!strcmp(argv[i], "--target-type=bin")) c_only = 0;
        else if (!strcmp(argv[i], "--no-entrypoint")) none = 1;
        else if (!strcmp(argv[i], "--keep-c")) keep_c = 1;
        else if (argv[i][0] == '-') die("austral-c", 0, "unknown option %s", argv[i]);
        else check_one(argv[i], 0);
    }
    char *module = NULL, *name = NULL;
    if (!none) {
        if (!entry || !strchr(entry, ':')) die("austral-c", 0, "need --entrypoint=Module:name");
        name = strchr(entry, ':') + 1;
        module = xstrndup(entry, (size_t)(name - 1 - entry));
    }
    if (c_only || none) {
        FILE *f = output ? fopen(output, "w") : stdout;
        if (!f) die(output, 0, "cannot write file");
        generate(f, module, name, builtins);
        if (fclose(f)) die("austral-c", 0, "write failed");
        return 0;
    }
    /* write the C next to the program, then run the C compiler */
    if (!output) die("austral-c", 0, "need --output=FILE");
    if (strchr(output, '\'')) die(output, 0, "output names with quotes are not supported");
    char *cfile = xrealloc(NULL, strlen(output) + 3);
    sprintf(cfile, "%s.c", output);
    FILE *f = fopen(cfile, "w");
    if (!f) die(cfile, 0, "cannot write file");
    generate(f, module, name, builtins);
    if (fclose(f)) die(cfile, 0, "write failed");
    const char *cc = getenv("CC");
    if (!cc || !*cc) cc = "cc";
    char *cmd = xrealloc(NULL, strlen(cc) + 2 * strlen(output) + 128);
    sprintf(cmd, "%s -w -o '%s' '%s'%s", cc, output, cfile, gen_libraries());
    /* If the C compiler fails, leave the C file so it can be looked at. */
    if (system(cmd)) return 1;
    if (!keep_c) remove(cfile);
    return 0;
}

int main(int argc, char **argv) {
    const char *cmd = argc > 1 ? argv[1] : "";
    int first = 2, flag = 0;
    if (!strcmp(cmd, "compile")) return compile(argc, argv);
    if (argc > 2 && (!strcmp(argv[2], "--dump") || !strcmp(argv[2], "--list"))) { flag = 1; first = 3; }
    if (first >= argc || (strcmp(cmd, "parse") && strcmp(cmd, "check"))) {
        fprintf(stderr, "usage: %s parse [--dump] file...\n"
                        "       %s check [--list] [X.aui,]X.aum...  (dependencies first)\n"
                        "       %s compile [X.aui,]X.aum... --entrypoint=Module:name "
                        "--output=prog [--keep-c] [--target-type=c]\n",
                argv[0], argv[0], argv[0]);
        return 2;
    }
    if (!strcmp(cmd, "parse")) {
        for (int i = first; i < argc; i++) parse_one(argv[i], flag);
    } else {
        load_builtins();
        for (int i = first; i < argc; i++) check_one(argv[i], flag);
    }
    return 0;
}
