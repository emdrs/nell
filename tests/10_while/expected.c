int i = 0;
int sum = 0;
while (0) {
}
while (i < 3) {
    i++;
}
while (i < 10) {
    int step = 2;
    sum += step;
    if (sum > 5) {
        int j = 0;
        while (j < 2) {
            j++;
            sum += j;
        }
    }
    i++;
}
int *p = &i;
while (p) {
    p = &sum;
    if (!0) {
        sum++;
    }
}
