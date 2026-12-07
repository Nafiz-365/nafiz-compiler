/*
 * common.h - shared utilities for all compiler phases:
 *
 *  1. A structured error list.  Every phase reports problems through
 *     error_report(); each entry records { phase, line, message }.
 *     In human mode the message is printed immediately (so the CLI
 *     output keeps its familiar look); in --json mode nothing is
 *     printed and the driver serialises the list into the JSON reply.
 *
 *  2. StrBuf  - a growable string buffer (used to build the AST dump
 *               and the whole JSON document).
 *
 *  3. StrList - a growable list of strings (used for TAC lines).
 *
 *  4. json_escape_append() - RFC-8259 string escaping for the JSON
 *               output produced by main.c.
 */
#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>

/* ------------------------------------------------------------------ */
/* Output mode: 0 = human readable (default), 1 = --json               */
/* ------------------------------------------------------------------ */
extern int g_json_mode;

/* ------------------------------------------------------------------ */
/* Structured compile errors                                           */
/* ------------------------------------------------------------------ */
typedef enum {
    PHASE_LEXICAL,
    PHASE_SYNTAX,
    PHASE_SEMANTIC
} ErrorPhase;

typedef struct {
    ErrorPhase phase;
    int line;            /* source line (0 if not applicable)          */
    char *message;       /* heap copy, owned by the error list         */
} CompileError;

/* Clear the list (called once per run, before parsing). */
void errors_reset(void);

/* Record one error.  In human mode it is ALSO printed right away as
 *   "Lexical error at line N: message"
 * (the exact format the original CLI used). */
void error_report(ErrorPhase phase, int line, const char *fmt, ...);

int error_count(ErrorPhase phase);     /* how many errors in a phase   */
int error_total(void);                 /* all phases                   */
int errors_length(void);               /* number of stored entries     */
const CompileError *error_at(int idx); /* entry by index               */

/* JSON spelling of a phase: "lexical" | "syntax" | "semantic"         */
const char *error_phase_json_name(ErrorPhase phase);

/* ------------------------------------------------------------------ */
/* String buffer                                                       */
/* ------------------------------------------------------------------ */
typedef struct {
    char *data;         /* NUL-terminated, valid when len > 0          */
    size_t len;
    size_t cap;
} StrBuf;

void sb_init(StrBuf *sb);
void sb_append(StrBuf *sb, const char *s);
void sb_appendf(StrBuf *sb, const char *fmt, ...);
void sb_append_char(StrBuf *sb, char c);
void sb_free(StrBuf *sb);

/* ------------------------------------------------------------------ */
/* String list                                                         */
/* ------------------------------------------------------------------ */
typedef struct {
    char **items;       /* each element is heap-allocated              */
    int count;
    int cap;
} StrList;

void sl_init(StrList *sl);
void sl_push(StrList *sl, const char *line);  /* copies the string    */
void sl_reset(StrList *sl);                   /* frees items, keeps the list usable */
void sl_free(StrList *sl);

/* ------------------------------------------------------------------ */
/* JSON helpers                                                        */
/* ------------------------------------------------------------------ */

/* Append `s` to `sb` with JSON string escaping (no surrounding quotes). */
void json_escape_append(StrBuf *sb, const char *s);

#endif /* COMMON_H */
