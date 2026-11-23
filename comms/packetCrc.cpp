#include "../data.h"

#if __has_include("pico.h")
#include "pico.h"   // __not_in_flash_func
#endif

namespace {

// 256-entry table for CRC-32 (IEEE, reflected 0xEDB88320), built at compile time.
struct CrcTable {
    uint32_t entry[256];
    constexpr CrcTable() : entry() {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int j = 0; j < 8; j++) {
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            }
            entry[i] = c;
        }
    }
};

constexpr CrcTable crcTable;

} // namespace

// Placed in RAM on RP2350 builds so it runs at full speed from Core 1's
// comms ISR without XIP cache misses.
#ifdef __not_in_flash_func
uint32_t __not_in_flash_func(packetCrc32)(const volatile uint8_t* data, size_t len)
#else
uint32_t packetCrc32(const volatile uint8_t* data, size_t len)
#endif
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        c = crcTable.entry[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}
