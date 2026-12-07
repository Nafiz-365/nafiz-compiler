// VALID: booleans, relational operators, logical operators.
bool t = true;
bool f = false;
int n = 7;
print t && !f;
print t || f;
print !t || f;
print n > 5 && n < 10;
print n == 7;
print n != 7;
print n <= 7;
print f || !t && t;
if (t && n >= 7)
    print 1;
while (f)
    print 9;
