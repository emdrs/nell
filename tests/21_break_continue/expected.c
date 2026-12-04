int main(void) {
    int w = 0;
    int i = 0;
    while (i < 10) {
        i++;
        if (i == 3) {
            continue;
        }
        if (i == 6) {
            break;
        }
        w += i;
    }
    int f = 0;
    {
        int _nell_start_0 = 0;
        int _nell_end_0 = 10;
        for (int it = _nell_start_0; it <= _nell_end_0; it++) {
            if (it == 2) {
                continue;
            }
            if (it == 5) {
                break;
            }
            f += it;
        }
    }
    int nested = 0;
    {
        int _nell_start_1 = 1;
        int _nell_end_1 = 3;
        for (int it = _nell_start_1; it <= _nell_end_1; it++) {
            int j = 0;
            while (j < 5) {
                j++;
                if (j == 2) {
                    continue;
                }
                if (j == 4) {
                    break;
                }
                nested += it * j;
            }
        }
    }
    if (w != 12) {
        return 1;
    }
    if (f != 8) {
        return 2;
    }
    if (nested != 24) {
        return 3;
    }
    return 0;
}
