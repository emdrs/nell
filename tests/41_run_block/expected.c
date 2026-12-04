int main(void) {
    int val_from_block = 0;
    int banner_ok = 0;
    val_from_block = 42;
    banner_ok = 7;
    if (val_from_block != 42) {
        return 1;
    }
    if (banner_ok != 7) {
        return 2;
    }
    return 0;
}
