/*
 * common.c - implementation of the shared utilities (see common.h).
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/common.h"

int g_json_mode = 0;

/* ------------------------------------------------------------------ */
/* Error list                                                          */
/* ------------------------------------------------------------------ */

#define MAX_ERRORS 512

static CompileError g_errors[MAX_ERRORS];
static int g_error_len = 0;
static int g_counts[3];     /* indexed by ErrorPhase */

/* Words used for the human-readable prefix. */
static const char *phase_display_name(ErrorPhase p)
{
    switch (p) {
    case PHASE_LEXICAL:  return "Lexical";
    case PHASE_SYNTAX:   return "Syntax";
    default:             return "Semantic";
    }
}

const char *error_phase_json_name(ErrorPhase p)
{
    switch (p) {
    case PHASE_LEXICAL:  return "lexical";
    case PHASE_SYNTAX:   return "syntax";
    default:             return "semantic";
    }
}

void errors_reset(void)
{
    int i;
    for (i = 0; i < g_error_len; i++)
        free(g_errors[i].message);
    g_error_len = 0;
    g_counts[PHASE_LEXICAL] = g_counts[PHASE_SYNTAX] = g_counts[PHASE_SEMANTIC] = 0;
}

void error_report(ErrorPhase phase, int line, const char *fmt, ...)
{
    char buf[512];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);

    if (g_error_len < MAX_ERRORS) {
        CompileError *e = &g_errors[g_error_len++];
        e->phase = phase;
        e->line = line;
        e->message = malloc(strlen(buf) + 1);
        if (e->message)
            strcpy(e->message, buf);
    }
    g_counts[phase]++;

    /* Human mode: print immediately, exactly like the original CLI. */
    if (!g_json_mode)
        printf("%s error at line %d: %s\n",
               phase_display_name(phase), line, buf);
}

int error_count(ErrorPhase phase)
{
    return g_counts[phase];
}

int error_total(void)
{
    return g_counts[PHASE_LEXICAL] + g_counts[PHASE_SYNTAX] +
           g_counts[PHASE_SEMANTIC];
}

int errors_length(void)
{
    return g_error_len;
}

const CompileError *error_at(int idx)
{
    return (idx >= 0 && idx < g_error_len) ? &g_errors[idx] : NULL;
}

/* ------------------------------------------------------------------ */
/* String buffer                                                       */
/* ------------------------------------------------------------------ */

static void sb_grow(StrBuf *sb, size_t extra)
{
    size_t need = sb->len + extra + 1;      /* +1 for the NUL */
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
    sb_grow(sb, 0);                    /* allocate the first block */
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
    sl->items[sl->count] = (char *)malloc(strlen(line) + 1);
    if (!sl->items[sl->count]) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    strcpy(sl->items[sl->count], line);
    sl->count++;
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
                sb_appendf(sb, "\\u%04x", c);   /* other control chars */
            else
                sb_append_char(sb, (char)c);
            break;
        }
    }
}
