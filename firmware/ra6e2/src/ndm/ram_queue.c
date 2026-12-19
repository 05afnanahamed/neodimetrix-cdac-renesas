#include "ram_queue.h"
#include <string.h>

void ndm_ram_queue_init(ndm_ram_queue_t * q) { if (q) memset(q, 0, sizeof(*q)); }

bool ndm_ram_queue_push(ndm_ram_queue_t * q, const ndm_queued_record_t * rec)
{
    if (!q || !rec) return false;
    if (q->count >= NDM_RAM_QUEUE_CAP) { q->tail = (uint8_t)((q->tail + 1U) % NDM_RAM_QUEUE_CAP); q->count--; }
    q->slots[q->head] = *rec;
    q->slots[q->head].used = true;
    q->head = (uint8_t)((q->head + 1U) % NDM_RAM_QUEUE_CAP);
    q->count++;
    return true;
}

bool ndm_ram_queue_peek(const ndm_ram_queue_t * q, ndm_queued_record_t * out_rec)
{
    if (!q || !out_rec || (0U == q->count)) return false;
    *out_rec = q->slots[q->tail];
    return q->slots[q->tail].used;
}

bool ndm_ram_queue_pop(ndm_ram_queue_t * q)
{
    if (!q || (0U == q->count)) return false;
    q->slots[q->tail].used = false;
    q->tail = (uint8_t)((q->tail + 1U) % NDM_RAM_QUEUE_CAP);
    q->count--;
    return true;
}

void ndm_ram_queue_set_baseline(ndm_ram_queue_t * q, const char * patient_id, float z_score, float weight_kg)
{
    if (!q || !patient_id) return;
    memset(&q->baseline, 0, sizeof(q->baseline));
    strncpy(q->baseline.patient_id, patient_id, sizeof(q->baseline.patient_id) - 1U);
    q->baseline.last_z_score = z_score;
    q->baseline.last_weight_kg = weight_kg;
    q->baseline.has_baseline = true;
}

bool ndm_ram_queue_get_baseline(const ndm_ram_queue_t * q, const char * patient_id, float * out_z, float * out_w)
{
    if (!q || !patient_id || !q->baseline.has_baseline) return false;
    if (0 != strncmp(q->baseline.patient_id, patient_id, sizeof(q->baseline.patient_id))) return false;
    if (out_z) *out_z = q->baseline.last_z_score;
    if (out_w) *out_w = q->baseline.last_weight_kg;
    return true;
}
