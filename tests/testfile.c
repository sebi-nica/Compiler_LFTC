struct Point {
    int x;
    int y;
};

double globalVar;

void process(int a, double b) {
    struct Point p;
    p.x = a;
    int x;
    if (p.x == 0) {
        return;
    } else {
        globalVar = b * 2.5;
    }

    while (a < 10) {
        {
            int a;
            a = 1;
        }
        a = a + 1;
    }
}

int main(void) {
    int x;
    process(5, 3.14);
    return 0;
}