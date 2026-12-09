int main(void) {
    int x = 0;
    if (1) {
        x = x + 1;
    } else {
        x = 100;
    }
    if (x != 1) {
        return 1;
    }
    if (0) {
        x = 100;
    } else if (1) {
        x = x + 1;
    } else {
        x = 200;
    }
    if (x != 2) {
        return 2;
    }
    if (0) {
        x = 100;
    } else {
        x = x + 3;
    }
    if (x != 5) {
        return 3;
    }
    while (x < 8) {
        x = x + 1;
    }
    if (x != 8) {
        return 4;
    }
    while (x < 10) {
        x++;
    }
    if (x != 10) {
        return 5;
    }
    return 0;
}
