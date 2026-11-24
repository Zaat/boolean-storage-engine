#define V30_NO_MAIN
#include "v30_hybrid.c"
int main(int argc, char **argv) {
    if (argc != 4)
        return 2;
    setenv("V9_ENTROPY", "1", 1);
    uint64_t mib = strtoull(argv[2], 0, 10);
    if (!mib || mib > 262144)
        return 2;
    double t = now();
    if (!strcmp(argv[1], "legacy"))
        stream21(argv[3], mib * MIB28, 4);
    else if (!strcmp(argv[1], "stream"))
        stream30(argv[3], mib * MIB28, 4);
    else
        return 2;
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    printf("init_bench mode=%s logical_mib=%lu seconds=%.6f peak_RSS_KiB=%ld\n", argv[1], mib,
           now() - t, ru.ru_maxrss);
    return 0;
}
