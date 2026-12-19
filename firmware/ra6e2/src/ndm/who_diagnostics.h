#ifndef WHO_DIAGNOSTICS_H
#define WHO_DIAGNOSTICS_H

#include <stdbool.h>
#include <stdint.h>
#include "who_tables.h"

typedef enum
{
    NDM_STATUS_SAM = 0,
    NDM_STATUS_MAM,
    NDM_STATUS_NORMAL,
    NDM_STATUS_OVERWEIGHT,
    NDM_STATUS_OBESE
} ndm_acute_status_t;

typedef enum
{
    NDM_TRAJ_BASELINE = 0,
    NDM_TRAJ_STABLE,
    NDM_TRAJ_FALTERING,
    NDM_TRAJ_CATCH_UP,
    NDM_TRAJ_PENDING
} ndm_trajectory_status_t;

typedef struct
{
    float   weight_kg;
    float   length_cm;
    bool    is_male;
    uint8_t age_months;
} ndm_measurement_t;

typedef struct
{
    bool     has_history;
    float    prev_weight_kg;
    float    prev_length_cm;
    float    prev_z_score;
    uint16_t days_elapsed;
} ndm_patient_history_t;

typedef struct
{
    bool                    is_valid;
    float                   current_z_score;
    ndm_acute_status_t      current_status;
    ndm_trajectory_status_t trajectory;
    bool                    is_faltering;
    float                   weight_velocity_g_per_month;
    float                   delta_z_score;
} ndm_diagnostic_result_t;

ndm_diagnostic_result_t ndm_evaluate_diagnostics(const ndm_measurement_t * current,
                                               const ndm_patient_history_t * history);
const char * ndm_acute_status_str(ndm_acute_status_t status);
const char * ndm_trajectory_status_str(ndm_trajectory_status_t trajectory);

#endif
