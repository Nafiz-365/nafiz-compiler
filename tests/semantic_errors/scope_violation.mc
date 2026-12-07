// SEMANTIC ERROR: `secret` lives in a block and must not be used
// after that block has ended (lines 8 and 9).
int out = 1;
{
    int secret = 42;
    print secret;      // fine: still inside the block
}
print secret;          // scope violation
out = secret;          // scope violation
print out;
