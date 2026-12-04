int a = 10;
int b = 0;
if (1) {
}
if (a == 10) {
    b = 1;
} else {
    b = 2;
}
if (a > 20) {
    b = 3;
} else if (a == 10) {
    int temp = 42;
    b = temp;
} else {
    int temp = 99;
    b = temp;
}
if (a == 10) {
    int a = 5;
    if (a < 10) {
        b += a;
    }
}
int *p = &a;
int flag = 0;
if (p) {
    if (!flag) {
        b++;
    }
}
