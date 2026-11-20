#include <stdio.h>
#include <math.h>

struct Point { float x; float y; }; float Point_magnitude(struct Point * self) { return sqrt(self->x * self->x + self->y * self->y); } int main() { struct Point point; point.x = 3.0; point.y = 4.0; printf("%g\n", Point_magnitude(&point)); return 0; }
