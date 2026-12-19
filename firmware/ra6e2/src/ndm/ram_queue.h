#ifndef RAM_QUEUE_H
#define RAM_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NDM_RAM_QUEUE_CAP 16U

typedef struct
{
    bool     used;
    char     patient_id[16];
    char     sex;
    char     date[11];
    char     time[9];
    float    weight_kg;
    float    length_cm;
    float    z_score;
    char     category[16];
    float    weight_velocity_g_month;
} ndm_queued_record_t;

typedef struct
{
    bool     has_baseline;
    char     patient_id[16];
    float    last_z_score;
    float    last_weight_kg;
} ndm_ram_baseline_t;

typedef struct
{
    ndm_queued_record_t slots[NDM_RAM_QUEUE_CAP];
    uint8_t             head;
    uint8_t             tail;
    uint8_t             count;
    ndm_ram_baseline_t  baseline;
} ndm_ram_queue_t;

void ndm_ram_queue_init(ndm_ram_queue_t * q);
bool ndm_ram_queue_push(ndm_ram_queue_t * q, const ndm_queued_record_t * rec);
bool ndm_ram_queue_peek(const ndm_ram_queue_t * q, ndm_queued_record_t * out_rec);
bool ndm_ram_queue_pop(ndm_ram_queue_t * q);
void ndm_ram_queue_set_baseline(ndm_ram_queue_t * q, const char * patient_id, float z_score, float weight_kg);
bool ndm_ram_queue_get_baseline(const ndm_ram_queue_t * q, const char * patient_id, float * out_z, float * out_w);

#endif
