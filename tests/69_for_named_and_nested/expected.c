int main(void) {
    int s1 = 0;
    {
        int _nell_start_0 = 0;
        int _nell_end_0 = 4;
        for (int i = _nell_start_0; i <= _nell_end_0; i++) {
            s1 += i;
        }
    }
    if (s1 != 10) {
        return 1;
    }
    int s2 = 0;
    {
        int _nell_start_1 = 1;
        int _nell_end_1 = 3;
        for (int k = _nell_start_1; k <= _nell_end_1; k++) {
            s2 += k;
        }
    }
    if (s2 != 6) {
        return 2;
    }
    int nested = 0;
    {
        int _nell_start_2 = 1;
        int _nell_end_2 = 2;
        for (int it = _nell_start_2; it <= _nell_end_2; it++) {
            {
                int _nell_start_3 = 1;
                int _nell_end_3 = 2;
                for (int it2 = _nell_start_3; it2 <= _nell_end_3; it2++) {
                    {
                        int _nell_start_4 = 1;
                        int _nell_end_4 = 2;
                        for (int it3 = _nell_start_4; it3 <= _nell_end_4; it3++) {
                            nested += it * 100 + it2 * 10 + it3;
                        }
                    }
                }
            }
        }
    }
    if (nested != 1332) {
        return 3;
    }
    int named_outer = 0;
    {
        int _nell_start_5 = 0;
        int _nell_end_5 = 2;
        for (int row = _nell_start_5; row <= _nell_end_5; row++) {
            {
                int _nell_start_6 = 0;
                int _nell_end_6 = row;
                for (int it = _nell_start_6; it <= _nell_end_6; it++) {
                    named_outer += row + it;
                }
            }
        }
    }
    if (named_outer != 12) {
        return 4;
    }
    int mixed = 0;
    {
        int _nell_start_7 = 1;
        int _nell_end_7 = 2;
        for (int it = _nell_start_7; it <= _nell_end_7; it++) {
            {
                int _nell_start_8 = 0;
                int _nell_end_8 = 1;
                for (int mid = _nell_start_8; mid <= _nell_end_8; mid++) {
                    {
                        int _nell_start_9 = 0;
                        int _nell_end_9 = 1;
                        for (int it2 = _nell_start_9; it2 <= _nell_end_9; it2++) {
                            mixed += it * 10 + mid + it2;
                        }
                    }
                }
            }
        }
    }
    if (mixed != 128) {
        return 5;
    }
    return 0;
}
