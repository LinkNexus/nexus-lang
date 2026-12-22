// Hand-written stand-in for what `fn main() { print(42); }` will compile to.
// Proves the backend compiler and the test runner work before the frontend
// exists.
#include <stdio.h>

int main(void) {
    printf("%d\n", 42);
    return 0;
}
