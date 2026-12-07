int main(void) {
    int sum = 0;
    {
        int _nell_start_0 = 0;
        int _nell_end_0 = 3;
        for (int it = _nell_start_0; it <= _nell_end_0; it++) {
            sum += it;
        }
    }
    if (sum != 6) {
        return 1;
    }
    int total = 0;
    {
        int _nell_start_1 = 0;
        int _nell_end_1 = 2;
        for (int it = _nell_start_1; it <= _nell_end_1; it++) {
            total += 10;
        }
    }
    if (total != 30) {
        return 2;
    }
    int mixed = 0;
    {
        int _nell_start_2 = 1;
        int _nell_end_2 = 3;
        for (int it = _nell_start_2; it <= _nell_end_2; it++) {
            {
                int _nell_start_3 = 1;
                int _nell_end_3 = it;
                for (int it2 = _nell_start_3; it2 <= _nell_end_3; it2++) {
                    mixed += it2;
                }
            }
        }
    }
    if (mixed != 10) {
        return 3;
    }
    return 0;
}
