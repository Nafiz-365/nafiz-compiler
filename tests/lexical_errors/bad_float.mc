// LEXICAL ERROR: a float literal needs digits on both sides of the dot.
// `.5` produces an invalid-character error for '.', then parses as `5`,
// which is a legal int initializer - so only a lexical error remains.
int i = .5;
print i;
