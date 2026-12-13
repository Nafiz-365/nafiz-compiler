/*
 * common.c - Implementation of Type pool, ErrorList, StrBuf, StrList,
 *            and JSON escaping utilities.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"

int g_json_mode = 0;

/* ------------------------------------------------------------------ */
/* Memory helpers                                                      */
/* ------------------------------------------------------------------ */
char *xstrdup(const char *s)
{
    size_t n;
    char *p;
    if (!s)
        return NULL;
    n = strlen(s) + 1;
    p = (char *)malloc(n);
    if (!p) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    memcpy(p, s, n);
    return p;
}

char *xstrndup(const char *s, size_t n)
{
    char *p = (char *)malloc(n + 1);
    if (!p) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

/* ------------------------------------------------------------------ */
/* Type system & arena                                                 */
/* ------------------------------------------------------------------ */
#define MAX_TYPES 1024

typedef struct {
    Type *type;
    char *label;
} TypeEntry;

static TypeEntry g_type_pool[MAX_TYPES];
static int g_type_count = 0;

static Type g_prim_int   = { TY_INT };
static Type g_prim_float = { TY_FLOAT };
static Type g_prim_bool  = { TY_BOOL };
static Type g_prim_err   = { TY_ERROR };

void types_reset(void)
{
    int i;
    for (i = 0; i < g_type_count; i++) {
        free(g_type_pool[i].type);
        free(g_type_pool[i].label);
    }
    g_type_count = 0;
}

Type *type_prim(TypeKind kind)
{
    switch (kind) {
    case TY_INT:   return &g_prim_int;
    case TY_FLOAT: return &g_prim_float;
    case TY_BOOL:  return &g_prim_bool;
    default:       return &g_prim_err;
    }
}


bool type_equals(const Type *a, const Type *b)
{
    if (!a || !b)
        return false;
    if (a->kind != b->kind)
        return false;
    return true;
}

bool type_is_numeric(const Type *t)
{
    return t && (t->kind == TY_INT || t->kind == TY_FLOAT);
}

const char *type_to_string(const Type *t)
{
    if (!t)
        return "<null>";
    switch (t->kind) {
    case TY_INT:   return "int";
    case TY_FLOAT: return "float";
    case TY_BOOL:  return "bool";
    case TY_ERROR: return "<error>";
    }
    return "<unknown>";
}

/* ------------------------------------------------------------------ */
/* ErrorList                                                           */
/* ------------------------------------------------------------------ */
ErrorList g_errors = { .count = 0, .phase_counts = {0, 0, 0} };

static const char *phase_display_name(ErrorPhase p)
{
    switch (p) {
    case PHASE_LEXICAL:  return "Lexical";
    case PHASE_SYNTAX:   return "Syntax";
    case PHASE_SEMANTIC: return "Semantic";
    default:             return "Semantic";
    }
}

const char *error_phase_json_name(ErrorPhase p)
{
    switch (p) {
    case PHASE_LEXICAL:  return "lexical";
    case PHASE_SYNTAX:   return "syntax";
    case PHASE_SEMANTIC: return "semantic";
    default:             return "semantic";
    }
}

void errors_reset(void)
{
    int i;
    for (i = 0; i < g_errors.count; i++)
        free(g_errors.items[i].message);
    g_errors.count = 0;
    g_errors.phase_counts[PHASE_LEXICAL] = 0;
    g_errors.phase_counts[PHASE_SYNTAX] = 0;
    g_errors.phase_counts[PHASE_SEMANTIC] = 0;
}

void error_report(ErrorPhase phase, int line, const char *fmt, ...)
{
    char buf[512];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);

    if (g_errors.count < MAX_ERRORS) {
        CompileError *e = &g_errors.items[g_errors.count++];
        e->phase = phase;
        e->line = line;
        e->message = xstrdup(buf);
    }
    g_errors.phase_counts[phase]++;

    if (!g_json_mode) {
        if (line > 0)
            printf("%s error at line %d: %s\n",
                   phase_display_name(phase), line, buf);
        else
            printf("%s error: %s\n", phase_display_name(phase), buf);
    }
}

int error_count(ErrorPhase phase)
{
    return g_errors.phase_counts[phase];
}

int error_total(void)
{
    return g_errors.phase_counts[PHASE_LEXICAL] +
           g_errors.phase_counts[PHASE_SYNTAX] +
           g_errors.phase_counts[PHASE_SEMANTIC];
}

int errors_length(void)
{
    return g_errors.count;
}

const CompileError *error_at(int idx)
{
    return (idx >= 0 && idx < g_errors.count) ? &g_errors.items[idx] : NULL;
}

/* ------------------------------------------------------------------ */
/* String buffer                                                       */
/* ------------------------------------------------------------------ */
static void sb_grow(StrBuf *sb, size_t extra)
{
    size_t need = sb->len + extra + 1;
    if (need <= sb->cap)
        return;
    while (sb->cap < need)
        sb->cap = sb->cap ? sb->cap * 2 : 256;
    sb->data = (char *)realloc(sb->data, sb->cap);
    if (!sb->data) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
}

void sb_init(StrBuf *sb)
{
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
    sb_grow(sb, 0);
    sb->data[0] = '\0';
}

void sb_append(StrBuf *sb, const char *s)
{
    size_t n = strlen(s);
    sb_grow(sb, n);
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
}

void sb_append_char(StrBuf *sb, char c)
{
    sb_grow(sb, 1);
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
}

void sb_appendf(StrBuf *sb, const char *fmt, ...)
{
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    sb_append(sb, tmp);
}

void sb_free(StrBuf *sb)
{
    free(sb->data);
    sb->data = NULL;
    sb->len = sb->cap = 0;
}

/* ------------------------------------------------------------------ */
/* String list                                                         */
/* ------------------------------------------------------------------ */
void sl_init(StrList *sl)
{
    sl->items = NULL;
    sl->count = 0;
    sl->cap = 0;
}

void sl_push(StrList *sl, const char *line)
{
    if (sl->count == sl->cap) {
        sl->cap = sl->cap ? sl->cap * 2 : 32;
        sl->items = (char **)realloc(sl->items, sizeof(char *) * sl->cap);
        if (!sl->items) {
            fprintf(stderr, "fatal: out of memory\n");
            exit(1);
        }
    }
    sl->items[sl->count++] = xstrdup(line);
}

void sl_reset(StrList *sl)
{
    int i;
    for (i = 0; i < sl->count; i++)
        free(sl->items[i]);
    sl->count = 0;
}

void sl_free(StrList *sl)
{
    sl_reset(sl);
    free(sl->items);
    sl->items = NULL;
    sl->cap = 0;
}

/* ------------------------------------------------------------------ */
/* JSON escaping                                                       */
/* ------------------------------------------------------------------ */
void json_escape_append(StrBuf *sb, const char *s)
{
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        switch (c) {
        case '"':  sb_append(sb, "\\\""); break;
        case '\\': sb_append(sb, "\\\\"); break;
        case '\n': sb_append(sb, "\\n");  break;
        case '\r': sb_append(sb, "\\r");  break;
        case '\t': sb_append(sb, "\\t");  break;
        default:
            if (c < 0x20)
                sb_appendf(sb, "\\u%04x", c);
            else
                sb_append_char(sb, (char)c);
            break;
        }
    }
}
