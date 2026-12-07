// SEMANTIC ERROR: arithmetic operators require numeric operands,
// `true + 1` mixes bool into arithmetic (line 3),
// and unary `-` cannot negate a bool (line 4).
bool b = true;
int a = b + 1;
int c = -b;
print a;
print c;
