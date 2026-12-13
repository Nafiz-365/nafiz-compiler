// Serverless fallback for the fixed mini language.

export function compileMiniLanguage(source) {
    const errors = [];
    const symbols = [];
    const tac = [];
    const ast = ["Program"];
    const output = "";
    const scopes = [new Map()];
    let scope = 0;
    let pos = 0;
    let line = 1;
    let temp = 0;
    let label = 0;

    const ws = () => /\s/.test(source[pos] || "") && source[pos] !== "\n";
    const tokens = [];
    while (pos < source.length) {
        if (source[pos] === "\n") { line++; pos++; continue; }
        if (ws()) { pos++; continue; }
        if (source[pos] === "/" && source[pos + 1] === "/") {
            while (pos < source.length && source[pos] !== "\n") pos++;
            continue;
        }
        if (source[pos] === "/" && source[pos + 1] === "*") {
            const start = line;
            pos += 2;
            while (pos < source.length && !(source[pos] === "*" && source[pos + 1] === "/")) {
                if (source[pos] === "\n") line++;
                pos++;
            }
            if (pos >= source.length) errors.push({ phase: "lexical", line: start, message: "unterminated block comment" });
            else pos += 2;
            continue;
        }
        if (/[a-zA-Z_]/.test(source[pos])) {
            const start = pos;
            while (/[a-zA-Z0-9_]/.test(source[pos] || "")) pos++;
            const text = source.slice(start, pos);
            tokens.push({ text, kind: ["int", "float", "bool", "if", "else", "while", "print", "true", "false"].includes(text) ? text : "id", line });
            continue;
        }
        if (/[0-9]/.test(source[pos])) {
            const start = pos;
            while (/[0-9]/.test(source[pos] || "")) pos++;
            if (source[pos] === "." && /[0-9]/.test(source[pos + 1] || "")) {
                pos++;
                while (/[0-9]/.test(source[pos] || "")) pos++;
            }
            tokens.push({ text: source.slice(start, pos), kind: "number", line });
            continue;
        }
        const two = source.slice(pos, pos + 2);
        if (["==", "!=", "<=", ">=", "&&", "||"].includes(two)) {
            tokens.push({ text: two, kind: "operator", line });
            pos += 2;
            continue;
        }
        const char = source[pos++];
        if ("+-*/%<>=!;{}()".includes(char))
            tokens.push({ text: char, kind: "punctuation", line });
        else
            errors.push({ phase: "lexical", line, message: `invalid character '${char}'` });
    }
    tokens.push({ text: "", kind: "eof", line });

    let i = 0;
    const peek = () => tokens[i];
    const match = (text) => { if (peek().text === text) { i++; return true; } return false; };
    const expect = (text) => {
        if (!match(text)) {
            errors.push({ phase: "syntax", line: peek().line, message: `expected '${text}', got '${peek().text || "end of file"}'` });
            return false;
        }
        return true;
    };
    const expr = () => {
        let left = term();
        while (["+", "-", "*", "/", "%", "<", ">", "<=", ">=", "==", "!=", "&&", "||"].includes(peek().text)) {
            const op = peek().text;
            i++;
            const right = term();
            const name = `t${++temp}`;
            tac.push(`${name} = ${left} ${op} ${right}`);
            left = name;
        }
        return left;
    };
    function term() {
        const token = peek();
        if (token.kind === "number" || token.kind === "id" || token.text === "true" || token.text === "false") {
            i++;
            return token.text;
        }
        if (match("(")) {
            const value = expr();
            expect(")");
            return value;
        }
        if (match("!") || match("-")) {
            const value = term();
            const name = `t${++temp}`;
            tac.push(`${name} = ${token.text}${value}`);
            return name;
        }
        errors.push({ phase: "syntax", line: token.line, message: `unexpected '${token.text}' in expression` });
        i++;
        return "0";
    }

    function block() {
        const oldScope = scope;
        scope++;
        scopes.push(new Map());
        expect("{");
        ast.push("  Block");
        while (peek().text !== "}" && peek().kind !== "eof") stmt();
        expect("}");
        scope = oldScope;
    }
    function stmt() {
        if (["int", "float", "bool"].includes(peek().text)) {
            const type = peek().text;
            i++;
            if (peek().kind !== "id") {
                errors.push({ phase: "syntax", line: peek().line, message: "expected identifier after type" });
                i++;
            } else {
                const name = peek().text;
                i++;
                if (scopes[scope].has(name)) {
                    errors.push({ phase: "semantic", line: peek().line, message: `redeclaration of '${name}' in the same scope` });
                } else {
                    scopes[scope].set(name, type);
                    symbols.push({ name, type, scope, line_declared: peek().line });
                }
                ast.push(`  Let ${name} : ${type}`);
            }
            expect(";");
            return;
        }
        if (match("print")) {
            if (peek().kind !== "id" && peek().kind !== "number" && !["true", "false"].includes(peek().text)) {
                errors.push({ phase: "syntax", line: peek().line, message: "print requires an expression" });
            } else {
                const value = expr();
                if (peek().kind === "id")
                    errors.push({ phase: "syntax", line: peek().line, message: "unexpected identifier after print expression" });
                tac.push(`print ${value}`);
            }
            expect(";");
            return;
        }
        if (match("if")) {
            expect("(");
            const condition = expr();
            expect(")");
            const falseLabel = ++label;
            tac.push(`ifFalse ${condition} goto L${falseLabel}`);
            block();
            tac.push(`L${falseLabel}:`);
            if (match("else")) block();
            return;
        }
        if (match("while")) {
            expect("(");
            const start = ++label;
            const end = ++label;
            tac.push(`L${start}:`);
            const condition = expr();
            expect(")");
            tac.push(`ifFalse ${condition} goto L${end}`);
            block();
            tac.push(`goto L${start}`);
            tac.push(`L${end}:`);
            return;
        }
        if (peek().kind === "id") {
            const name = peek().text;
            const nameLine = peek().line;
            i++;
            if (!symbols.some((s) => s.name === name && s.scope <= scope))
                errors.push({ phase: "semantic", line: nameLine, message: `undeclared variable '${name}'` });
            if (match("=")) {
                const value = expr();
                tac.push(`${name} = ${value}`);
            } else {
                errors.push({ phase: "syntax", line: nameLine, message: `expected '=' after identifier '${name}'` });
            }
            expect(";");
            return;
        }
        errors.push({ phase: "syntax", line: peek().line, message: `unexpected '${peek().text}'` });
        i++;
    }

    while (peek().kind !== "eof") stmt();
    return { success: errors.length === 0, errors, ast: ast.join("\n"), symbol_table: symbols, tac, output };
}
