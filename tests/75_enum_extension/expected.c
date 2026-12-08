typedef enum Direction {
    Direction_UP,
    Direction_DOWN,
    Direction_BACK = (int)Direction_DOWN + 10,
    Direction_LEFT,
    Direction_RIGHT = 10
} Direction;

Direction step(Direction d) {
    if (d == Direction_LEFT) {
        return Direction_RIGHT;
    }
    return d;
}
int main(void) {
    Direction d1 = Direction_BACK;
    Direction d2 = Direction_LEFT;
    Direction d3 = step(Direction_LEFT);
    if ((int)d1 != 11) {
        return 1;
    }
    if (d2 != Direction_LEFT) {
        return 2;
    }
    if (d3 != Direction_RIGHT) {
        return 3;
    }
    if ((int)Direction_RIGHT != 10) {
        return 4;
    }
    return 0;
}
