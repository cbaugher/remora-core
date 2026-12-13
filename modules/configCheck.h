#ifndef CONFIGCHECK_H
#define CONFIGCHECK_H

#include <cstdio>

// Check a packet slot index read from config.txt (SP[i], PV[i], Joint Number,
// Data Bit) before it is used to index the rx/tx packet arrays, so a typo or a
// missing key can't write outside them.
inline bool configSlotOk(const char* module, const char* key, int index, int count)
{
    if (index >= 0 && index < count) {
        return true;
    }
    printf("Error: %s \"%s\" = %d is out of range (0..%d). Module not created.\n",
           module, key, index, count - 1);
    return false;
}

// Bits available in the inputs/outputs words for "Data Bit".
constexpr int configDataBits = 16;

#endif
