#include "cloud_client.h"
#include <stdio.h>
#include <string.h>

__attribute__((weak)) bool ndm_da16600_wifi_join(const char * ssid, const char * pass)
{
    (void)ssid; (void)pass;
    return false;
}

__attribute__((weak)) bool ndm_da16600_wifi_status(void)
{
    return false;
}

__attribute__((weak)) bool ndm_da16600_http_post_json(const char * url,
                                                      const char * api_key,
                                                      const char * json_body,
                                                      uint16_t timeout_ms,
                                                      int32_t * out_http_code)
{
    (void)url; (void)api_key; (void)json_body; (void)timeout_ms;
    if (NULL != out_http_code) *out_http_code = -1;
    return false;
}

__attribute__((weak)) bool ndm_da16600_http_get(const char * url,
                                                const char * api_key,
                                                uint16_t timeout_ms,
                                                char * out_buf,
                                                size_t out_buf_len,
                                                int32_t * out_http_code)
{
    (void)url; (void)api_key; (void)timeout_ms; (void)out_buf; (void)out_buf_len;
    if (NULL != out_http_code) *out_http_code = -1;
    return false;
}

void ndm_cloud_init(ndm_cloud_client_t * client,
                    const char * ssid,
                    const char * pass,
                    const char * endpoint_url,
                    const char * api_key)
{
    if (NULL == client) return;
    memset(client, 0, sizeof(*client));
    if (NULL != ssid)         strncpy(client->ssid, ssid, sizeof(client->ssid) - 1U);
    if (NULL != pass)         strncpy(client->pass, pass, sizeof(client->pass) - 1U);
    if (NULL != endpoint_url) strncpy(client->endpoint_url, endpoint_url, sizeof(client->endpoint_url) - 1U);
    if (NULL != api_key)      strncpy(client->api_key, api_key, sizeof(client->api_key) - 1U);
    client->http_timeout_ms = NDM_CLOUD_TIMEOUT_MS;
    client->wifi_connected  = ndm_da16600_wifi_join(client->ssid, client->pass);
}

bool ndm_cloud_is_connected(const ndm_cloud_client_t * client)
{
    return (NULL != client) ? client->wifi_connected : false;
}

void ndm_cloud_maintain_connection(ndm_cloud_client_t * client, uint32_t now_ms)
{
    if (NULL == client) return;
    client->wifi_connected = ndm_da16600_wifi_status();
    if (!client->wifi_connected && ((now_ms - client->last_reconnect_ms) >= NDM_CLOUD_RECONNECT_MS))
    {
        client->last_reconnect_ms = now_ms;
        client->wifi_connected = ndm_da16600_wifi_join(client->ssid, client->pass);
    }
}

static char s_patient_dob[12] = "";
static char s_patient_name[24] = "";

void ndm_cloud_set_patient_dob(const char * dob_yyyy_mm_dd)
{
    if (dob_yyyy_mm_dd && strlen(dob_yyyy_mm_dd) > 0U)
    {
        snprintf(s_patient_dob, sizeof(s_patient_dob), "%s", dob_yyyy_mm_dd);
    }
    else
    {
        s_patient_dob[0] = '\0';
    }
}

void ndm_cloud_set_patient_name(const char * name)
{
    if (name && strlen(name) > 0U)
    {
        snprintf(s_patient_name, sizeof(s_patient_name), "%s", name);
    }
    else
    {
        s_patient_name[0] = '\0';
    }
}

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
                             float weight_velocity_g_month)
{
    if ((NULL == client) || !ndm_cloud_is_connected(client)) return false;

    static uint32_t seq_num = 1U;
    int w_grams = (int)(weight_kg * 1000.0f + 0.5f);
    int l_mm    = (int)(length_cm * 10.0f + 0.5f);
    int z_x100  = (int)(z_score * 100.0f);
    int sex_num = (sex == 'M' || sex == 'm') ? 1 : ((sex == 'F' || sex == 'f') ? 2 : 0);
    (void)date_str; (void)time_str; (void)category; (void)trajectory;
    (void)delta_z; (void)weight_velocity_g_month;

    char json_payload[NDM_CLOUD_JSON_MAX];
    int written = snprintf(json_payload, sizeof(json_payload),
                           "{\"dev\":\"RA6E2-01\",\"r\":[{\"seq\":%lu,\"bcn\":\"%s\","
                           "%s%s%s"
                           "%s%s%s"
                           "\"sex\":%d,\"w\":%d,\"l\":%d,\"z\":%d,\"fw\":\"1.0.0\"}]}",
                           (unsigned long)(seq_num++),
                           patient_id ? patient_id : "",
                           (s_patient_name[0] != '\0') ? "\"name\":\"" : "",
                           (s_patient_name[0] != '\0') ? s_patient_name : "",
                           (s_patient_name[0] != '\0') ? "\"," : "",
                           (s_patient_dob[0] != '\0') ? "\"dob\":\"" : "",
                           (s_patient_dob[0] != '\0') ? s_patient_dob : "",
                           (s_patient_dob[0] != '\0') ? "\"," : "",
                           sex_num, w_grams, l_mm, z_x100);
    if ((written <= 0) || ((size_t)written >= sizeof(json_payload))) return false;

    int32_t http_code = -1;
    bool ok = ndm_da16600_http_post_json(client->endpoint_url, client->api_key,
                                         json_payload, client->http_timeout_ms, &http_code);
    return ok && ((200 == http_code) || (201 == http_code));
}

bool ndm_cloud_fetch_history(ndm_cloud_client_t * client,
                             const char * patient_id,
                             char * out_payload,
                             size_t out_payload_len)
{
    if ((NULL == client) || (NULL == patient_id) || (NULL == out_payload) || (0U == out_payload_len)) return false;
    if (!ndm_cloud_is_connected(client)) return false;

    char query_url[256];
    int written = snprintf(query_url, sizeof(query_url), "%s?patient_id=%s", client->endpoint_url, patient_id);
    if ((written <= 0) || ((size_t)written >= sizeof(query_url))) return false;

    int32_t http_code = -1;
    bool ok = ndm_da16600_http_get(query_url, client->api_key, client->http_timeout_ms,
                                   out_payload, out_payload_len, &http_code);
    return ok && (200 == http_code);
}
