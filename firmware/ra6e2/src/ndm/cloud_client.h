#ifndef CLOUD_CLIENT_H
#define CLOUD_CLIENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NDM_CLOUD_SSID_MAX      32U
#define NDM_CLOUD_PASS_MAX      64U
#define NDM_CLOUD_URL_MAX       128U
#define NDM_CLOUD_API_KEY_MAX   64U
#define NDM_CLOUD_JSON_MAX      384U

#define NDM_CLOUD_RECONNECT_MS  10000U
#define NDM_CLOUD_TIMEOUT_MS    5000U

typedef struct
{
    char     ssid[NDM_CLOUD_SSID_MAX];
    char     pass[NDM_CLOUD_PASS_MAX];
    char     endpoint_url[NDM_CLOUD_URL_MAX];
    char     api_key[NDM_CLOUD_API_KEY_MAX];
    bool     wifi_connected;
    uint32_t last_reconnect_ms;
    uint16_t http_timeout_ms;
} ndm_cloud_client_t;

void ndm_cloud_init(ndm_cloud_client_t * client,
                    const char * ssid,
                    const char * pass,
                    const char * endpoint_url,
                    const char * api_key);

bool ndm_cloud_is_connected(const ndm_cloud_client_t * client);
void ndm_cloud_maintain_connection(ndm_cloud_client_t * client, uint32_t now_ms);

void ndm_cloud_set_patient_dob(const char * dob_yyyy_mm_dd);
void ndm_cloud_set_patient_name(const char * name);
bool ndm_cloud_upload_record(ndm_cloud_client_t * client,
                             const char * patient_id,
                             char sex,
                             const char * date_str,
                             const char * time_str,
                             float weight_kg,
                             float length_cm,
                             float z_score,
                             const char * category,
                             const char * trajectory,
                             float delta_z,
                             float weight_velocity_g_month);

bool ndm_cloud_fetch_history(ndm_cloud_client_t * client,
                             const char * patient_id,
                             char * out_payload,
                             size_t out_payload_len);

#endif
