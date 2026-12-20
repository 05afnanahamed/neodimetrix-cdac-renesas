#ifndef NDM_WIFI_MANAGER_H
#define NDM_WIFI_MANAGER_H

#include "../include/ndm_types.h"

class WifiManager {
public:
    bool begin();
    bool pingBridge(); // HELLO round-trip -> expects "OK NDMBR 1"
    bool connectWifi(const char* ssid, const char* pass, uint32_t timeoutMs = 20000UL);
    bool setBaseUrl(const char* host, uint16_t port, bool useTls);
    bool setAuthToken(const char* token);
    bool isConnected() const { return _connected; }
    bool isBridgeReady() const { return _bridgeReady; }

    // HTTP GET/POST via esp_bridge (returns HTTP status code and body without headers)
    bool httpGet(const char* path, char* respBuf, size_t respCap,
                 size_t& outRespLen, int& outStatus, uint32_t timeoutMs);
    bool httpPost(const char* path, const char* body, size_t bodyLen,
                  char* respBuf, size_t respCap,
                  size_t& outRespLen, int& outStatus, uint32_t timeoutMs);

    static uint16_t crc16Ccitt(const uint8_t* data, size_t len);

private:
    bool     _bridgeReady = false;
    bool     _connected = false;
    uint32_t _msgId = 0;

    bool transact(const char* cmd, const char* body, size_t bodyLen,
                  char* replyText, size_t replyTextCap,
                  char* respBody, size_t respBodyCap,
                  size_t& outRespLen, int& outStatus, uint32_t timeoutMs);
};

#endif // NDM_WIFI_MANAGER_H
