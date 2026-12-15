/* Host test: gcc -std=c99 -Wall -Wextra -O2 nd_zscore.c test_zscore.c -o test_zscore && ./test_zscore wfl_test_vectors.csv */
#include <stdio.h>
#include <stdlib.h>
#include "nd_zscore.h"

int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "wfl_test_vectors.csv", "r");
    char line[128];
    long n = 0, over = 0, maxd = 0;
    if (!f) { perror("csv"); return 2; }
    if (!fgets(line, sizeof line, f)) return 2;        /* header */
    while (fgets(line, sizeof line, f)) {
        int sex, len, g, exp;
        if (sscanf(line, "%d,%d,%d,%d", &sex, &len, &g, &exp) != 4) continue;
        long d = labs((long)nd_wfl_z_x100((uint8_t)sex, (uint16_t)len, (uint16_t)g) - exp);
        if (d > maxd) maxd = d;
        if (d > 5) over++;                             /* 5 = 0.05 z */
        n++;
    }
    fclose(f);
    printf("vectors=%ld max|dz|=%.2f over_0.05=%ld  %s\n", n, maxd / 100.0, over, over ? "FAIL" : "PASS");
    printf("edge: unknown sex -> %d, 44.9 cm -> %d, 110.1 cm -> %d\n", nd_wfl_z_x100(0, 600, 6000), nd_wfl_z_x100(1, 449, 3000), nd_wfl_z_x100(1, 1101, 20000));
    return over ? 1 : 0;
}
