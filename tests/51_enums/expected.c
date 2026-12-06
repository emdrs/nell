typedef enum http__Method {
    http__Method_GET,
    http__Method_POST,
    http__Method_PUT
} http__Method;
typedef enum Direction {
    Direction_UP,
    Direction_DOWN,
    Direction_LEFT,
    Direction_RIGHT,
    Direction_NONE = -1,
    Direction_BACK = (int)Direction_UP + 10,
    Direction_ALIAS = Direction_UP
} Direction;
typedef enum State {
    State_IDLE = 0,
    State_RUN = 1
} State;
Direction forward_after(Direction d);

typedef struct Entity Entity;
struct Entity {
    Direction dir;
    State state;
};
Direction check_forward(Direction d) {
    if (d == Direction_UP) {
        return Direction_DOWN;
    }
    return d;
}
int choose__ov1(Direction d) {
    if (d == Direction_UP) {
        return 1;
    }
    return 10;
}
int choose__ov2(State s) {
    if (s == State_RUN) {
        return 2;
    }
    return 20;
}
Direction take_dir(Direction d) {
    return d;
}
int main(void) {
    Direction d = Direction_UP;
    Direction e = Direction_RIGHT;
    const Direction c = Direction_NONE;
    http__Method hm = http__Method_GET;
    http__Method hm2 = http__Method_POST;
    if (d != Direction_UP) {
        return 1;
    }
    if (Direction_UP != d) {
        return 1;
    }
    if (!(d < e)) {
        return 2;
    }
    if ((int)c != -1) {
        return 3;
    }
    if ((int)Direction_BACK != 10) {
        return 4;
    }
    if (Direction_ALIAS != Direction_UP) {
        return 4;
    }
    d = Direction_DOWN;
    if (d != Direction_DOWN) {
        return 5;
    }
    Direction next = check_forward(Direction_UP);
    if (next != Direction_DOWN) {
        return 6;
    }
    if (forward_after(Direction_UP) != Direction_DOWN) {
        return 6;
    }
    if (choose__ov1(Direction_UP) != 1) {
        return 7;
    }
    if (choose__ov2(State_RUN) != 2) {
        return 8;
    }
    if (take_dir(Direction_LEFT) != Direction_LEFT) {
        return 9;
    }
    if (take_dir(Direction_RIGHT) != Direction_RIGHT) {
        return 10;
    }
    Entity ent = (Entity){ .dir = Direction_LEFT, .state = State_RUN };
    if (ent.dir != Direction_LEFT) {
        return 11;
    }
    if (ent.state != State_RUN) {
        return 12;
    }
    Entity ent_def = (Entity){ .dir = Direction_UP, .state = State_IDLE };
    if (ent_def.dir != Direction_UP) {
        return 13;
    }
    if (ent_def.state != State_IDLE) {
        return 14;
    }
    Direction *dp = &d;
    *dp = Direction_RIGHT;
    if (d != Direction_RIGHT) {
        return 15;
    }
    Direction casted = (Direction)0;
    if (casted != Direction_UP) {
        return 16;
    }
    if (hm != http__Method_GET) {
        return 17;
    }
    if (hm2 != http__Method_POST) {
        return 18;
    }
    return 0;
}
Direction forward_after(Direction d) {
    if (d == Direction_UP) {
        return Direction_DOWN;
    }
    return d;
}
