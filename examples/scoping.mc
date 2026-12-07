// Block scoping and shadowing.
int x = 1;
{
    int x = 2;               // shadows the outer x
    {
        int x = 3;           // shadows again
        print x;             // 3
    }
    print x;                 // 2
}
print x;                     // 1

if (true) {
    int y = 42;
    print y;                 // 42
}
// y is NOT visible here - the block scope has ended.

while (false) {
    int z = 7;
    print z;
}
