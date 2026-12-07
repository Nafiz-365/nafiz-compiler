// Control flow: while, if, if-else and the classic dangling-else.
int i = 0;
int sum = 0;

while (i < 5) {
    i = i + 1;
    sum = sum + i;
}
print sum;                    // 15

// The `else` binds to the *nearest* `if`, so it belongs to the inner one.
if (sum > 10)
    if (i == 5)
        print 100;            // taken (i really is 5)
    else
        print 200;            // skipped: attaches to the inner if

if (sum > 100)
    print 1;
else
    print 2;                  // 2
