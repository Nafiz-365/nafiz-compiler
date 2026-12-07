/*
 * common.h - Shared type system, ErrorList, string utilities, and JSON helpers
 *            for the Nafiz-365 compiler & bytecode VM.
 */
#ifndef COMMON_H
#define COMMON_H

#include <stdbool.h>
#include <stddef.h>

/* ------------------------------------------------------------------ */
/* Output / CLI mode                                                   */
/* ------------------------------------------------------------------ */
extern int g_json_mode;

/* ------------------------------------------------------------------ */
/* Nafiz-365 Static Type System                                           */
/* ------------------------------------------------------------------ */
typedef enum {
    TY_INT,
    TY_FLOAT,
    TY_BOOL,
    TY_STR,
    TY_VOID,
    TY_ARRAY,
    TY_STRUCT,
    TY_ERROR
} TypeKind;

typedef struct Type {
    TypeKind kind;
    struct Type *elem;   /* element type when kind == TY_ARRAY */
    char *struct_name;   /* struct name when kind == TY_STRUCT */
} Type;

/* Type pool & constructors (freed at end of compilation via types_reset). */
void  types_reset(void);
Type *type_prim(TypeKind kind);
Type *type_array(Type *elem);
Type *type_struct(const char *name);

bool        type_equals(const Type *a, const Type *b);
bool        type_is_numeric(const Type *t);
const char *type_to_string(const Type *t); /* returns pointer to static/pooled buf */

/* ------------------------------------------------------------------ */
/* Structured Compile & Runtime Errors                                 */
/* ------------------------------------------------------------------ */
#define MAX_ERRORS 512

typedef enum {
    PHASE_LEXICAL,
    PHASE_SYNTAX,
    PHASE_SEMANTIC,
    PHASE_RUNTIME
} ErrorPhase;

typedef struct {
    ErrorPhase phase;
    int line;
    char *message;
} CompileError;

typedef struct {
    CompileError items[MAX_ERRORS];
    int count;
    int phase_counts[4]; /* indexed by ErrorPhase */
} ErrorList;

extern ErrorList g_errors;

void errors_reset(void);
void error_report(ErrorPhase phase, int line, const char *fmt, ...);

int error_count(ErrorPhase phase);
int error_total(void);
int errors_length(void);
const CompileError *error_at(int idx);
const char *error_phase_json_name(ErrorPhase phase);

/* ------------------------------------------------------------------ */
/* String buffer                                                       */
/* ------------------------------------------------------------------ */
typedef struct {
    char *data;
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
    char **items;
    int count;
    int cap;
} StrList;

void sl_init(StrList *sl);
void sl_push(StrList *sl, const char *line);
void sl_reset(StrList *sl);
void sl_free(StrList *sl);

/* ------------------------------------------------------------------ */
/* Memory & JSON helpers                                               */
/* ------------------------------------------------------------------ */
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);
void  json_escape_append(StrBuf *sb, const char *s);

#endif /* COMMON_H */
