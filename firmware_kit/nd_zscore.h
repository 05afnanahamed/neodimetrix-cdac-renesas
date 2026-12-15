/* Neo Dimetrix: integer-only WHO weight-for-length z-score (no FPU, no libm, no malloc).
 * Flash: 3668 bytes (wfl_lut.h). Stack: < 64 bytes. Cost: ~20 integer ops + 8 divisions.
 * Validated against wfl_test_vectors.csv: max |dz| = 0.02 (target 0.05). */
#ifndef ND_ZSCORE_H
#define ND_ZSCORE_H
#include <stdint.h>

#define ND_Z_NONE (-32768)   /* same sentinel the server uses for "z not computed" */

/* sex: 1 = male, 2 = female. length_mm: 450..1100. weight_g: grams.
 * Returns z x 100 (e.g. -215 = -2.15), or ND_Z_NONE if sex unknown or length outside the table.
 * Applies WHO's +/-3 SD tail adjustment. Result is clamped to +/-2000. */
int16_t nd_wfl_z_x100(uint8_t sex, uint16_t length_mm, uint16_t weight_g);

/* Convenience: SAM when z < -300, MAM when -300 <= z < -200 (thresholds are config on the server too). */
#define ND_IS_SAM(z) ((z) != ND_Z_NONE && (z) < -300)
#define ND_IS_MAM(z) ((z) != ND_Z_NONE && (z) >= -300 && (z) < -200)
#endif
