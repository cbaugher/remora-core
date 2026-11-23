#ifndef MODULECONFIG_H
#define MODULECONFIG_H

// Small helpers shared by the module create() functions.
//
// ArduinoJson returns nullptr for a missing string key, and strcmp(nullptr, …)
// hard-faults, so every string read from the config goes through strOr().
// Every packet slot index read from the config goes through slotOk() so a
// typo in config.txt cannot write outside the packet buffers.

#include <cstdio>
#include <cstring>
#include "../../remora-hal/pin/pin.h"   // PULLUP / PULLDOWN / OPENDRAIN / NONE

namespace ModuleConfig {

inline const char* strOr(const char* value, const char* fallback)
{
    return value ? value : fallback;
}

inline bool isTrue(const char* value)
{
    return value && (!strcmp(value, "True") || !strcmp(value, "true") || !strcmp(value, "1"));
}

inline int parseModifier(const char* modifier)
{
    if (!modifier)                          return NONE;
    if (!strcmp(modifier, "Open Drain"))    return OPENDRAIN;
    if (!strcmp(modifier, "Pull Up"))       return PULLUP;
    if (!strcmp(modifier, "Pull Down"))     return PULLDOWN;
    if (!strcmp(modifier, "Pull None"))     return NONE;
    return NONE;
}

// Check that a packet slot index from config.txt is inside its array.
inline bool slotOk(const char* module, const char* key, int index, int count)
{
    if (index >= 0 && index < count) {
        return true;
    }
    printf("Error: %s \"%s\" = %d is out of range (0..%d). Module not created.\n",
           module, key, index, count - 1);
    return false;
}

} // namespace ModuleConfig

#endif
