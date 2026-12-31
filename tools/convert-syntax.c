/* convert-syntax: rewrite Austral source from the original syntax to the
 * austral-c syntax, changing only punctuation:
 *   - a `;` at the end of a line is removed (one between two statements on a
 *     line is kept, because it is still needed);
 *   - the word `is` is removed;
 *   - the full stop after `end module` / `end module body` is removed.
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

static void convert(Buf *out, const char *p, const char *end) {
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
                convert(out, code, p);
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
            else convert(&out, in.s, in.s + in.n);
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
