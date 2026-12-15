"""Pure WHO LMS maths (no DB). Shared by server, simulator and LUT generator.
Tail adjustment beyond +/-3 SD follows the WHO method for weight-based indicators
(VERIFY against WHO technical documentation before clinical use)."""
import math


def cutoff(L: float, M: float, S: float, z: float) -> float:
    if L == 0:
        return M * math.exp(S * z)
    return M * (1 + L * S * z) ** (1.0 / L)


def z_raw(y: float, L: float, M: float, S: float) -> float:
    if L == 0:
        return math.log(y / M) / S
    return ((y / M) ** L - 1) / (L * S)


def z_who(y: float, L: float, M: float, S: float) -> float:
    z = z_raw(y, L, M, S)
    if z > 3:
        sd3, sd2 = cutoff(L, M, S, 3), cutoff(L, M, S, 2)
        return 3 + (y - sd3) / (sd3 - sd2)
    if z < -3:
        sd3, sd2 = cutoff(L, M, S, -3), cutoff(L, M, S, -2)
        return -3 + (y - sd3) / (sd2 - sd3)
    return z


def y_for_z(L: float, M: float, S: float, z: float) -> float:
    if -3 <= z <= 3:
        return cutoff(L, M, S, z)
    if z > 3:
        sd3, sd2 = cutoff(L, M, S, 3), cutoff(L, M, S, 2)
        return sd3 + (z - 3) * (sd3 - sd2)
    sd3, sd2 = cutoff(L, M, S, -3), cutoff(L, M, S, -2)
    return sd3 + (z + 3) * (sd2 - sd3)
