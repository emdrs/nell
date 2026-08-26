int main() { int x = 10; int y = 20; int * a = &x; int * b = &y; (*a) = 30; int * c = b; int ** d = &c; return 0; }
