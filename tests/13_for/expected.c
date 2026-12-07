int a = 1;
int b = 2;
int sum = 0;
{
    int _nell_start_0 = 0;
    int _nell_end_0 = 1;
    for (int it = _nell_start_0; it <= _nell_end_0; it++) {
    }
}
{
    int _nell_start_1 = 0;
    int _nell_end_1 = 3;
    for (int it = _nell_start_1; it <= _nell_end_1; it++) {
        sum += it;
    }
}
{
    int _nell_start_2 = a + 1;
    int _nell_end_2 = b * 2;
    for (int it = _nell_start_2; it <= _nell_end_2; it++) {
        if (it > 2) {
            sum += it;
        }
    }
}
{
    int _nell_start_3 = 0;
    int _nell_end_3 = 3;
    for (int it = _nell_start_3; it <= _nell_end_3; it++) {
        {
            int _nell_start_4 = 0;
            int _nell_end_4 = it;
            for (int it2 = _nell_start_4; it2 <= _nell_end_4; it2++) {
                sum += it2;
            }
        }
    }
}
