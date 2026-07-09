#include <cstdio>
#include <ctime>

struct TestClass {
    int x;
    TestClass(int x) : x(x) {}
    __attribute__((noinline)) virtual int Run() { return x; }
};

__attribute__((noinline)) TestClass* get_ptr(void* p) {
    return (TestClass*)p;
}

int main() {
    TestClass obj(1);

    struct timespec start, end;
    long long sum = 0;

    TestClass* tmp_ptr = get_ptr(&obj); 
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &start);
    for (int i = 0; i < 1000000000; i++)
        sum += tmp_ptr->Run();
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &end);

    double ns = (end.tv_sec - start.tv_sec) * 1e9 + (end.tv_nsec - start.tv_nsec);
    printf("C++ virtual call: %.1f ns avg (total %.0f ns, sum=%lld)\n", ns / 1000000000, ns, sum);
    return 0;
}
