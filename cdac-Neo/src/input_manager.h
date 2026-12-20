#ifndef NDM_INPUT_MANAGER_H
#define NDM_INPUT_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

// Logical UI actions
enum NdmAction : uint8_t {
    ACT_NONE = 0,
    ACT_KEY_CHAR,
    ACT_NEXT,      // '#'
    ACT_BACK,      // '*'
    ACT_UP,        // 'A'
    ACT_DOWN,      // 'B'
    ACT_CLEAR,     // 'C'
    ACT_SLASH_DASH // 'D'
};

class InputManager {
public:
    bool begin();
    bool isAvailable() const { return _available; }
    // Non-blocking poll with 35ms debounce; returns raw key ('0'-'9','A'-'D','*','#') or 0
    char pollRawKey(uint32_t nowMs);
    // Helper for alphanumeric text entry (multi-tap on 2-9 when alphaMode=true)
    void handleTextKey(char rawKey, char* buf, uint8_t maxLen, bool& alphaMode, uint32_t nowMs);

private:
    bool     _available = false;
    char     _lastKey = 0;
    char     _stableKey = 0;
    uint32_t _lastChangeMs = 0;
    char     _tapKey = 0;
    uint8_t  _tapIdx = 0;
    uint32_t _tapMs = 0;

    char scanMatrix();
    bool pcfWrite(uint8_t val);
    bool pcfRead(uint8_t& val);
};

#endif // NDM_INPUT_MANAGER_H
