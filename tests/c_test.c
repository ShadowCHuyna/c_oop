#define _POSIX_C_SOURCE 199309L
#define OOP_IMPLEMENTATION
#include "oop.h"
#include <time.h>

CLASS(TestClass) {
    Object super;
    int x;
} TestClass;

INTERFACE(ITest) {
    int (*Run)(TestClass*);
} ITest;

static int TestRun(TestClass* self) { return self->x; }

CONSTRUCTOR(TestClass)(TestClass* self, int x) {
    SUPER(Object, self);
    self->x = x;
}

VTABLE(TestClass) {
    PARENT(Object);
    *IMPLEMENT(ITest) = (ITest){ .Run = TestRun };
}

int main() {
    TestClass obj;
    CONSTRUCT(TestClass, &obj, 1);

    struct timespec start, end;
    long long sum = 0;

    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &start);
    for (int i = 0; i < 1000000000; i++)
        sum += METHOD(&obj, ITest)->Run(&obj);
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &end);

    double ns = (end.tv_sec - start.tv_sec) * 1e9 + (end.tv_nsec - start.tv_nsec);
    printf("C   method call: %.1f ns avg (total %.0f ns, sum=%lld)\n", ns / sum, ns, sum);
    return 0;
}
