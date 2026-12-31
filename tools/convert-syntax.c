/* convert-syntax: rewrite Austral source from the original syntax to the
 * austral-c syntax, changing only punctuation:
 *   - a `;` at the end of a line is removed (one between two statements on a
 *     line is kept, because it is still needed);
 *   - the word `is` is removed;
 *   - the full stop after `end module` / `end module body` is removed.
 * It also flattens modules: `body` and the `end module` line are removed, what
 * was between them moves left, and in `Name.aum` or `Name.aui` the line
 * `module Name` goes too (unless the file starts with a docstring).
 * It names what each `end` on a line of its own closes (`end main`), going by
 * the indentation; if a name is wrong the compiler says so.
 * Strings, character literals and comments are left alone. Running it twice
 * changes nothing. In a .md file only ```ada code blocks are converted.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *s; size_t n, cap; } Buf;

static void put(Buf *b, const char *s, size_t n) {
    if (b->n + n + 1 > b->cap) {
        b->cap = (b->n + n + 1) * 2;
        b->s = realloc(b->s, b->cap);
        if (!b->s) { perror("convert-syntax"); exit(1); }
    }
    memcpy(b->s + b->n, s, n);
    b->n += n;
    b->s[b->n] = 0;
}

static int word_char(char c) { return isalnum((unsigned char)c) || c == '_'; }

/* Length of the comment, string or character literal at p, or 0. */
static size_t opaque(const char *p, const char *end) {
    const char *q = p;
    if (end - p >= 2 && p[0] == '-' && p[1] == '-') {
        while (q < end && *q != '\n') q++;
        return q - p;
    }
    if (end - p >= 3 && !memcmp(p, "\"\"\"", 3)) {
        for (q = p + 3; q < end; q++) {
            if (end - q >= 4 && *q == '\\' && !memcmp(q + 1, "\"\"\"", 3)) { q += 3; continue; }
            if (end - q >= 3 && !memcmp(q, "\"\"\"", 3)) return q + 3 - p;
        }
        return end - p;
    }
    if (*p == '"') {
        for (q = p + 1; q < end && *q != '"'; q++)
            if (*q == '\\' && q + 1 < end) q++;
        return (q < end ? q + 1 : end) - p;
    }
    if (*p == '\'') {
        if (end - p >= 4 && p[1] == '\\' && p[3] == '\'') return 4;
        if (end - p >= 3 && p[1] != '\\' && p[2] == '\'') return 3;
    }
    return 0;
}

static int line_ends_here(const char *p, const char *end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r')) p++;
    return p == end || *p == '\n' || (end - p >= 2 && p[0] == '-' && p[1] == '-');
}

static void punctuate(Buf *out, const char *p, const char *end) {
    const char *start = p;
    while (p < end) {
        size_t n = opaque(p, end);
        if (n) { put(out, p, n); p += n; continue; }
        if (*p == ';' && line_ends_here(p + 1, end)) { p++; continue; }
        if (word_char(*p)) {
            const char *q = p;
            /* a number may contain ' as a digit separator */
            while (q < end && (word_char(*q) || (isdigit((unsigned char)*p) && *q == '\''))) q++;
            if (q - p == 2 && !memcmp(p, "is", 2)) {
                size_t before = out->n;
                while (before && (out->s[before - 1] == ' ' || out->s[before - 1] == '\t')) before--;
                if (before && out->s[before - 1] != '\n') out->n = before; /* `x is` -> `x` */
                else if (line_ends_here(q, end)) {                       /* `is` alone */
                    out->n = before;
                    while (q < end && *q != '\n') q++;
                    if (q < end) q++;
                } else while (q < end && *q == ' ') q++;                  /* `is x` -> `x` */
                p = q;
                continue;
            }
            put(out, p, q - p);
            p = q;
            continue;
        }
        if (*p == '.' && p > start) {
            /* is this the full stop after `end module [body]`? */
            size_t k = out->n;
            const char *s = out->s;
            if (k >= 4 && !memcmp(s + k - 4, "body", 4)) {
                k -= 4;
                while (k && s[k - 1] == ' ') k--;
            }
            if (k >= 6 && !memcmp(s + k - 6, "module", 6)) {
                k -= 6;
                while (k && s[k - 1] == ' ') k--;
                if (k >= 3 && !memcmp(s + k - 3, "end", 3)) { p++; continue; }
            }
        }
        put(out, p, 1);
        p++;
    }
}

/* Module layout. A line's `in` says what it starts inside. */
enum { CODE, DOC, STRING };
typedef struct { const char *s, *end; int in; } Line; /* end is past the '\n' */

static const char *blanks(const char *p, const char *end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    return p;
}

/* Skip blanks then the word `w`; NULL if it is not there. */
static const char *word(const char *p, const char *end, const char *w) {
    size_t n = strlen(w);
    p = blanks(p, end);
    if ((size_t)(end - p) < n || memcmp(p, w, n) || (p + n < end && word_char(p[n]))) return NULL;
    return p + n;
}

static int nothing_more(const char *p, const char *end) {
    p = blanks(p, end);
    return p == end || (end - p >= 2 && p[0] == '-' && p[1] == '-');
}

static int is_blank(const Line *l) { return blanks(l->s, l->end) == l->end; }

/* `module [body] Name` on a line of its own: sets the name's position. */
static int header_line(const Line *l, const char **name, size_t *len) {
    const char *p = word(l->s, l->end, "module"), *q;
    if (l->in != CODE || !p) return 0;
    if ((q = word(p, l->end, "body"))) p = q;
    p = q = blanks(p, l->end);
    while (q < l->end && (word_char(*q) || *q == '.')) q++;
    *name = p;
    *len = q - p;
    return q > p && nothing_more(q, l->end);
}

static int end_line(const Line *l) {
    const char *p = word(l->s, l->end, "end"), *q;
    if (l->in != CODE || !p || !(p = word(p, l->end, "module"))) return 0;
    if ((q = word(p, l->end, "body"))) p = q;
    return nothing_more(p, l->end);
}

static Line *split(const char *src, const char *end, size_t *lines) {
    size_t count = 0, cap = 64;
    Line *line = malloc(cap * sizeof *line);
    if (!line) { perror("convert-syntax"); exit(1); }
    int in = CODE;
    for (const char *p = src, *start = src; p < end;) {
        size_t n = opaque(p, end);
        int kind = !n ? CODE : *p != '"' ? CODE : n >= 3 && !memcmp(p, "\"\"\"", 3) ? DOC : STRING;
        for (const char *stop = p + (n ? n : 1); p < stop; p++) {
            if (*p != '\n' && p + 1 != end) continue;
            if (count == cap && !(line = realloc(line, (cap *= 2) * sizeof *line))) {
                perror("convert-syntax");
                exit(1);
            }
            line[count++] = (Line){ start, p + 1, in };
            start = p + 1;
            in = p + 1 < stop ? kind : CODE;
        }
    }
    *lines = count;
    return line;
}

/* `file` is the module name the file gives, or NULL. */
static void flatten(Buf *out, const char *src, const char *end, const char *file) {
    size_t count;
    Line *line = split(src, end, &count);

    size_t head = count, tail = count, len = 0, indent = 0;
    const char *name = NULL;
    int doc_first = 0, seen = 0;
    for (size_t i = 0; i < count && head == count; i++) {
        if (header_line(&line[i], &name, &len)) head = i;
        else if (!seen && !nothing_more(line[i].s, line[i].end)) {
            seen = 1;
            const char *t = blanks(line[i].s, line[i].end);
            doc_first = line[i].end - t >= 3 && !memcmp(t, "\"\"\"", 3);
        }
    }
    for (size_t i = count; i > head + 1 && tail == count; i--)
        if (end_line(&line[i - 1])) tail = i - 1;
    if (tail < count) { /* the indentation that all the contents share */
        indent = (size_t)-1;
        for (size_t i = head + 1; i < tail; i++) {
            if (line[i].in != CODE || nothing_more(line[i].s, line[i].end)) continue;
            size_t w = 0;
            while (line[i].s[w] == ' ') w++;
            if (w < indent) indent = w;
        }
        if (indent == (size_t)-1) indent = 0;
    }
    int drop_head = head < count && file && !doc_first && len == strlen(file) &&
                    !memcmp(name, file, len);

    size_t base = out->n;
    int gap = 0; /* just dropped a line: do not leave two blank lines */
    for (size_t i = 0; i < count; i++) {
        const Line *l = &line[i];
        if ((i == head && drop_head) || i == tail) { gap = 1; continue; }
        if (gap && is_blank(l) &&
            (out->n == base || (out->n >= base + 2 && !memcmp(out->s + out->n - 2, "\n\n", 2))))
            continue;
        gap = 0;
        if (i == head) { /* keep it, without `body` */
            const char *m = word(l->s, l->end, "module"), *b = word(m, l->end, "body");
            put(out, l->s, m - l->s);
            put(out, b ? b : m, l->end - (b ? b : m));
            continue;
        }
        const char *p = l->s;
        if (i > head && i < tail && l->in != STRING)
            while ((size_t)(p - l->s) < indent && *p == ' ') p++;
        put(out, p, l->end - p);
    }
    if (tail < count && tail == count - 1)
        while (out->n >= base + 2 && !memcmp(out->s + out->n - 2, "\n\n", 2)) out->s[--out->n] = 0;
    free(line);
}

/* The name an `end` indented like this line would close, if the line opens a
 * declaration with a body (or an older borrow statement). */
static const char *opens(const Line *l, size_t *len) {
    static const char *const kinds[] = { "function", "method", "record", "union",
                                         "typeclass", "instance" };
    const char *p = blanks(l->s, l->end), *q;
    if ((q = word(p, l->end, "generic"))) { /* generic [T: Type] function f */
        q = memchr(q, ']', l->end - q);
        if (!q) return NULL;
        p = blanks(q + 1, l->end);
        /* alone on its line: the declaration is on the next one */
        if (nothing_more(p, l->end)) l++, p = blanks(l->s, l->end);
    }
    if (word(p, l->end, "borrow")) { *len = 6; return "borrow"; }
    for (size_t k = 0; k < sizeof kinds / sizeof *kinds; k++) {
        if (!(q = word(p, l->end, kinds[k]))) continue;
        const char *name = q = blanks(q, l->end);
        while (q < l->end && word_char(*q)) q++;
        *len = q - name;
        return *len ? name : NULL;
    }
    return NULL;
}

/* Tabs make the columns a guess, so then nothing is named. */
static int tabbed(const Line *l) {
    for (const char *p = l->s; p < l->end && (*p == ' ' || *p == '\t'); p++)
        if (*p == '\t') return 1;
    return 0;
}

static size_t width(const Line *l) {
    size_t w = 0;
    while (l->s + w < l->end && l->s[w] == ' ') w++;
    return w;
}

static void name_ends(Buf *out, const Line *line, size_t count) {
    for (size_t i = 0; i < count; i++) {
        const Line *l = &line[i];
        const char *after = l->in == CODE ? word(l->s, l->end, "end") : NULL;
        const char *name = NULL;
        size_t len = 0;
        if (after && nothing_more(after, l->end))
            for (size_t j = i; j-- > 0;) {
                const Line *o = &line[j];
                const char *t = blanks(o->s, o->end);
                /* skip blank lines, comments, deeper lines, and the `)` and
                 * return type that close a long parameter list */
                if (tabbed(l) || tabbed(o)) break;
                if (o->in != CODE || nothing_more(o->s, o->end) || width(o) > width(l) ||
                    *t == ')' || *t == ']')
                    continue;
                if (width(o) == width(l)) name = opens(o, &len);
                break;
            }
        if (name) {
            put(out, l->s, after - l->s);
            put(out, " ", 1);
            put(out, name, len);
            put(out, after, l->end - after);
        } else put(out, l->s, l->end - l->s);
    }
}

static void convert(Buf *out, const char *p, const char *end, const char *file) {
    Buf plain = {0};
    put(&plain, "", 0);
    punctuate(&plain, p, end);
    Buf flat = {0};
    put(&flat, "", 0);
    flatten(&flat, plain.s, plain.s + plain.n, file);
    size_t count;
    Line *line = split(flat.s, flat.s + flat.n, &count);
    name_ends(out, line, count);
    free(line);
    free(flat.s);
    free(plain.s);
}

static int fence(const char *p, const char *end, const char *what) {
    size_t n = strlen(what);
    while (p < end && *p == ' ') p++;
    return (size_t)(end - p) >= n && !memcmp(p, what, n);
}

static void convert_markdown(Buf *out, const char *p, const char *end) {
    const char *code = NULL;
    while (p < end) {
        const char *nl = memchr(p, '\n', end - p);
        const char *next = nl ? nl + 1 : end;
        if (code) {
            if (fence(p, next, "```")) {
                convert(out, code, p, NULL);
                put(out, p, next - p);
                code = NULL;
            }
        } else {
            put(out, p, next - p);
            if (fence(p, next, "```ada") || fence(p, next, "```austral")) code = next;
        }
        p = next;
    }
    if (code) put(out, code, end - code);
}

int main(int argc, char **argv) {
    int status = 0;
    if (argc < 2) {
        fprintf(stderr, "usage: convert-syntax FILE...   (.aum, .aui or .md; rewritten in place)\n");
        return 2;
    }
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        if (!f) { perror(argv[i]); status = 1; continue; }
        Buf in = {0}, out = {0};
        char chunk[4096];
        size_t got;
        put(&in, "", 0);
        put(&out, "", 0);
        while ((got = fread(chunk, 1, sizeof chunk, f)) > 0) put(&in, chunk, got);
        int bad = ferror(f);
        fclose(f);
        if (bad) { perror(argv[i]); status = 1; }
        else {
            size_t l = strlen(argv[i]);
            if (l > 3 && !strcmp(argv[i] + l - 3, ".md")) convert_markdown(&out, in.s, in.s + in.n);
            else {
                const char *base = strrchr(argv[i], '/');
                base = base ? base + 1 : argv[i];
                const char *ext = strrchr(base, '.');
                Buf name = {0};
                if (ext && (!strcmp(ext, ".aum") || !strcmp(ext, ".aui"))) put(&name, base, ext - base);
                convert(&out, in.s, in.s + in.n, name.s);
                free(name.s);
            }
            if (out.n != in.n || memcmp(out.s, in.s, in.n)) {
                f = fopen(argv[i], "wb");
                if (!f || fwrite(out.s, 1, out.n, f) != out.n || fclose(f)) {
                    perror(argv[i]);
                    status = 1;
                } else printf("converted %s\n", argv[i]);
            }
        }
        free(in.s);
        free(out.s);
    }
    return status;
}
