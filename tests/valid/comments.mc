// VALID: single-line and block comments are discarded by the lexer.
/* block comment
   spanning three
   lines */
int a = 1;   // trailing comment
float b = 2.5;
/* another */ print a; // done
print b; /* after value */
/* comment with ; { } // and other symbols inside */
