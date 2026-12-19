#include "who_diagnostics.h"
#include <math.h>
#include <stddef.h>

ndm_diagnostic_result_t ndm_evaluate_diagnostics(const ndm_measurement_t * current,
                                               const ndm_patient_history_t * history)
{
    ndm_diagnostic_result_t res = {
        .is_valid = false,
        .current_z_score = 0.0f,
        .current_status = NDM_STATUS_NORMAL,
        .trajectory = NDM_TRAJ_BASELINE,
        .is_faltering = false,
        .weight_velocity_g_per_month = 0.0f,
        .delta_z_score = 0.0f
    };

    if (NULL == current) return res;

    if ((current->length_cm <= 0.0f) || (current->weight_kg <= 0.0f))
    {
        return res;
    }
    res.is_valid = true;

    float eval_len = current->length_cm;
    if (eval_len < 45.0f) eval_len = 45.0f;
    if (eval_len > 110.0f) eval_len = 110.0f;

    ndm_lms_params_t lms = ndm_get_interpolated_lms(eval_len, current->is_male);
    if (fabsf(lms.L) > 0.0001f)
    {
        res.current_z_score = (powf(current->weight_kg / lms.M, lms.L) - 1.0f) / (lms.L * lms.S);
    }
    else
    {
        res.current_z_score = logf(current->weight_kg / lms.M) / lms.S;
    }

    if (res.current_z_score < -3.0f)       res.current_status = NDM_STATUS_SAM;
    else if (res.current_z_score < -2.0f)  res.current_status = NDM_STATUS_MAM;
    else if (res.current_z_score <= 2.0f)  res.current_status = NDM_STATUS_NORMAL;
    else if (res.current_z_score <= 3.0f)  res.current_status = NDM_STATUS_OVERWEIGHT;
    else                                   res.current_status = NDM_STATUS_OBESE;

    if ((NULL != history) && history->has_history)
    {
        res.delta_z_score = res.current_z_score - history->prev_z_score;
        if (history->days_elapsed > 0U)
        {
            float delta_w_kg = current->weight_kg - history->prev_weight_kg;
            res.weight_velocity_g_per_month = (delta_w_kg / (float)history->days_elapsed) * 30.0f * 1000.0f;
        }
        if (res.delta_z_score <= -0.50f)
        {
            res.trajectory = NDM_TRAJ_FALTERING;
            res.is_faltering = true;
        }
        else if (res.delta_z_score >= 0.50f)
        {
            res.trajectory = NDM_TRAJ_CATCH_UP;
        }
        else
        {
            res.trajectory = NDM_TRAJ_STABLE;
        }
    }
    return res;
}

const char * ndm_acute_status_str(ndm_acute_status_t status)
{
    switch (status)
    {
        case NDM_STATUS_SAM:        return "SAM";
        case NDM_STATUS_MAM:        return "MAM";
        case NDM_STATUS_NORMAL:     return "NORMAL";
        case NDM_STATUS_OVERWEIGHT: return "OVERWEIGHT";
        case NDM_STATUS_OBESE:      return "OBESE";
        default:                    return "UNKNOWN";
    }
}

const char * ndm_trajectory_status_str(ndm_trajectory_status_t trajectory)
{
    switch (trajectory)
    {
        case NDM_TRAJ_BASELINE:  return "BASELINE";
        case NDM_TRAJ_STABLE:    return "STABLE";
        case NDM_TRAJ_FALTERING: return "FALTERING";
        case NDM_TRAJ_CATCH_UP:  return "CATCH_UP";
        case NDM_TRAJ_PENDING:   return "PENDING";
        default:                   return "UNKNOWN";
    }
}
