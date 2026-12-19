"""Flag bitfield shared by device (fl) and server (srv_flags). Proposed layout:
firmware teams must agree to it. Device sets bits 0-7; server adds bits 8+."""
FL_SAM = 1 << 0
FL_MAM = 1 << 1
FL_TREND_DANGER = 1 << 2
FL_LOW_BATTERY = 1 << 3
FL_UNSTABLE = 1 << 4
FL_SEX_UNKNOWN = 1 << 5
FL_OUT_OF_RANGE = 1 << 6
FL_TEMP_COMPENSATED = 1 << 7
# server-only
FL_DEVICE_MISMATCH = 1 << 8
FL_TIME_ESTIMATED = 1 << 9
FL_PLAUSIBILITY = 1 << 10
FL_WATCH = 1 << 11          # early-watch: z dropped >= NDM_TREND_WATCH_Z_DROP but < NDM_TREND_Z_DROP (informational, no alert)

# per-record result codes
K_OK, K_DUP, K_REJ = 0, 1, 2
C_NONE, C_SCHEMA, C_RANGE, C_DEVICE, C_CONFLICT, C_BCN, C_OTHER = 0, 1, 2, 3, 4, 5, 6
Z_NONE = -32768
