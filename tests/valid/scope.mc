// VALID: nested blocks, shadowing, declarations inside if/while bodies.
int x = 1;
{
    int x = 2;
    {
        int x = 3;
        print x;
    }
    print x;
}
print x;
if (true) {
    int y = 42;
    print y;
}
while (false) {
    int z = 7;
    print z;
}
int count = 0;
while (count < 3) {
    count = count + 1;
    int inner = count * 10;
    print inner;
}
