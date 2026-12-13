export const PLAYGROUND_PRESETS = {
    showcase: {
        label: "Required Language",
        code: `// Mini compiler manual example
int x;
int y;
bool flag;

x = 10;
y = 0;
flag = true;

while (x > 0) {
    y = y + x;
    x = x - 1;
}

if (flag == true) {
    print y;
} else {
    print x;
}
`,
    },
    control: {
        label: "If and While",
        code: `int i;
i = 1;

while (i <= 5) {
    if (i % 2 == 0) {
        print i;
    } else {
        print i;
    }
    i = i + 1;
}
`,
    },
    typeMismatch: {
        label: "Semantic Error",
        code: `bool flag;
flag = 5 + 3.2;
`,
    },
    undeclared: {
        label: "Undeclared Variable",
        code: `print missing;
`,
    },
    syntax: {
        label: "Syntax Error",
        code: `int x
x = 5;
`,
    },
    lexical: {
        label: "Lexical Error",
        code: `int x;
x = 5 @ 2;
`,
    },
};
