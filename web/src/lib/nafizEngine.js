/**
 * nafizEngine.js — Pure JavaScript Nafiz-365 compiler & Bytecode VM fallback.
 *
 * Used automatically by `/api/compile` on serverless platforms (such as Vercel)
 * where GCC / native `../compiler` is unavailable. Produces the exact JSON
 * shape `{ success, errors, ast, symbol_table, tac, output }`.
 */

const MAX_INDENT_DEPTH = 128;
const MAX_STEPS = 1000000;
const FRAMES_MAX = 256;

const BUILTINS = new Set([
    "print",
    "len",
    "push",
    "pop",
    "str",
    "int",
    "float",
]);

function typePrim(kind) {
    return { kind, elem: null, structName: null };
}
function typeArray(elem) {
    if (!elem || elem.kind === "error") return typePrim("error");
    return { kind: "array", elem, structName: null };
}
function typeStruct(name) {
    return { kind: "struct", elem: null, structName: name };
}
function typeToString(t) {
    if (!t) return "<null>";
    if (t.kind === "array") return `${typeToString(t.elem)}[]`;
    if (t.kind === "struct") return t.structName;
    if (t.kind === "error") return "<error>";
    return t.kind;
}
function typeEquals(a, b) {
    if (!a || !b || a.kind !== b.kind) return false;
    if (a.kind === "array") return typeEquals(a.elem, b.elem);
    if (a.kind === "struct") return a.structName === b.structName;
    return true;
}
function isNumeric(t) {
    return t && (t.kind === "int" || t.kind === "float");
}

/* ================================================================== */
/* 1. Indentation-Aware Lexer                                         */
/* ================================================================== */
const KEYWORDS = new Set([
    "let",
    "fn",
    "struct",
    "return",
    "if",
    "elif",
    "else",
    "while",
    "for",
    "in",
    "break",
    "continue",
    "int",
    "float",
    "bool",
    "str",
    "void",
    "and",
    "or",
    "not",
]);

function tokenize(source, errors) {
    const tokens = [];
    let i = 0;
    let line = 1;
    let parenDepth = 0;
    let atLineStart = true;
    let lineHasTokens = false;
    const indentStack = [0];

    const emit = (kind, lexeme, extra = {}) => {
        tokens.push({ kind, line, lexeme, ...extra });
    };

    while (i < source.length) {
        if (atLineStart) {
            let spaces = 0;
            let q = i;
            while (
                q < source.length &&
                (source[q] === " " || source[q] === "\t")
            ) {
                spaces += source[q] === "\t" ? 4 : 1;
                q++;
            }
            if (
                q < source.length &&
                (source[q] === "\r" || source[q] === "\n")
            ) {
                i = q;
                if (source[i] === "\r") i++;
                if (source[i] === "\n") {
                    i++;
                    line++;
                }
                continue;
            }
            if (
                source[q] === "#" ||
                (source[q] === "/" && source[q + 1] === "/")
            ) {
                i = q;
                while (i < source.length && source[i] !== "\n") i++;
                continue;
            }
            if (source[q] === "/" && source[q + 1] === "*") {
                const startLine = line;
                i = q + 2;
                while (
                    i < source.length &&
                    !(source[i] === "*" && source[i + 1] === "/")
                ) {
                    if (source[i] === "\n") line++;
                    i++;
                }
                if (i < source.length) i += 2;
                else
                    errors.push({
                        phase: "lexical",
                        line: startLine,
                        message: "unterminated block comment",
                    });
                continue;
            }
            if (q >= source.length) {
                i = q;
                break;
            }

            i = q;
            atLineStart = false;

            if (parenDepth === 0) {
                const cur = indentStack[indentStack.length - 1];
                if (spaces > cur) {
                    if (indentStack.length >= MAX_INDENT_DEPTH) {
                        errors.push({
                            phase: "lexical",
                            line,
                            message: "maximum indentation depth exceeded",
                        });
                    } else {
                        indentStack.push(spaces);
                        emit("INDENT", "<INDENT>");
                    }
                } else if (spaces < cur) {
                    while (
                        indentStack.length > 1 &&
                        indentStack[indentStack.length - 1] > spaces
                    ) {
                        indentStack.pop();
                        emit("DEDENT", "<DEDENT>");
                    }
                    if (indentStack[indentStack.length - 1] !== spaces) {
                        errors.push({
                            phase: "lexical",
                            line,
                            message: `inconsistent indentation (got ${spaces} spaces, expected ${indentStack[indentStack.length - 1]})`,
                        });
                    }
                }
            }
        }

        const ch = source[i];
        if (ch === " " || ch === "\t" || ch === "\r") {
            i++;
            continue;
        }
        if (ch === "\n") {
            if (parenDepth === 0 && lineHasTokens) {
                emit("NEWLINE", "<NEWLINE>");
                lineHasTokens = false;
            }
            i++;
            line++;
            atLineStart = true;
            continue;
        }
        if (ch === "#" || (ch === "/" && source[i + 1] === "/")) {
            while (i < source.length && source[i] !== "\n") i++;
            continue;
        }
        if (ch === "/" && source[i + 1] === "*") {
            const startLine = line;
            i += 2;
            while (
                i < source.length &&
                !(source[i] === "*" && source[i + 1] === "/")
            ) {
                if (source[i] === "\n") line++;
                i++;
            }
            if (i < source.length) i += 2;
            else
                errors.push({
                    phase: "lexical",
                    line: startLine,
                    message: "unterminated block comment",
                });
            continue;
        }

        lineHasTokens = true;

        if (ch === '"') {
            const startLine = line;
            let str = "";
            let closed = false;
            i++;
            while (i < source.length && source[i] !== "\n") {
                if (source[i] === '"') {
                    closed = true;
                    i++;
                    break;
                }
                if (source[i] === "\\") {
                    i++;
                    const esc = source[i];
                    if (esc === "n") str += "\n";
                    else if (esc === "t") str += "\t";
                    else if (esc === "r") str += "\r";
                    else if (esc === "\\") str += "\\";
                    else if (esc === '"') str += '"';
                    else if (esc === "0") str += "\0";
                    else if (esc !== undefined) {
                        errors.push({
                            phase: "lexical",
                            line,
                            message: `unknown escape sequence '\\${esc}'`,
                        });
                        str += esc;
                    }
                    if (i < source.length) i++;
                } else {
                    str += source[i++];
                }
            }
            if (!closed) {
                errors.push({
                    phase: "lexical",
                    line: startLine,
                    message: "unterminated string literal",
                });
            }
            emit("STR_LIT", str);
            continue;
        }

        if (/[0-9]/.test(ch)) {
            const start = i;
            while (i < source.length && /[0-9]/.test(source[i])) i++;
            if (source[i] === "." && /[0-9]/.test(source[i + 1] || "")) {
                i++;
                while (i < source.length && /[0-9]/.test(source[i])) i++;
                const raw = source.slice(start, i);
                emit("FLOAT_LIT", raw, { floatVal: parseFloat(raw) });
            } else {
                const raw = source.slice(start, i);
                emit("INT_LIT", raw, { intVal: parseInt(raw, 10) });
            }
            continue;
        }

        if (/[a-zA-Z_]/.test(ch)) {
            const start = i;
            while (i < source.length && /[a-zA-Z0-9_]/.test(source[i])) i++;
            const word = source.slice(start, i);
            if (word === "true") emit("BOOL_LIT", word, { boolVal: true });
            else if (word === "false")
                emit("BOOL_LIT", word, { boolVal: false });
            else if (KEYWORDS.has(word)) emit(word.toUpperCase(), word);
            else emit("ID", word);
            continue;
        }

        const two = source.slice(i, i + 2);
        const twoMap = {
            "==": "EQ",
            "!=": "NE",
            "<=": "LE",
            ">=": "GE",
            "&&": "ANDAND",
            "||": "OROR",
            "->": "ARROW",
            "..": "DOTDOT",
        };
        if (twoMap[two]) {
            emit(twoMap[two], two);
            i += 2;
            continue;
        }

        const oneMap = {
            "+": "PLUS",
            "-": "MINUS",
            "*": "STAR",
            "/": "SLASH",
            "%": "PERCENT",
            "<": "LT",
            ">": "GT",
            "!": "BANG",
            "=": "ASSIGN",
            ":": "COLON",
            ",": "COMMA",
            ".": "DOT",
            "(": "LPAREN",
            ")": "RPAREN",
            "[": "LBRACKET",
            "]": "RBRACKET",
        };
        if (oneMap[ch]) {
            if (ch === "(" || ch === "[") parenDepth++;
            if ((ch === ")" || ch === "]") && parenDepth > 0) parenDepth--;
            emit(oneMap[ch], ch);
            i++;
            continue;
        }

        errors.push({
            phase: "lexical",
            line,
            message: `invalid character '${ch}'`,
        });
        i++;
    }

    if (lineHasTokens) emit("NEWLINE", "<NEWLINE>");
    while (indentStack.length > 1) {
        indentStack.pop();
        emit("DEDENT", "<DEDENT>");
    }
    emit("EOF", "<EOF>");
    return tokens;
}

/* ================================================================== */
/* 2. Recursive-Descent + Pratt Parser                                */
/* ================================================================== */
function tokenLabel(kind) {
    const map = {
        EOF: "end of file",
        NEWLINE: "newline",
        INDENT: "indent",
        DEDENT: "dedent",
        ID: "identifier",
        INT_LIT: "integer",
        FLOAT_LIT: "float",
        BOOL_LIT: "boolean",
        STR_LIT: "string",
        LET: "'let'",
        FN: "'fn'",
        STRUCT: "'struct'",
        RETURN: "'return'",
        IF: "'if'",
        ELIF: "'elif'",
        ELSE: "'else'",
        WHILE: "'while'",
        FOR: "'for'",
        IN: "'in'",
        BREAK: "'break'",
        CONTINUE: "'continue'",
        INT: "'int'",
        FLOAT: "'float'",
        BOOL: "'bool'",
        STR: "'str'",
        VOID: "'void'",
        AND: "'and'",
        OR: "'or'",
        NOT: "'not'",
        PLUS: "'+'",
        MINUS: "'-'",
        STAR: "'*'",
        SLASH: "'/'",
        PERCENT: "'%'",
        EQ: "'=='",
        NE: "'!='",
        LT: "'<'",
        GT: "'>'",
        LE: "'<='",
        GE: "'>='",
        ANDAND: "'&&'",
        OROR: "'||'",
        BANG: "'!'",
        ASSIGN: "'='",
        ARROW: "'->'",
        DOTDOT: "'..'",
        LPAREN: "'('",
        RPAREN: "')'",
        LBRACKET: "'['",
        RBRACKET: "']'",
        COLON: "':'",
        COMMA: "','",
        DOT: "'.'",
    };
    return map[kind] || kind.toLowerCase();
}

function parseTokens(tokens, errors) {
    let pos = 0;
    let panic = false;

    const peek = () => tokens[Math.min(pos, tokens.length - 1)];
    const advance = () => {
        const t = peek();
        if (t.kind !== "EOF") pos++;
        return t;
    };
    const check = (k) => peek().kind === k;
    const match = (k) => {
        if (check(k)) {
            advance();
            return true;
        }
        return false;
    };
    const syntaxErr = (line, msg) => {
        if (panic) return;
        panic = true;
        errors.push({ phase: "syntax", line, message: msg });
    };
    const expect = (k, ctx = "") => {
        if (check(k)) {
            advance();
            return true;
        }
        syntaxErr(
            peek().line,
            `expected ${tokenLabel(k)}${ctx ? " " + ctx : ""}, got ${tokenLabel(peek().kind)}`,
        );
        return false;
    };
    const syncLine = () => {
        panic = false;
        while (!check("EOF") && !check("NEWLINE") && !check("DEDENT"))
            advance();
        if (check("NEWLINE")) advance();
    };
    const skipNewlines = () => {
        while (match("NEWLINE")) {}
    };

    function parseType() {
        const tok = peek();
        let t;
        if (match("INT")) t = typePrim("int");
        else if (match("FLOAT")) t = typePrim("float");
        else if (match("BOOL")) t = typePrim("bool");
        else if (match("STR")) t = typePrim("str");
        else if (match("VOID")) t = typePrim("void");
        else if (match("ID")) t = typeStruct(tok.lexeme);
        else {
            syntaxErr(
                tok.line,
                `expected type name, got ${tokenLabel(tok.kind)}`,
            );
            return typePrim("error");
        }
        while (match("LBRACKET")) {
            expect("RBRACKET", "after '[' in array type");
            t = typeArray(t);
        }
        return t;
    }

    function precOf(k) {
        if (k === "OR" || k === "OROR") return 1;
        if (k === "AND" || k === "ANDAND") return 2;
        if (k === "EQ" || k === "NE") return 3;
        if (k === "LT" || k === "GT" || k === "LE" || k === "GE") return 4;
        if (k === "DOTDOT") return 5;
        if (k === "PLUS" || k === "MINUS") return 6;
        if (k === "STAR" || k === "SLASH" || k === "PERCENT") return 7;
        return 0;
    }

    function parsePrimary() {
        const tok = peek();
        if (match("INT_LIT"))
            return { kind: "IntLit", line: tok.line, intVal: tok.intVal };
        if (match("FLOAT_LIT"))
            return { kind: "FloatLit", line: tok.line, floatVal: tok.floatVal };
        if (match("BOOL_LIT"))
            return { kind: "BoolLit", line: tok.line, boolVal: tok.boolVal };
        if (match("STR_LIT"))
            return { kind: "StrLit", line: tok.line, strVal: tok.lexeme };
        if (match("ID"))
            return { kind: "VarRef", line: tok.line, name: tok.lexeme };
        if (match("LPAREN")) {
            const inner = parseExpr();
            expect("RPAREN", "after parenthesized expression");
            return inner;
        }
        if (match("LBRACKET")) {
            const items = [];
            if (!check("RBRACKET")) {
                do {
                    items.push(parseExpr());
                } while (match("COMMA"));
            }
            expect("RBRACKET", "to close array literal");
            return { kind: "ArrayLit", line: tok.line, items };
        }
        if (match("MINUS"))
            return {
                kind: "UnOp",
                line: tok.line,
                op: "-",
                left: parseExprPrec(8),
            };
        if (match("NOT") || match("BANG"))
            return {
                kind: "UnOp",
                line: tok.line,
                op: "not",
                left: parseExprPrec(8),
            };
        syntaxErr(tok.line, `unexpected ${tokenLabel(tok.kind)} in expression`);
        return null;
    }

    function parsePostfix() {
        let left = parsePrimary();
        if (!left) return null;
        while (true) {
            if (match("LPAREN")) {
                if (left.kind !== "VarRef") {
                    syntaxErr(
                        left.line,
                        "only named functions/structs can be called",
                    );
                    return left;
                }
                const args = [];
                if (!check("RPAREN")) {
                    do {
                        args.push(parseExpr());
                    } while (match("COMMA"));
                }
                expect("RPAREN", "after function arguments");
                left = {
                    kind: "Call",
                    line: left.line,
                    name: left.name,
                    items: args,
                };
            } else if (match("LBRACKET")) {
                const line = peek().line;
                const idx = parseExpr();
                expect("RBRACKET", "after index expression");
                left = { kind: "Index", line, left, right: idx };
            } else if (match("DOT")) {
                const fld = peek();
                if (!expect("ID", "after '.'")) return left;
                left = {
                    kind: "Field",
                    line: fld.line,
                    left,
                    name: fld.lexeme,
                };
            } else {
                break;
            }
        }
        return left;
    }

    function parseExprPrec(minPrec) {
        let left = parsePostfix();
        if (!left) return null;
        while (true) {
            const op = peek();
            const prec = precOf(op.kind);
            if (prec < minPrec) break;
            advance();
            const right = parseExprPrec(prec + 1);
            if (op.kind === "DOTDOT") {
                left = { kind: "Range", line: op.line, left, right };
            } else {
                const opStr =
                    op.kind === "ANDAND"
                        ? "and"
                        : op.kind === "OROR"
                          ? "or"
                          : op.lexeme;
                left = { kind: "BinOp", line: op.line, op: opStr, left, right };
            }
        }
        return left;
    }

    function parseExpr() {
        return parseExprPrec(1);
    }

    function parseBlock(line) {
        const items = [];
        expect("COLON", "before indented block");
        expect("NEWLINE", "after ':'");
        expect("INDENT", "for indented block");
        while (!check("DEDENT") && !check("EOF")) {
            skipNewlines();
            if (check("DEDENT") || check("EOF")) break;
            const st = parseStmt();
            if (st) items.push(st);
            if (panic) syncLine();
        }
        expect("DEDENT", "at end of block");
        return { kind: "Block", line, items };
    }

    function parseIfChain(line) {
        const cond = parseExpr();
        const thenB = parseBlock(line);
        let elseB = null;
        skipNewlines();
        if (check("ELIF")) {
            const et = advance();
            elseB = parseIfChain(et.line);
        } else if (match("ELSE")) {
            elseB = parseBlock(peek().line);
        }
        return { kind: "If", line, cond, thenB, elseB };
    }

    function parseStmt() {
        const tok = peek();
        if (match("LET")) {
            const id = peek();
            if (!expect("ID", "after 'let'")) return null;
            let declType = null;
            if (match("COLON")) declType = parseType();
            expect("ASSIGN", "in 'let' declaration");
            const init = parseExpr();
            if (!check("EOF") && !check("DEDENT"))
                expect("NEWLINE", "after variable declaration");
            return {
                kind: "VarDecl",
                line: tok.line,
                name: id.lexeme,
                declType,
                init,
            };
        }
        if (match("FN")) {
            const id = peek();
            if (!expect("ID", "after 'fn'")) return null;
            const params = [];
            expect("LPAREN", "after function name");
            if (!check("RPAREN")) {
                do {
                    const pname = peek();
                    if (!expect("ID", "for parameter name")) break;
                    expect("COLON", "before parameter type");
                    const ptype = parseType();
                    params.push({ name: pname.lexeme, type: ptype });
                } while (match("COMMA"));
            }
            expect("RPAREN", "after parameters");
            let retType = typePrim("void");
            if (match("ARROW")) retType = parseType();
            const body = parseBlock(tok.line);
            return {
                kind: "FnDecl",
                line: tok.line,
                name: id.lexeme,
                params,
                retType,
                body,
            };
        }
        if (match("STRUCT")) {
            const id = peek();
            if (!expect("ID", "after 'struct'")) return null;
            expect("COLON", "after struct name");
            expect("NEWLINE", "after ':'");
            expect("INDENT", "for struct fields");
            const params = [];
            while (!check("DEDENT") && !check("EOF")) {
                skipNewlines();
                if (check("DEDENT") || check("EOF")) break;
                const fname = peek();
                if (!expect("ID", "for struct field name")) {
                    syncLine();
                    continue;
                }
                expect("COLON", "before field type");
                const ftype = parseType();
                params.push({ name: fname.lexeme, type: ftype });
                if (!check("EOF") && !check("DEDENT"))
                    expect("NEWLINE", "after struct field");
            }
            expect("DEDENT", "at end of struct declaration");
            return {
                kind: "StructDecl",
                line: tok.line,
                name: id.lexeme,
                params,
            };
        }
        if (match("IF")) return parseIfChain(tok.line);
        if (match("WHILE")) {
            const cond = parseExpr();
            const body = parseBlock(tok.line);
            return { kind: "While", line: tok.line, cond, body };
        }
        if (match("FOR")) {
            const v = peek();
            if (!expect("ID", "after 'for'")) return null;
            expect("IN", "after loop variable");
            const iter = parseExpr();
            const body = parseBlock(tok.line);
            return { kind: "For", line: tok.line, name: v.lexeme, iter, body };
        }
        if (match("BREAK")) {
            if (!check("EOF") && !check("DEDENT"))
                expect("NEWLINE", "after 'break'");
            return { kind: "Break", line: tok.line };
        }
        if (match("CONTINUE")) {
            if (!check("EOF") && !check("DEDENT"))
                expect("NEWLINE", "after 'continue'");
            return { kind: "Continue", line: tok.line };
        }
        if (match("RETURN")) {
            let value = null;
            if (!check("NEWLINE") && !check("EOF") && !check("DEDENT"))
                value = parseExpr();
            if (!check("EOF") && !check("DEDENT"))
                expect("NEWLINE", "after 'return'");
            return { kind: "Return", line: tok.line, value };
        }

        const expr = parseExpr();
        if (!expr) {
            syncLine();
            return null;
        }
        if (match("ASSIGN")) {
            const rhs = parseExpr();
            if (!check("EOF") && !check("DEDENT"))
                expect("NEWLINE", "after assignment");
            if (
                expr.kind !== "VarRef" &&
                expr.kind !== "Index" &&
                expr.kind !== "Field"
            ) {
                syntaxErr(expr.line, "invalid assignment target");
            }
            return {
                kind: "Assign",
                line: expr.line,
                target: expr,
                value: rhs,
            };
        }
        if (!check("EOF") && !check("DEDENT"))
            expect("NEWLINE", "after statement");
        return { kind: "ExprStmt", line: expr.line, value: expr };
    }

    const items = [];
    skipNewlines();
    while (!check("EOF")) {
        const st = parseStmt();
        if (st) items.push(st);
        if (panic) syncLine();
        skipNewlines();
    }
    if (items.length === 0 && errors.length === 0) {
        syntaxErr(1, "program is empty");
    }
    return { kind: "Program", line: 1, items };
}

function formatAst(node, depth = 0) {
    if (!node) return "";
    const pad = "  ".repeat(depth);
    switch (node.kind) {
        case "Program":
            return (
                `${pad}Program\n` +
                node.items.map((c) => formatAst(c, depth + 1)).join("")
            );
        case "Block":
            return (
                `${pad}Block (line ${node.line})\n` +
                node.items.map((c) => formatAst(c, depth + 1)).join("")
            );
        case "VarDecl":
            return (
                `${pad}Let ${node.name} : ${node.declType ? typeToString(node.declType) : "<inferred>"} (line ${node.line})\n` +
                formatAst(node.init, depth + 1)
            );
        case "Assign":
            return (
                `${pad}Assign (line ${node.line})\n` +
                formatAst(node.target, depth + 1) +
                formatAst(node.value, depth + 1)
            );
        case "ExprStmt":
            return (
                `${pad}ExprStmt (line ${node.line})\n` +
                formatAst(node.value, depth + 1)
            );
        case "If":
            return (
                `${pad}If (line ${node.line})\n` +
                formatAst(node.cond, depth + 1) +
                formatAst(node.thenB, depth + 1) +
                formatAst(node.elseB, depth + 1)
            );
        case "While":
            return (
                `${pad}While (line ${node.line})\n` +
                formatAst(node.cond, depth + 1) +
                formatAst(node.body, depth + 1)
            );
        case "For":
            return (
                `${pad}For ${node.name} (line ${node.line})\n` +
                formatAst(node.iter, depth + 1) +
                formatAst(node.body, depth + 1)
            );
        case "Break":
            return `${pad}Break (line ${node.line})\n`;
        case "Continue":
            return `${pad}Continue (line ${node.line})\n`;
        case "Return":
            return (
                `${pad}Return (line ${node.line})\n` +
                formatAst(node.value, depth + 1)
            );
        case "FnDecl": {
            const ps = node.params
                .map((p) => `${p.name}: ${typeToString(p.type)}`)
                .join(", ");
            return (
                `${pad}Fn ${node.name}(${ps}) -> ${typeToString(node.retType)} (line ${node.line})\n` +
                formatAst(node.body, depth + 1)
            );
        }
        case "StructDecl":
            return (
                `${pad}Struct ${node.name} (line ${node.line})\n` +
                node.params
                    .map(
                        (p) =>
                            `${"  ".repeat(depth + 1)}Field ${p.name}: ${typeToString(p.type)}\n`,
                    )
                    .join("")
            );
        case "IntLit":
            return `${pad}IntLit ${node.intVal}\n`;
        case "FloatLit":
            return `${pad}FloatLit ${node.floatVal}\n`;
        case "BoolLit":
            return `${pad}BoolLit ${node.boolVal}\n`;
        case "StrLit":
            return `${pad}StrLit "${node.strVal}"\n`;
        case "ArrayLit":
            return (
                `${pad}ArrayLit [${node.items.length}]\n` +
                node.items.map((c) => formatAst(c, depth + 1)).join("")
            );
        case "VarRef":
            return `${pad}VarRef ${node.name}\n`;
        case "BinOp":
            return (
                `${pad}BinOp ${node.op}\n` +
                formatAst(node.left, depth + 1) +
                formatAst(node.right, depth + 1)
            );
        case "UnOp":
            return `${pad}UnOp ${node.op}\n` + formatAst(node.left, depth + 1);
        case "Call":
            return (
                `${pad}Call ${node.name}(${node.items.length} args)\n` +
                node.items.map((c) => formatAst(c, depth + 1)).join("")
            );
        case "Index":
            return (
                `${pad}Index\n` +
                formatAst(node.left, depth + 1) +
                formatAst(node.right, depth + 1)
            );
        case "Field":
            return (
                `${pad}Field .${node.name}\n` + formatAst(node.left, depth + 1)
            );
        case "Range":
            return (
                `${pad}Range ..\n` +
                formatAst(node.left, depth + 1) +
                formatAst(node.right, depth + 1)
            );
        default:
            return "";
    }
}

/* ================================================================== */
/* 3. Two-Pass Semantic Analyzer & Symbol Table                       */
/* ================================================================== */
function analyzeSemantics(prog, errors) {
    let nextScopeId = 0;
    let currentScope = { id: 0, symbols: new Map(), prev: null };
    const allScopes = [currentScope];
    const recordedSymbols = [];
    let loopDepth = 0;
    let currentFnRet = null;

    const enterScope = () => {
        currentScope = {
            id: ++nextScopeId,
            symbols: new Map(),
            prev: currentScope,
        };
        allScopes.unshift(currentScope);
    };
    const exitScope = () => {
        if (currentScope.prev) currentScope = currentScope.prev;
    };
    const lookup = (name) => {
        for (let s = currentScope; s; s = s.prev) {
            if (s.symbols.has(name)) return s.symbols.get(name);
        }
        return null;
    };
    const lookupAll = (name) => {
        for (const s of allScopes) {
            if (s.symbols.has(name)) return s.symbols.get(name);
        }
        return null;
    };
    const insert = (name, symKind, type, params, line, typeLabel) => {
        if (currentScope.symbols.has(name)) return false;
        currentScope.symbols.set(name, {
            name,
            symKind,
            type,
            params,
            scope: currentScope.id,
            line,
        });
        recordedSymbols.push({
            name,
            type: typeLabel || typeToString(type),
            scope: currentScope.id,
            line_declared: line,
        });
        return true;
    };
    const semErr = (line, message) =>
        errors.push({ phase: "semantic", line, message });

    const validateTypeExists = (t, line) => {
        if (!t || t.kind === "error") return false;
        if (t.kind === "array") return validateTypeExists(t.elem, line);
        if (t.kind === "struct") {
            const s = lookup(t.structName);
            if (!s || s.symKind !== "struct") {
                semErr(line, `unknown struct type '${t.structName}'`);
                return false;
            }
        }
        return true;
    };

    const resolveOrReport = (line, name) => {
        const sym = lookup(name);
        if (sym) return sym;
        const old = lookupAll(name);
        if (old) {
            semErr(
                line,
                `scope violation: variable '${name}' declared at line ${old.line} in scope ${old.scope} is not visible in scope ${currentScope.id} (out of scope)`,
            );
        } else {
            semErr(line, `undeclared identifier '${name}'`);
        }
        return null;
    };

    function checkBuiltinCall(n) {
        const argT = n.items.map((arg) => checkExpr(arg));
        let ret = typePrim("error");
        if (n.name === "print") {
            if (n.items.length < 1)
                semErr(n.line, "'print' expects at least 1 argument");
            else if (argT.some((t) => t.kind === "void"))
                semErr(n.line, "cannot print a void expression");
            ret = typePrim("void");
        } else if (n.name === "len") {
            if (n.items.length !== 1)
                semErr(
                    n.line,
                    `'len' expects 1 argument, got ${n.items.length}`,
                );
            else if (
                argT[0].kind !== "error" &&
                argT[0].kind !== "array" &&
                argT[0].kind !== "str"
            ) {
                semErr(
                    n.line,
                    `'len' requires array or str, got ${typeToString(argT[0])}`,
                );
            } else ret = typePrim("int");
        } else if (n.name === "push") {
            if (n.items.length !== 2)
                semErr(
                    n.line,
                    `'push' expects 2 arguments (array, value), got ${n.items.length}`,
                );
            else if (argT[0].kind !== "error") {
                if (argT[0].kind !== "array")
                    semErr(
                        n.line,
                        `'push' first argument must be an array, got ${typeToString(argT[0])}`,
                    );
                else if (
                    argT[1].kind !== "error" &&
                    !typeEquals(argT[0].elem, argT[1])
                ) {
                    semErr(
                        n.line,
                        `'push' element type mismatch: array has ${typeToString(argT[0].elem)}, got ${typeToString(argT[1])}`,
                    );
                }
            }
            ret = typePrim("void");
        } else if (n.name === "pop") {
            if (n.items.length !== 1)
                semErr(
                    n.line,
                    `'pop' expects 1 argument, got ${n.items.length}`,
                );
            else if (argT[0].kind !== "error") {
                if (argT[0].kind !== "array")
                    semErr(
                        n.line,
                        `'pop' argument must be an array, got ${typeToString(argT[0])}`,
                    );
                else ret = argT[0].elem;
            }
        } else if (n.name === "str") {
            if (n.items.length !== 1)
                semErr(
                    n.line,
                    `'str' expects 1 argument, got ${n.items.length}`,
                );
            else if (argT[0].kind === "void")
                semErr(n.line, "cannot convert void to str");
            else ret = typePrim("str");
        } else if (n.name === "int") {
            if (n.items.length !== 1)
                semErr(
                    n.line,
                    `'int' expects 1 argument, got ${n.items.length}`,
                );
            else if (
                !["error", "int", "float", "bool", "str"].includes(argT[0].kind)
            ) {
                semErr(
                    n.line,
                    `cannot convert ${typeToString(argT[0])} to int`,
                );
            } else ret = typePrim("int");
        } else if (n.name === "float") {
            if (n.items.length !== 1)
                semErr(
                    n.line,
                    `'float' expects 1 argument, got ${n.items.length}`,
                );
            else if (!["error", "int", "float", "str"].includes(argT[0].kind)) {
                semErr(
                    n.line,
                    `cannot convert ${typeToString(argT[0])} to float`,
                );
            } else ret = typePrim("float");
        }
        return ret;
    }

    function checkExpr(n) {
        let res = typePrim("error");
        if (!n) return res;
        switch (n.kind) {
            case "IntLit":
                res = typePrim("int");
                break;
            case "FloatLit":
                res = typePrim("float");
                break;
            case "BoolLit":
                res = typePrim("bool");
                break;
            case "StrLit":
                res = typePrim("str");
                break;
            case "VarRef": {
                const s = resolveOrReport(n.line, n.name);
                if (s) {
                    if (s.symKind !== "var")
                        semErr(n.line, `'${n.name}' is not a variable`);
                    else res = s.type;
                }
                break;
            }
            case "ArrayLit": {
                if (n.items.length === 0) {
                    res = typeArray(typePrim("void"));
                } else {
                    const first = checkExpr(n.items[0]);
                    let ok = first.kind !== "error";
                    for (let i = 1; i < n.items.length; i++) {
                        const t = checkExpr(n.items[i]);
                        if (t.kind === "error") ok = false;
                        else if (ok && !typeEquals(first, t)) {
                            semErr(
                                n.line,
                                `array literal elements must have uniform type (expected ${typeToString(first)}, got ${typeToString(t)})`,
                            );
                            ok = false;
                        }
                    }
                    res = ok ? typeArray(first) : typePrim("error");
                }
                break;
            }
            case "UnOp": {
                const t = checkExpr(n.left);
                if (t.kind === "error") break;
                if (n.op === "not") {
                    if (t.kind !== "bool")
                        semErr(
                            n.line,
                            `invalid operand for 'not'/'!' (expected bool, got ${typeToString(t)})`,
                        );
                    else res = typePrim("bool");
                } else {
                    if (!isNumeric(t))
                        semErr(
                            n.line,
                            `invalid operand for unary '-' (expected numeric, got ${typeToString(t)})`,
                        );
                    else res = t;
                }
                break;
            }
            case "BinOp": {
                const lt = checkExpr(n.left);
                const rt = checkExpr(n.right);
                if (lt.kind === "error" || rt.kind === "error") break;
                if (n.op === "+") {
                    if (lt.kind === "str" && rt.kind === "str")
                        res = typePrim("str");
                    else if (isNumeric(lt) && isNumeric(rt))
                        res =
                            lt.kind === "float" || rt.kind === "float"
                                ? typePrim("float")
                                : typePrim("int");
                    else
                        semErr(
                            n.line,
                            `invalid operands for '+' (got ${typeToString(lt)} and ${typeToString(rt)})`,
                        );
                } else if (["-", "*", "/"].includes(n.op)) {
                    if (!isNumeric(lt) || !isNumeric(rt))
                        semErr(
                            n.line,
                            `invalid operands for '${n.op}' (expected numeric, got ${typeToString(lt)} and ${typeToString(rt)})`,
                        );
                    else
                        res =
                            lt.kind === "float" || rt.kind === "float"
                                ? typePrim("float")
                                : typePrim("int");
                } else if (n.op === "%") {
                    if (lt.kind !== "int" || rt.kind !== "int")
                        semErr(
                            n.line,
                            `invalid operands for '%' (expected int and int, got ${typeToString(lt)} and ${typeToString(rt)})`,
                        );
                    else res = typePrim("int");
                } else if (["<", ">", "<=", ">="].includes(n.op)) {
                    if (!isNumeric(lt) || !isNumeric(rt))
                        semErr(
                            n.line,
                            `invalid operands for '${n.op}' (expected numeric, got ${typeToString(lt)} and ${typeToString(rt)})`,
                        );
                    else res = typePrim("bool");
                } else if (n.op === "==" || n.op === "!=") {
                    if (!typeEquals(lt, rt))
                        semErr(
                            n.line,
                            `invalid operands for '${n.op}' (cannot compare ${typeToString(lt)} and ${typeToString(rt)})`,
                        );
                    else res = typePrim("bool");
                } else if (n.op === "and" || n.op === "or") {
                    if (lt.kind !== "bool" || rt.kind !== "bool")
                        semErr(
                            n.line,
                            `invalid operands for '${n.op}' (expected bool, got ${typeToString(lt)} and ${typeToString(rt)})`,
                        );
                    else res = typePrim("bool");
                }
                break;
            }
            case "Call": {
                if (BUILTINS.has(n.name)) {
                    res = checkBuiltinCall(n);
                    break;
                }
                const s = resolveOrReport(n.line, n.name);
                if (!s) {
                    n.items.forEach(checkExpr);
                    break;
                }
                if (s.symKind !== "fn" && s.symKind !== "struct") {
                    semErr(n.line, `'${n.name}' is not callable`);
                    break;
                }
                if (n.items.length !== s.params.length) {
                    semErr(
                        n.line,
                        `${s.symKind === "struct" ? "struct constructor" : "function"} '${n.name}' expects ${s.params.length} argument(s), got ${n.items.length}`,
                    );
                    n.items.forEach(checkExpr);
                    break;
                }
                for (let i = 0; i < n.items.length; i++) {
                    const at = checkExpr(n.items[i]);
                    if (
                        at.kind !== "error" &&
                        !typeEquals(at, s.params[i].type)
                    ) {
                        semErr(
                            n.line,
                            `argument ${i + 1} of '${n.name}': expected ${typeToString(s.params[i].type)}, got ${typeToString(at)}`,
                        );
                    }
                }
                res = s.type;
                break;
            }
            case "Index": {
                const tt = checkExpr(n.left);
                const it = checkExpr(n.right);
                if (it.kind !== "error" && it.kind !== "int")
                    semErr(
                        n.line,
                        `index must be int, got ${typeToString(it)}`,
                    );
                if (tt.kind === "array") res = tt.elem;
                else if (tt.kind === "str") res = typePrim("str");
                else if (tt.kind !== "error")
                    semErr(
                        n.line,
                        `cannot index value of type ${typeToString(tt)}`,
                    );
                break;
            }
            case "Field": {
                const tt = checkExpr(n.left);
                if (tt.kind === "error") break;
                if (tt.kind !== "struct") {
                    semErr(
                        n.line,
                        `cannot access field '.${n.name}' on non-struct type ${typeToString(tt)}`,
                    );
                    break;
                }
                const st = lookup(tt.structName);
                if (st && st.symKind === "struct") {
                    const fld = st.params.find((p) => p.name === n.name);
                    if (!fld)
                        semErr(
                            n.line,
                            `struct '${tt.structName}' has no field '${n.name}'`,
                        );
                    else res = fld.type;
                }
                break;
            }
            case "Range": {
                const lt = checkExpr(n.left);
                const rt = checkExpr(n.right);
                if (lt.kind !== "error" && lt.kind !== "int")
                    semErr(
                        n.line,
                        `range start must be int, got ${typeToString(lt)}`,
                    );
                if (rt.kind !== "error" && rt.kind !== "int")
                    semErr(
                        n.line,
                        `range end must be int, got ${typeToString(rt)}`,
                    );
                res = typeArray(typePrim("int"));
                break;
            }
        }
        n.inferredType = res;
        return res;
    }

    function guaranteesReturn(n) {
        if (!n) return false;
        if (n.kind === "Return") return true;
        if (n.kind === "Block") return n.items.some(guaranteesReturn);
        if (n.kind === "If")
            return Boolean(
                n.elseB &&
                guaranteesReturn(n.thenB) &&
                guaranteesReturn(n.elseB),
            );
        return false;
    }

    function checkStmt(n) {
        if (!n) return;
        switch (n.kind) {
            case "VarDecl": {
                let initT = checkExpr(n.init);
                let finalT = n.declType;
                const redecl = currentScope.symbols.has(n.name);
                if (redecl) {
                    const old = currentScope.symbols.get(n.name);
                    semErr(
                        n.line,
                        `redeclaration of '${n.name}' (first declared at line ${old.line} in scope ${old.scope})`,
                    );
                }
                if (finalT) {
                    validateTypeExists(finalT, n.line);
                    if (
                        n.init &&
                        n.init.kind === "ArrayLit" &&
                        n.init.items.length === 0 &&
                        finalT.kind === "array"
                    ) {
                        n.init.inferredType = finalT;
                        initT = finalT;
                    }
                    if (initT.kind !== "error" && !typeEquals(finalT, initT)) {
                        semErr(
                            n.line,
                            `type mismatch: '${n.name}' is declared ${typeToString(finalT)} but initializer has type ${typeToString(initT)}`,
                        );
                    }
                } else {
                    if (
                        n.init &&
                        n.init.kind === "ArrayLit" &&
                        n.init.items.length === 0
                    ) {
                        semErr(
                            n.line,
                            `cannot infer element type of empty array '[]' for '${n.name}'; add a type annotation`,
                        );
                        finalT = typePrim("error");
                    } else if (initT.kind === "void") {
                        semErr(
                            n.line,
                            `cannot assign void expression to '${n.name}'`,
                        );
                        finalT = typePrim("error");
                    } else {
                        finalT = initT;
                    }
                }
                n.inferredType = finalT;
                if (!redecl && finalT.kind !== "error")
                    insert(n.name, "var", finalT, [], n.line);
                break;
            }
            case "Assign": {
                const lt = checkExpr(n.target);
                const rt = checkExpr(n.value);
                if (
                    n.target.kind === "Index" &&
                    n.target.left.inferredType?.kind === "str"
                ) {
                    semErr(
                        n.line,
                        "strings are immutable and cannot be assigned by index",
                    );
                } else if (
                    lt.kind !== "error" &&
                    rt.kind !== "error" &&
                    !typeEquals(lt, rt)
                ) {
                    semErr(
                        n.line,
                        `type mismatch in assignment: cannot assign ${typeToString(rt)} to ${typeToString(lt)}`,
                    );
                }
                break;
            }
            case "ExprStmt":
                checkExpr(n.value);
                break;
            case "If": {
                const ct = checkExpr(n.cond);
                if (ct.kind !== "error" && ct.kind !== "bool")
                    semErr(
                        n.line,
                        `condition of 'if'/'elif' must be bool, got ${typeToString(ct)}`,
                    );
                enterScope();
                n.thenB.items.forEach(checkStmt);
                exitScope();
                if (n.elseB) {
                    if (n.elseB.kind === "If") checkStmt(n.elseB);
                    else {
                        enterScope();
                        n.elseB.items.forEach(checkStmt);
                        exitScope();
                    }
                }
                break;
            }
            case "While": {
                const ct = checkExpr(n.cond);
                if (ct.kind !== "error" && ct.kind !== "bool")
                    semErr(
                        n.line,
                        `condition of 'while' must be bool, got ${typeToString(ct)}`,
                    );
                loopDepth++;
                enterScope();
                n.body.items.forEach(checkStmt);
                exitScope();
                loopDepth--;
                break;
            }
            case "For": {
                const it = checkExpr(n.iter);
                let varT = typePrim("error");
                if (n.iter?.kind === "Range") varT = typePrim("int");
                else if (it.kind === "array") varT = it.elem;
                else if (it.kind === "str") varT = typePrim("str");
                else if (it.kind !== "error")
                    semErr(
                        n.line,
                        `'for' loop requires range, array, or str, got ${typeToString(it)}`,
                    );
                loopDepth++;
                enterScope();
                if (varT.kind !== "error")
                    insert(n.name, "var", varT, [], n.line);
                n.body.items.forEach(checkStmt);
                exitScope();
                loopDepth--;
                break;
            }
            case "Break":
                if (loopDepth <= 0)
                    semErr(n.line, "'break' used outside of a loop");
                break;
            case "Continue":
                if (loopDepth <= 0)
                    semErr(n.line, "'continue' used outside of a loop");
                break;
            case "Return":
                if (!currentFnRet) {
                    semErr(n.line, "'return' used outside of a function");
                    if (n.value) checkExpr(n.value);
                } else if (n.value) {
                    const vt = checkExpr(n.value);
                    if (currentFnRet.kind === "void")
                        semErr(n.line, "void function cannot return a value");
                    else if (
                        vt.kind !== "error" &&
                        !typeEquals(vt, currentFnRet)
                    ) {
                        semErr(
                            n.line,
                            `return type mismatch: expected ${typeToString(currentFnRet)}, got ${typeToString(vt)}`,
                        );
                    }
                } else if (currentFnRet.kind !== "void") {
                    semErr(
                        n.line,
                        `non-void function must return a value of type ${typeToString(currentFnRet)}`,
                    );
                }
                break;
            case "FnDecl": {
                const savedLoop = loopDepth;
                const savedRet = currentFnRet;
                loopDepth = 0;
                currentFnRet = n.retType;
                enterScope();
                for (const p of n.params) {
                    validateTypeExists(p.type, n.line);
                    if (!insert(p.name, "var", p.type, [], n.line)) {
                        semErr(
                            n.line,
                            `duplicate parameter name '${p.name}' in function '${n.name}'`,
                        );
                    }
                }
                n.body.items.forEach(checkStmt);
                if (n.retType.kind !== "void" && !guaranteesReturn(n.body)) {
                    semErr(
                        n.line,
                        `function '${n.name}' must return a value of type ${typeToString(n.retType)} on all paths`,
                    );
                }
                exitScope();
                loopDepth = savedLoop;
                currentFnRet = savedRet;
                break;
            }
            case "StructDecl":
                break;
            case "Block":
                enterScope();
                n.items.forEach(checkStmt);
                exitScope();
                break;
        }
    }

    for (const st of prog.items) {
        if (st.kind === "StructDecl") {
            if (BUILTINS.has(st.name))
                semErr(st.line, `cannot shadow built-in '${st.name}'`);
            else if (
                !insert(
                    st.name,
                    "struct",
                    typeStruct(st.name),
                    st.params,
                    st.line,
                    "struct",
                )
            ) {
                semErr(st.line, `redeclaration of struct '${st.name}'`);
            }
        }
    }
    for (const st of prog.items) {
        if (st.kind === "StructDecl") {
            const seen = new Set();
            for (const f of st.params) {
                validateTypeExists(f.type, st.line);
                if (seen.has(f.name))
                    semErr(
                        st.line,
                        `duplicate field '${f.name}' in struct '${st.name}'`,
                    );
                seen.add(f.name);
            }
        }
    }
    for (const fn of prog.items) {
        if (fn.kind === "FnDecl") {
            if (BUILTINS.has(fn.name)) {
                semErr(fn.line, `cannot redefine built-in '${fn.name}'`);
                continue;
            }
            validateTypeExists(fn.retType, fn.line);
            fn.params.forEach((p) => validateTypeExists(p.type, fn.line));
            if (
                !insert(
                    fn.name,
                    "fn",
                    fn.retType,
                    fn.params,
                    fn.line,
                    `fn -> ${typeToString(fn.retType)}`,
                )
            ) {
                semErr(fn.line, `redeclaration of function '${fn.name}'`);
            }
        }
    }

    prog.items.forEach(checkStmt);
    return recordedSymbols;
}

/* ================================================================== */
/* 4. Bytecode Compiler + Disassembler                                */
/* ================================================================== */
function compileBytecode(prog) {
    const code = [];
    const consts = [];
    const fns = [];
    const structs = [];
    let globalCount = 0;
    let localCount = 0;
    let inFn = false;
    let hiddenSeq = 0;
    let scope = { vars: new Map(), prev: null };
    let loopCtx = null;

    const enter = () => {
        scope = { vars: new Map(), prev: scope };
    };
    const exit = () => {
        if (scope.prev) scope = scope.prev;
    };
    const allocVar = (name) => {
        const slot = inFn ? localCount++ : globalCount++;
        scope.vars.set(name, { slot, isLocal: inFn });
        return { slot, isLocal: inFn };
    };
    const allocHidden = () => allocVar(`$tmp_${++hiddenSeq}`);
    const lookupVar = (name) => {
        for (let s = scope; s; s = s.prev) {
            if (s.vars.has(name)) return s.vars.get(name);
        }
        return null;
    };
    const emit = (op, a = 0, b = 0, line = 1) => {
        code.push({ op, a, b, line });
        return code.length - 1;
    };
    const addConst = (kind, val) => {
        const idx = consts.findIndex((c) => c.kind === kind && c.val === val);
        if (idx >= 0) return idx;
        consts.push({ kind, val });
        return consts.length - 1;
    };

    for (const n of prog.items) {
        if (n.kind === "StructDecl") {
            structs.push({
                name: n.name,
                fieldNames: n.params.map((p) => p.name),
            });
        } else if (n.kind === "FnDecl") {
            fns.push({
                name: n.name,
                arity: n.params.length,
                entryIp: 0,
                localCount: 0,
            });
        }
    }

    const fieldIdx = (sname, fname) => {
        const st = structs.find((s) => s.name === sname);
        return st ? Math.max(0, st.fieldNames.indexOf(fname)) : 0;
    };

    function genExpr(n) {
        switch (n.kind) {
            case "IntLit":
                emit("CONST", addConst("int", n.intVal), 0, n.line);
                break;
            case "FloatLit":
                emit("CONST", addConst("float", n.floatVal), 0, n.line);
                break;
            case "BoolLit":
                emit("CONST", addConst("bool", n.boolVal), 0, n.line);
                break;
            case "StrLit":
                emit("CONST", addConst("str", n.strVal), 0, n.line);
                break;
            case "VarRef": {
                const v = lookupVar(n.name);
                emit(v.isLocal ? "LOAD_L" : "LOAD_G", v.slot, 0, n.line);
                break;
            }
            case "ArrayLit":
                n.items.forEach(genExpr);
                emit("MAKE_ARRAY", n.items.length, 0, n.line);
                break;
            case "UnOp":
                genExpr(n.left);
                emit(n.op === "not" ? "NOT" : "NEG", 0, 0, n.line);
                break;
            case "BinOp":
                if (n.op === "and") {
                    genExpr(n.left);
                    emit("DUP", 0, 0, n.line);
                    const jEnd = emit("JMP_IF_FALSE", -1, 0, n.line);
                    emit("POP", 0, 0, n.line);
                    genExpr(n.right);
                    code[jEnd].a = code.length;
                } else if (n.op === "or") {
                    genExpr(n.left);
                    emit("DUP", 0, 0, n.line);
                    const jEnd = emit("JMP_IF_TRUE", -1, 0, n.line);
                    emit("POP", 0, 0, n.line);
                    genExpr(n.right);
                    code[jEnd].a = code.length;
                } else {
                    genExpr(n.left);
                    genExpr(n.right);
                    const map = {
                        "+": n.inferredType?.kind === "str" ? "ADD_STR" : "ADD",
                        "-": "SUB",
                        "*": "MUL",
                        "/": n.inferredType?.kind === "int" ? "IDIV" : "DIV",
                        "%": "MOD",
                        "==": "EQ",
                        "!=": "NE",
                        "<": "LT",
                        ">": "GT",
                        "<=": "LE",
                        ">=": "GE",
                    };
                    emit(map[n.op], 0, 0, n.line);
                }
                break;
            case "Call":
                n.items.forEach(genExpr);
                if (BUILTINS.has(n.name)) {
                    emit("CALL_BI", n.name, n.items.length, n.line);
                } else {
                    const si = structs.findIndex((s) => s.name === n.name);
                    if (si >= 0)
                        emit("MAKE_STRUCT", si, n.items.length, n.line);
                    else
                        emit(
                            "CALL",
                            fns.findIndex((f) => f.name === n.name),
                            n.items.length,
                            n.line,
                        );
                }
                break;
            case "Index":
                genExpr(n.left);
                genExpr(n.right);
                emit("INDEX_GET", 0, 0, n.line);
                break;
            case "Field":
                genExpr(n.left);
                emit(
                    "FIELD_GET",
                    fieldIdx(n.left.inferredType.structName, n.name),
                    0,
                    n.line,
                );
                break;
        }
    }

    function genBlock(blk) {
        enter();
        blk.items.forEach(genStmt);
        exit();
    }

    function genStmt(n) {
        switch (n.kind) {
            case "VarDecl": {
                const v = allocVar(n.name);
                genExpr(n.init);
                emit(v.isLocal ? "STORE_L" : "STORE_G", v.slot, 0, n.line);
                break;
            }
            case "Assign":
                if (n.target.kind === "VarRef") {
                    const v = lookupVar(n.target.name);
                    genExpr(n.value);
                    emit(v.isLocal ? "STORE_L" : "STORE_G", v.slot, 0, n.line);
                } else if (n.target.kind === "Index") {
                    genExpr(n.target.left);
                    genExpr(n.target.right);
                    genExpr(n.value);
                    emit("INDEX_SET", 0, 0, n.line);
                } else if (n.target.kind === "Field") {
                    genExpr(n.target.left);
                    genExpr(n.value);
                    emit(
                        "FIELD_SET",
                        fieldIdx(
                            n.target.left.inferredType.structName,
                            n.target.name,
                        ),
                        0,
                        n.line,
                    );
                }
                break;
            case "ExprStmt":
                genExpr(n.value);
                emit("POP", 0, 0, n.line);
                break;
            case "If": {
                genExpr(n.cond);
                const jFalse = emit("JMP_IF_FALSE", -1, 0, n.line);
                genBlock(n.thenB);
                if (n.elseB) {
                    const jEnd = emit("JMP", -1, 0, n.line);
                    code[jFalse].a = code.length;
                    if (n.elseB.kind === "If") genStmt(n.elseB);
                    else genBlock(n.elseB);
                    code[jEnd].a = code.length;
                } else {
                    code[jFalse].a = code.length;
                }
                break;
            }
            case "While": {
                const condIp = code.length;
                const ctx = {
                    contTarget: condIp,
                    breaks: [],
                    conts: [],
                    prev: loopCtx,
                };
                loopCtx = ctx;
                genExpr(n.cond);
                const jFalse = emit("JMP_IF_FALSE", -1, 0, n.line);
                genBlock(n.body);
                emit("JMP", condIp, 0, n.line);
                code[jFalse].a = code.length;
                ctx.breaks.forEach((j) => {
                    code[j].a = code.length;
                });
                loopCtx = ctx.prev;
                break;
            }
            case "For": {
                const ctx = {
                    contTarget: -1,
                    breaks: [],
                    conts: [],
                    prev: loopCtx,
                };
                loopCtx = ctx;
                enter();
                const v = allocVar(n.name);
                let condIp, jFalse, contIp;
                if (n.iter.kind === "Range") {
                    const end = allocHidden();
                    genExpr(n.iter.left);
                    emit(v.isLocal ? "STORE_L" : "STORE_G", v.slot, 0, n.line);
                    genExpr(n.iter.right);
                    emit(
                        end.isLocal ? "STORE_L" : "STORE_G",
                        end.slot,
                        0,
                        n.line,
                    );
                    condIp = code.length;
                    emit(v.isLocal ? "LOAD_L" : "LOAD_G", v.slot, 0, n.line);
                    emit(
                        end.isLocal ? "LOAD_L" : "LOAD_G",
                        end.slot,
                        0,
                        n.line,
                    );
                    emit("LT", 0, 0, n.line);
                    jFalse = emit("JMP_IF_FALSE", -1, 0, n.line);
                    genBlock(n.body);
                    contIp = code.length;
                    emit(v.isLocal ? "LOAD_L" : "LOAD_G", v.slot, 0, n.line);
                    emit("CONST", addConst("int", 1), 0, n.line);
                    emit("ADD", 0, 0, n.line);
                    emit(v.isLocal ? "STORE_L" : "STORE_G", v.slot, 0, n.line);
                    emit("JMP", condIp, 0, n.line);
                } else {
                    const iter = allocHidden();
                    const idx = allocHidden();
                    genExpr(n.iter);
                    emit(
                        iter.isLocal ? "STORE_L" : "STORE_G",
                        iter.slot,
                        0,
                        n.line,
                    );
                    emit("CONST", addConst("int", 0), 0, n.line);
                    emit(
                        idx.isLocal ? "STORE_L" : "STORE_G",
                        idx.slot,
                        0,
                        n.line,
                    );
                    condIp = code.length;
                    emit(
                        idx.isLocal ? "LOAD_L" : "LOAD_G",
                        idx.slot,
                        0,
                        n.line,
                    );
                    emit(
                        iter.isLocal ? "LOAD_L" : "LOAD_G",
                        iter.slot,
                        0,
                        n.line,
                    );
                    emit("CALL_BI", "len", 1, n.line);
                    emit("LT", 0, 0, n.line);
                    jFalse = emit("JMP_IF_FALSE", -1, 0, n.line);
                    emit(
                        iter.isLocal ? "LOAD_L" : "LOAD_G",
                        iter.slot,
                        0,
                        n.line,
                    );
                    emit(
                        idx.isLocal ? "LOAD_L" : "LOAD_G",
                        idx.slot,
                        0,
                        n.line,
                    );
                    emit("INDEX_GET", 0, 0, n.line);
                    emit(v.isLocal ? "STORE_L" : "STORE_G", v.slot, 0, n.line);
                    genBlock(n.body);
                    contIp = code.length;
                    emit(
                        idx.isLocal ? "LOAD_L" : "LOAD_G",
                        idx.slot,
                        0,
                        n.line,
                    );
                    emit("CONST", addConst("int", 1), 0, n.line);
                    emit("ADD", 0, 0, n.line);
                    emit(
                        idx.isLocal ? "STORE_L" : "STORE_G",
                        idx.slot,
                        0,
                        n.line,
                    );
                    emit("JMP", condIp, 0, n.line);
                }
                code[jFalse].a = code.length;
                ctx.conts.forEach((j) => {
                    code[j].a = contIp;
                });
                ctx.breaks.forEach((j) => {
                    code[j].a = code.length;
                });
                exit();
                loopCtx = ctx.prev;
                break;
            }
            case "Break":
                if (loopCtx) loopCtx.breaks.push(emit("JMP", -1, 0, n.line));
                break;
            case "Continue":
                if (loopCtx) {
                    if (loopCtx.contTarget >= 0)
                        emit("JMP", loopCtx.contTarget, 0, n.line);
                    else loopCtx.conts.push(emit("JMP", -1, 0, n.line));
                }
                break;
            case "Return":
                if (n.value) genExpr(n.value);
                else emit("CONST", addConst("bool", false), 0, n.line);
                emit("RET", 0, 0, n.line);
                break;
            case "Block":
                genBlock(n);
                break;
        }
    }

    let jMain = -1;
    if (fns.length > 0) jMain = emit("JMP", -1, 0, 1);

    let fnIdx = 0;
    for (const fn of prog.items) {
        if (fn.kind === "FnDecl") {
            fns[fnIdx].entryIp = code.length;
            inFn = true;
            localCount = 0;
            enter();
            fn.params.forEach((p) => allocVar(p.name));
            genBlock(fn.body);
            emit("CONST", addConst("bool", false), 0, fn.line);
            emit("RET", 0, 0, fn.line);
            exit();
            fns[fnIdx].localCount = localCount;
            inFn = false;
            fnIdx++;
        }
    }

    const mainIp = code.length;
    if (jMain >= 0) code[jMain].a = mainIp;
    for (const st of prog.items) {
        if (st.kind !== "FnDecl" && st.kind !== "StructDecl") genStmt(st);
    }
    emit("HALT", 0, 0, prog.line);

    const disasm = [];
    for (let ip = 0; ip < code.length; ip++) {
        for (const f of fns) if (f.entryIp === ip) disasm.push(`fn ${f.name}:`);
        if (mainIp === ip && fns.length > 0) disasm.push("main:");
        const ins = code[ip];
        const p = String(ip).padStart(4, "0");
        if (ins.op === "CONST") {
            const k = consts[ins.a];
            const txt = k.kind === "str" ? `"${k.val}"` : String(k.val);
            disasm.push(`${p}: CONST ${txt}`);
        } else if (
            ins.op === "LOAD_G" ||
            ins.op === "STORE_G" ||
            ins.op === "LOAD_L" ||
            ins.op === "STORE_L" ||
            ins.op === "FIELD_GET" ||
            ins.op === "FIELD_SET"
        ) {
            disasm.push(`${p}: ${ins.op} #${ins.a}`);
        } else if (
            ins.op === "JMP" ||
            ins.op === "JMP_IF_FALSE" ||
            ins.op === "JMP_IF_TRUE"
        ) {
            disasm.push(`${p}: ${ins.op} -> ${String(ins.a).padStart(4, "0")}`);
        } else if (ins.op === "CALL") {
            disasm.push(`${p}: CALL ${fns[ins.a].name} (${ins.b} args)`);
        } else if (ins.op === "CALL_BI") {
            disasm.push(`${p}: CALL_BI ${ins.a} (${ins.b} args)`);
        } else if (ins.op === "MAKE_ARRAY") {
            disasm.push(`${p}: MAKE_ARRAY (${ins.a})`);
        } else if (ins.op === "MAKE_STRUCT") {
            disasm.push(`${p}: MAKE_STRUCT ${structs[ins.a].name} (${ins.b})`);
        } else {
            disasm.push(`${p}: ${ins.op === "IDIV" ? "DIV" : ins.op}`);
        }
    }

    return { code, consts, fns, structs, globalCount, disasm };
}

/* ================================================================== */
/* 5. Stack Bytecode VM                                               */
/* ================================================================== */
function formatValue(v) {
    if (v === null || v === undefined) return "void";
    if (typeof v === "object" && v.__struct) {
        return `${v.__struct}(${v.fields.map(formatValue).join(", ")})`;
    }
    if (Array.isArray(v)) {
        return `[${v.map((x) => (typeof x === "string" ? `"${x}"` : formatValue(x))).join(", ")}]`;
    }
    return String(v);
}

function executeVm(prog, errors) {
    const stack = [];
    const globals = new Array(Math.max(1, prog.globalCount)).fill(null);
    const frames = [];
    const locals = [];
    let localTop = 0;
    let ip = 0;
    let steps = 0;
    let output = "";

    const baseLocal = () =>
        frames.length > 0 ? frames[frames.length - 1].base : 0;

    while (ip < prog.code.length) {
        const ins = prog.code[ip++];
        if (++steps > MAX_STEPS) {
            errors.push({
                phase: "runtime",
                line: ins.line,
                message: `execution step limit (${MAX_STEPS}) exceeded (possible infinite loop)`,
            });
            return { ok: false, output };
        }
        switch (ins.op) {
            case "CONST":
                stack.push(prog.consts[ins.a].val);
                break;
            case "POP":
                stack.pop();
                break;
            case "DUP":
                stack.push(stack[stack.length - 1]);
                break;
            case "LOAD_G":
                stack.push(globals[ins.a]);
                break;
            case "STORE_G":
                globals[ins.a] = stack.pop();
                break;
            case "LOAD_L":
                stack.push(locals[baseLocal() + ins.a]);
                break;
            case "STORE_L":
                locals[baseLocal() + ins.a] = stack.pop();
                break;
            case "ADD": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a + b);
                break;
            }
            case "ADD_STR": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(String(a) + String(b));
                break;
            }
            case "SUB": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a - b);
                break;
            }
            case "MUL": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a * b);
                break;
            }
            case "IDIV":
            case "DIV": {
                const b = stack.pop(),
                    a = stack.pop();
                if (b === 0) {
                    errors.push({
                        phase: "runtime",
                        line: ins.line,
                        message: "division by zero",
                    });
                    return { ok: false, output };
                }
                stack.push(ins.op === "IDIV" ? Math.trunc(a / b) : a / b);
                break;
            }
            case "MOD": {
                const b = stack.pop(),
                    a = stack.pop();
                if (b === 0) {
                    errors.push({
                        phase: "runtime",
                        line: ins.line,
                        message: "modulo by zero",
                    });
                    return { ok: false, output };
                }
                stack.push(a % b);
                break;
            }
            case "NEG":
                stack.push(-stack.pop());
                break;
            case "NOT":
                stack.push(!stack.pop());
                break;
            case "EQ": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a === b);
                break;
            }
            case "NE": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a !== b);
                break;
            }
            case "LT": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a < b);
                break;
            }
            case "GT": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a > b);
                break;
            }
            case "LE": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a <= b);
                break;
            }
            case "GE": {
                const b = stack.pop(),
                    a = stack.pop();
                stack.push(a >= b);
                break;
            }
            case "JMP":
                ip = ins.a;
                break;
            case "JMP_IF_FALSE":
                if (!stack.pop()) ip = ins.a;
                break;
            case "JMP_IF_TRUE":
                if (stack.pop()) ip = ins.a;
                break;
            case "CALL": {
                const fn = prog.fns[ins.a];
                if (frames.length >= FRAMES_MAX) {
                    errors.push({
                        phase: "runtime",
                        line: ins.line,
                        message: `call stack overflow (max depth ${FRAMES_MAX})`,
                    });
                    return { ok: false, output };
                }
                const base = localTop;
                for (let i = ins.b - 1; i >= 0; i--)
                    locals[base + i] = stack.pop();
                frames.push({ returnIp: ip, base });
                localTop += fn.localCount;
                ip = fn.entryIp;
                break;
            }
            case "CALL_BI": {
                const name = ins.a;
                const argc = ins.b;
                if (name === "print") {
                    const args = stack.splice(stack.length - argc, argc);
                    output += args.map(formatValue).join(" ") + "\n";
                    stack.push(null);
                } else if (name === "len") {
                    stack.push(stack.pop().length);
                } else if (name === "push") {
                    const val = stack.pop(),
                        arr = stack.pop();
                    arr.push(val);
                    stack.push(null);
                } else if (name === "pop") {
                    const arr = stack.pop();
                    if (arr.length === 0) {
                        errors.push({
                            phase: "runtime",
                            line: ins.line,
                            message: "cannot pop from empty array",
                        });
                        return { ok: false, output };
                    }
                    stack.push(arr.pop());
                } else if (name === "str") {
                    stack.push(formatValue(stack.pop()));
                } else if (name === "int") {
                    const v = stack.pop();
                    if (typeof v === "string") {
                        if (!/^[+-]?\d+$/.test(v.trim())) {
                            errors.push({
                                phase: "runtime",
                                line: ins.line,
                                message: `cannot parse '${v}' as int`,
                            });
                            return { ok: false, output };
                        }
                        stack.push(parseInt(v.trim(), 10));
                    } else if (typeof v === "boolean") stack.push(v ? 1 : 0);
                    else stack.push(Math.trunc(v));
                } else if (name === "float") {
                    const v = stack.pop();
                    if (typeof v === "string") {
                        const parsed = Number(v.trim());
                        if (!v.trim() || Number.isNaN(parsed)) {
                            errors.push({
                                phase: "runtime",
                                line: ins.line,
                                message: `cannot parse '${v}' as float`,
                            });
                            return { ok: false, output };
                        }
                        stack.push(parsed);
                    } else stack.push(Number(v));
                }
                break;
            }
            case "RET": {
                const ret = stack.pop();
                if (frames.length === 0) return { ok: true, output };
                const frame = frames.pop();
                localTop = frame.base;
                ip = frame.returnIp;
                stack.push(ret);
                break;
            }
            case "MAKE_ARRAY": {
                const arr = stack.splice(stack.length - ins.a, ins.a);
                stack.push(arr);
                break;
            }
            case "INDEX_GET": {
                const idx = stack.pop(),
                    target = stack.pop();
                if (idx < 0 || idx >= target.length) {
                    const kind =
                        typeof target === "string" ? "string" : "array";
                    errors.push({
                        phase: "runtime",
                        line: ins.line,
                        message: `${kind} index ${idx} out of bounds (len ${target.length})`,
                    });
                    return { ok: false, output };
                }
                stack.push(target[idx]);
                break;
            }
            case "INDEX_SET": {
                const val = stack.pop(),
                    idx = stack.pop(),
                    target = stack.pop();
                if (idx < 0 || idx >= target.length) {
                    errors.push({
                        phase: "runtime",
                        line: ins.line,
                        message: `array index ${idx} out of bounds (len ${target.length})`,
                    });
                    return { ok: false, output };
                }
                target[idx] = val;
                break;
            }
            case "MAKE_STRUCT": {
                const st = prog.structs[ins.a];
                const fields = stack.splice(stack.length - ins.b, ins.b);
                stack.push({ __struct: st.name, fields });
                break;
            }
            case "FIELD_GET": {
                const target = stack.pop();
                stack.push(target.fields[ins.a]);
                break;
            }
            case "FIELD_SET": {
                const val = stack.pop(),
                    target = stack.pop();
                target.fields[ins.a] = val;
                break;
            }
            case "HALT":
                return { ok: true, output };
        }
    }
    return { ok: true, output };
}

export function compileAndRunNafiz365(source) {
    const errors = [];
    const tokens = tokenize(source, errors);
    const ast = parseTokens(tokens, errors);

    if (errors.some((e) => e.phase === "syntax")) {
        return {
            success: false,
            errors,
            ast: "",
            symbol_table: [],
            tac: [],
            output: "",
        };
    }

    const astText = formatAst(ast);
    const symbolTable = analyzeSemantics(ast, errors);

    if (errors.length > 0) {
        return {
            success: false,
            errors,
            ast: astText,
            symbol_table: symbolTable,
            tac: [],
            output: "",
        };
    }

    const prog = compileBytecode(ast);
    const vmRes = executeVm(prog, errors);
    return {
        success: vmRes.ok && errors.length === 0,
        errors,
        ast: astText,
        symbol_table: symbolTable,
        tac: prog.disasm,
        output: vmRes.output,
    };
}
