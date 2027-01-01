/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <ctype.h>
#include <string.h>
#include "ast.h"

static const struct { const char *s; TokKind k; } keywords[] = {
    {"and",T_AND},{"or",T_OR},{"not",T_NOT},{"module",T_MODULE},{"is",T_IS},{"body",T_BODY},
    {"import",T_IMPORT},{"as",T_AS},{"end",T_END},{"constant",T_CONSTANT},{"type",T_TYPE},
    {"function",T_FUNCTION},{"generic",T_GENERIC},{"record",T_RECORD},{"union",T_UNION},
    {"case",T_CASE},{"of",T_OF},{"when",T_WHEN},{"typeclass",T_TYPECLASS},
    {"instance",T_INSTANCE},{"method",T_METHOD},{"if",T_IF},{"then",T_THEN},{"else",T_ELSE},
    {"let",T_LET},{"var",T_VAR},{"while",T_WHILE},{"for",T_FOR},{"do",T_DO},{"from",T_FROM},
    {"to",T_TO},{"borrow",T_BORROW},{"return",T_RETURN}, {"break", T_BREAK}, {"continue", T_CONTINUE},{"skip",T_SKIP},{"Free",T_FREE},
    {"Linear",T_LINEAR},{"Type",T_UTYPE},{"Region",T_REGION},{"pragma",T_PRAGMA},
    {"sizeof",T_SIZEOF},{"Span",T_SPAN_READ},{"nil",T_NIL},{"true",T_TRUE},{"false",T_FALSE},
};

/* Longest entries first. */
static const struct { const char *s; TokKind k; } symbols[] = {
    {"/=",T_NEQ},{"<=",T_LTE},{">=",T_GTE},{"&!",T_BORROW_WRITE},{"&(",T_REF_TRANSFORM},
    {"&~",T_REBORROW},{"->",T_HYPHEN_RIGHT},{"=>",T_RIGHT_ARROW},{":=",T_ASSIGN},
    {"(",T_LPAREN},{")",T_RPAREN},{"[",T_LBRACKET},{"]",T_RBRACKET},{"{",T_LCURLY},
    {"}",T_RCURLY},{"+",T_PLUS},{"-",T_MINUS},{"*",T_MUL},{"/",T_DIV},{"=",T_EQ},
    {"<",T_LT},{">",T_GT},{"&",T_BORROW_READ},{";",T_SEMI},{",",T_COMMA},{".",T_PERIOD},
    {":",T_COLON},{"!",T_DEREF},
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static int digit(char c) { return c >= '0' && c <= '9'; }

/* [+-]? digit (digit|')*  -- returns length, 0 if no match */
static size_t dec_len(const char *p) {
    size_t i = (*p == '+' || *p == '-');
    if (!digit(p[i])) return 0;
    while (digit(p[i]) || p[i] == '\'') i++;
    return i;
}

static size_t float_len(const char *p) {
    size_t i = (*p == '+' || *p == '-');
    size_t d = dec_len(p + i);
    if (!d) return 0;
    i += d;
    if (p[i] != '.') return 0;
    i++;
    i += dec_len(p + i);
    if (p[i] == 'e' || p[i] == 'E') {
        size_t j = i + 1;
        if (p[j] == '+' || p[j] == '-') j++;
        d = dec_len(p + j);
        if (d) i = j + d;
    }
    return i;
}

typedef struct { char *s; size_t n, cap; } Buf;
static void put(Buf *b, char c) {
    if (b->n + 1 >= b->cap) b->s = xrealloc(b->s, b->cap = b->cap * 2 + 32);
    b->s[b->n++] = c;
    b->s[b->n] = 0;
}

/* After one of these, `+` or `-` is an operator, not the sign of a number. */
static int ends_operand(TokKind k) {
    switch (k) {
    case T_IDENT: case T_DEC: case T_HEX: case T_BIN: case T_OCT: case T_FLOAT:
    case T_CHR: case T_STRING: case T_TRIPLE: case T_NIL: case T_TRUE: case T_FALSE:
    case T_RPAREN: case T_RBRACKET:
        return 1;
    default:
        return 0;
    }
}

Token *lex(const char *file, const char *src, size_t len) {
    const char *p = src, *end = src + len;
    Token *t = NULL;
    size_t n = 0, cap = 0;
    int line = 1;
    int row = 1;

    for (;;) {
        for (;;) {
            if (p < end && (*p == ' ' || *p == '\t')) p++;
            else if (*p == '\n') { p++; line++; row++; }
            else if (*p == '\r' && p[1] == '\n') { p += 2; line++; row++; }
            /* a `\` at the very end of a line joins it to the next */
            else if (*p == '\\' && p[1] == '\n') { p += 2; line++; }
            else if (*p == '\\' && p[1] == '\r' && p[2] == '\n') { p += 3; line++; }
            else if (*p == '-' && p[1] == '-') {
                while (p < end && *p != '\n' && *p != '\r') p++;
            } else break;
        }
        if (n == cap) t = xrealloc(t, (cap = cap * 2 + 256) * sizeof *t);
        Token *k = &t[n++];
        k->line = line;
        k->row = row;
        k->text = "";
        if (p >= end) { k->kind = T_EOF_; return t; }

        const char *start = p;
        if (!strncmp(p, "\"\"\"", 3)) {
            Buf b = {0};
            p += 3;
            for (;;) {
                if (p >= end) die(file, k->line, "End of file in triple string literal.");
                if (!strncmp(p, "\"\"\"", 3)) { p += 3; break; }
                if (*p == '\\' && !strncmp(p + 1, "\"\"\"", 3)) {
                    put(&b, '"'); put(&b, '"'); put(&b, '"'); p += 4; continue;
                }
                if (*p == '\n') { line++; row++; }
                put(&b, *p++);
            }
            k->kind = T_TRIPLE;
            k->text = b.s ? b.s : "";
        } else if (*p == '"') {
            Buf b = {0};
            p++;
            for (;;) {
                if (p >= end) die(file, k->line, "End of file in string literal.");
                if (*p == '"') { p++; break; }
                // a pair of backslashes, so the second does not escape a quote
                if (*p == '\\' && p[1] == '\\') { put(&b, *p++); put(&b, *p++); continue; }
                if (*p == '\\' && p[1] == '"') { put(&b, '"'); p += 2; continue; }
                if (*p == '\n') { line++; row++; }
                put(&b, *p++);
            }
            k->kind = T_STRING;
            k->text = b.s ? b.s : "";
        } else if (isalpha((unsigned char)*p)) {
            while (isalnum((unsigned char)*p) || *p == '_') p++;
            size_t l = p - start;
            k->kind = T_IDENT;
            for (size_t i = 0; i < COUNT(keywords); i++)
                if (strlen(keywords[i].s) == l && !memcmp(keywords[i].s, start, l))
                    k->kind = keywords[i].k;
            if (k->kind == T_SPAN_READ && *p == '!') { p++; k->kind = T_SPAN_WRITE; }
            if (k->kind == T_ELSE && (*p == ' ' || *p == '\t')) {
                const char *q = p;
                int joined = 0;
                for (;;) {
                    if (*q == ' ' || *q == '\t') q++;
                    else if (*q == '\\' && q[1] == '\n') { q += 2; joined++; }
                    else if (*q == '\\' && q[1] == '\r' && q[2] == '\n') { q += 3; joined++; }
                    else break;
                }
                if (!strncmp(q, "if", 2)) { p = q + 2; k->kind = T_ELSE_IF; line += joined; }
            }
            /* `borrow!` and `borrow~` start the older borrow statements */
            if (k->kind == T_BORROW && (*p == '!' || *p == '~')) p++;
            k->text = xstrndup(start, p - start);
        } else if ((float_len(p) || dec_len(p)) &&
                   !((*p == '-' || *p == '+') && n > 1 && ends_operand(t[n - 2].kind))) {
            size_t f = float_len(p);
            k->kind = f ? T_FLOAT : T_DEC;
            p += f ? f : dec_len(p);
            k->text = xstrndup(start, p - start);
        } else if (*p == '#' && (p[1] == 'x' || p[1] == 'b' || p[1] == 'o')) {
            const char *ok = p[1] == 'x' ? "0123456789abcdefABCDEF" : p[1] == 'b' ? "01" : "01234567";
            k->kind = p[1] == 'x' ? T_HEX : p[1] == 'b' ? T_BIN : T_OCT;
            p += 2;
            if (!*p || !strchr(ok, *p)) die(file, line, "Character not allowed in source text: #");
            while (*p && (strchr(ok, *p) || *p == '\'')) p++;
            k->text = xstrndup(start, p - start);
        } else if (*p == '\'') {
            if (p[1] == '\\' && p[2] && strchr("nrt\\", p[2]) && p[3] == '\'') p += 4;
            else if (p[1] >= ' ' && p[1] <= '~' && p[1] != '\\' && p[2] == '\'') p += 3;
            else die(file, line, "Character not allowed in source text: '");
            k->kind = T_CHR;
            k->text = xstrndup(start + 1, p - start - 2);
        } else if (!strncmp(p, "@embed", 6)) {
            p += 6;
            k->kind = T_EMBED;
        } else {
            size_t i;
            for (i = 0; i < COUNT(symbols); i++)
                if (!strncmp(p, symbols[i].s, strlen(symbols[i].s))) break;
            if (*p == '\\') die(file, line, "A `\\` continues a line only as the very last thing on it.");
            if (i == COUNT(symbols)) die(file, line, "Character not allowed in source text: %c", *p);
            k->kind = symbols[i].k;
            k->text = symbols[i].s;
            p += strlen(symbols[i].s);
        }
    }
}
