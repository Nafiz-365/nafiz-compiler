/*
 * main.c - CLI driver for the Nafiz-365 (.nkt) compiler & Bytecode VM.
 *
 * Usage:
 *   ./compiler <file.nkt>           compile and execute (prints program output)
 *   ./compiler --emit <file.nkt>    print AST, Bytecode, and program output
 *   ./compiler --json <file.nkt>    emit structured JSON for the Web IDE:
 *       {
 *         "success":      bool,
 *         "errors":       [ { "phase", "line", "message" }, ... ],
 *         "ast":          string,
 *         "symbol_table": [ { "name", "type", "scope", "line_declared" } ],
 *         "tac":          [ string, ... ],
 *         "output":       string
 *       }
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast/ast.h"
#include "codegen/bytecode.h"
#include "common.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/semantic.h"
#include "vm/vm.h"

static char *read_entire_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    long size;
    char *buf;
    size_t n;

    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    rewind(f);

    buf = (char *)malloc((size_t)size + 1);
    if (!buf) {
        fclose(f);
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    n = fread(buf, 1, (size_t)size, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static void emit_json(int success, const char *ast_text,
                      const BytecodeProgram *prog, const char *output_text)
{
    StrBuf sb;
    int i, n;

    sb_init(&sb);
    sb_append(&sb, "{\n");
    sb_appendf(&sb, "  \"success\": %s,\n", success ? "true" : "false");

    /* errors */
    n = errors_length();
    if (n == 0) {
        sb_append(&sb, "  \"errors\": [],\n");
    } else {
        sb_append(&sb, "  \"errors\": [\n");
        for (i = 0; i < n; i++) {
            const CompileError *e = error_at(i);
            sb_append(&sb, "    {\"phase\": \"");
            sb_append(&sb, error_phase_json_name(e->phase));
            sb_appendf(&sb, "\", \"line\": %d, \"message\": \"", e->line);
            json_escape_append(&sb, e->message ? e->message : "");
            sb_append(&sb, "\"}");
            sb_append(&sb, (i + 1 < n) ? ",\n" : "\n");
        }
        sb_append(&sb, "  ],\n");
    }

    /* ast */
    sb_append(&sb, "  \"ast\": \"");
    json_escape_append(&sb, ast_text ? ast_text : "");
    sb_append(&sb, "\",\n");

    /* symbol_table */
    n = sem_symbol_count();
    if (n == 0) {
        sb_append(&sb, "  \"symbol_table\": [],\n");
    } else {
        sb_append(&sb, "  \"symbol_table\": [\n");
        for (i = 0; i < n; i++) {
            const SemSymbol *s = sem_symbol_at(i);
            sb_append(&sb, "    {\"name\": \"");
            json_escape_append(&sb, s->name);
            sb_append(&sb, "\", \"type\": \"");
            json_escape_append(&sb, s->type);
            sb_appendf(&sb, "\", \"scope\": %d, \"line_declared\": %d}",
                       s->scope, s->line);
            sb_append(&sb, (i + 1 < n) ? ",\n" : "\n");
        }
        sb_append(&sb, "  ],\n");
    }

    /* tac / bytecode disassembly */
    n = prog ? prog->disasm.count : 0;
    if (n == 0) {
        sb_append(&sb, "  \"tac\": [],\n");
    } else {
        sb_append(&sb, "  \"tac\": [\n");
        for (i = 0; i < n; i++) {
            sb_append(&sb, "    \"");
            json_escape_append(&sb, prog->disasm.items[i]);
            sb_append(&sb, "\"");
            sb_append(&sb, (i + 1 < n) ? ",\n" : "\n");
        }
        sb_append(&sb, "  ],\n");
    }

    /* output */
    sb_append(&sb, "  \"output\": \"");
    json_escape_append(&sb, output_text ? output_text : "");
    sb_append(&sb, "\"\n");

    sb_append(&sb, "}\n");
    fputs(sb.data, stdout);
    sb_free(&sb);
}

int main(int argc, char **argv)
{
    const char *path = NULL;
    int emit_mode = 0;
    int i;
    char *source;
    TokenList tokens;
    Node *ast = NULL;
    StrBuf ast_sb, vm_out;
    BytecodeProgram prog;
    int has_prog = 0;
    int exit_code = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--json") == 0) {
            g_json_mode = 1;
        } else if (strcmp(argv[i], "--emit") == 0) {
            emit_mode = 1;
        } else if (!path) {
            path = argv[i];
        } else {
            fprintf(stderr, "usage: %s [--json|--emit] <file.nkt>\n", argv[0]);
            return 2;
        }
    }
    if (!path) {
        fprintf(stderr, "usage: %s [--json|--emit] <file.nkt>\n", argv[0]);
        return 2;
    }

    source = read_entire_file(path);
    if (!source) {
        fprintf(stderr, "error: cannot open '%s'\n", path);
        return 2;
    }

    errors_reset();
    sb_init(&ast_sb);
    sb_init(&vm_out);
    memset(&prog, 0, sizeof(prog));

    /* Phase 1: Lexical analysis */
    lex_tokenize(source, &tokens);

    /* Phase 2: Parsing */
    ast = parse_tokens(&tokens);
    token_list_free(&tokens);

    if (error_count(PHASE_SYNTAX) > 0) {
        exit_code = 1;
        goto finish;
    }

    ast_format_tree(ast, &ast_sb);

    /* Phase 3: Semantic analysis & type inference */
    semantic_analyze(ast);
    if (error_count(PHASE_LEXICAL) > 0 || error_count(PHASE_SEMANTIC) > 0) {
        exit_code = 1;
        goto finish;
    }

    /* Phase 4: Bytecode compilation */
    bytecode_compile(ast, &prog);
    has_prog = 1;

    /* Phase 5: VM Execution */
    if (!vm_execute(&prog, &vm_out)) {
        exit_code = 1;
    }

finish:
    if (g_json_mode) {
        emit_json(exit_code == 0, ast_sb.data, has_prog ? &prog : NULL, vm_out.data);
    } else {
        if (emit_mode && ast_sb.len > 0) {
            printf("== AST ==\n%s", ast_sb.data);
        }
        if (emit_mode && has_prog) {
            printf("== BYTECODE ==\n");
            for (i = 0; i < prog.disasm.count; i++)
                printf("%s\n", prog.disasm.items[i]);
        }
        if (vm_out.len > 0) {
            if (emit_mode) printf("== OUTPUT ==\n");
            fputs(vm_out.data, stdout);
        }
        if (exit_code != 0) {
            printf("Compilation/Execution failed: %d error(s) "
                   "[lexical: %d, syntax: %d, semantic: %d, runtime: %d]\n",
                   error_total(),
                   error_count(PHASE_LEXICAL),
                   error_count(PHASE_SYNTAX),
                   error_count(PHASE_SEMANTIC),
                   error_count(PHASE_RUNTIME));
        }
    }

    if (has_prog) bytecode_free(&prog);
    sb_free(&vm_out);
    sb_free(&ast_sb);
    sem_symbols_clear();
    ast_free(ast);
    types_reset();
    free(source);
    return exit_code;
}
