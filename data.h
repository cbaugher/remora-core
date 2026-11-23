#ifndef DATA_H
#define DATA_H

#include <stdint.h>
#include <stddef.h>
#include "configuration.h"

/*
 * RasPiCNC packet layout, protocol version 2 (128 bytes each way).
 *
 * The LinuxCNC components keep a copy of this layout in
 * remora_packet.h (linuxcnc-remora-spi/ and remora-eth/).  Both sides
 * static_assert the field offsets below, so a change on one side that is
 * not made on the other fails to compile instead of silently misreading.
 *
 * Host -> board (rxData_t on the board)
 *   0   header        u32    Config::pruRead or Config::pruWrite
 *   4   jointFreqCmd  i32[8]
 *  36   setPoint      f32[16]
 * 100   outputs       u32
 * 104   jointEnable   u8
 * 105   flags         u8     Config::flagHostEnable: outputs may leave safe state
 * 106   seq           u16    incremented by the host on every packet
 * 108   indexEnable   u8     encoder slot i armed for index (bit i)
 * 109   spare         15 B
 * 124   crc32         u32    CRC-32 (IEEE) of bytes 0..123
 *
 * Board -> host (txData_t on the board)
 *   0   header        u32    Config::pruData
 *   4   jointFeedback i32[8]
 *  36   processVar    f32[12]
 *  84   encoderCount  i32[8]
 * 116   inputs        u32
 * 120   seq           u16    seq of the last valid host packet
 * 122   indexLatched  u8     encoder slot i saw index while armed (bit i)
 * 123   status        u8     remoraStatus (see remoraStatus.h)
 * 124   crc32         u32    CRC-32 (IEEE) of bytes 0..123
 */

#pragma pack(push, 1)
typedef union rxData_t
{
  // this allow structured access to the incoming data without having to move it
  struct
  {
    uint8_t rxBuffer[Config::dataBuffSize];
  };
  struct
  {
    int32_t header;
    volatile int32_t jointFreqCmd[Config::joints];  // Base thread commands (stepgen)
    float setPoint[Config::variables];              // Servo thread commands (PWM, sigma-delta, ...)
    uint32_t outputs;
    uint8_t jointEnable;
    uint8_t flags;
    uint16_t seq;
    uint8_t indexEnable;
    uint8_t spare[15];
    uint32_t crc;
  };

  rxData_t() {
      for (size_t i = 0; i < Config::dataBuffSize; i++) {
          rxBuffer[i] = 0;
      }
  }
} __attribute__((aligned(32))) rxData_t;


typedef union txData_t
{
  // this allow structured access to the out going SPI data without having to move it
  struct
  {
    uint8_t txBuffer[Config::dataBuffSize];
  };
  struct
  {
    int32_t header;
    int32_t jointFeedback[Config::joints];          // Base thread feedback (stepgen)
    float processVariable[Config::processVariables];// Servo thread feedback (analog, temperature, ...)
    int32_t encoderCount[Config::encoders];         // QEI / software encoder counts
    uint32_t inputs;
    uint16_t seq;
    uint8_t indexLatched;
    uint8_t status;
    uint32_t crc;
  };

  txData_t() {
      for (size_t i = 0; i < Config::dataBuffSize; i++) {
          txBuffer[i] = 0;
      }
  }
} __attribute__((aligned(32))) txData_t;


typedef struct {
    volatile rxData_t buffer[2]; // DMA RX buffers
} DMA_RxBuffer_t;


#pragma pack(pop)

// Layout checks — must match remora_packet.h in the LinuxCNC components.
static_assert(sizeof(rxData_t) == Config::dataBuffSize, "rxData_t must be exactly one packet");
static_assert(sizeof(txData_t) == Config::dataBuffSize, "txData_t must be exactly one packet");
static_assert(offsetof(rxData_t, jointFreqCmd) == 4,   "rx jointFreqCmd offset");
static_assert(offsetof(rxData_t, setPoint)     == 36,  "rx setPoint offset");
static_assert(offsetof(rxData_t, outputs)      == 100, "rx outputs offset");
static_assert(offsetof(rxData_t, jointEnable)  == 104, "rx jointEnable offset");
static_assert(offsetof(rxData_t, flags)        == 105, "rx flags offset");
static_assert(offsetof(rxData_t, seq)          == 106, "rx seq offset");
static_assert(offsetof(rxData_t, indexEnable)  == 108, "rx indexEnable offset");
static_assert(offsetof(rxData_t, crc)          == Config::crcOffset, "rx crc offset");
static_assert(offsetof(txData_t, jointFeedback)   == 4,   "tx jointFeedback offset");
static_assert(offsetof(txData_t, processVariable) == 36,  "tx processVariable offset");
static_assert(offsetof(txData_t, encoderCount)    == 84,  "tx encoderCount offset");
static_assert(offsetof(txData_t, inputs)          == 116, "tx inputs offset");
static_assert(offsetof(txData_t, seq)             == 120, "tx seq offset");
static_assert(offsetof(txData_t, indexLatched)    == 122, "tx indexLatched offset");
static_assert(offsetof(txData_t, status)          == 123, "tx status offset");
static_assert(offsetof(txData_t, crc)             == Config::crcOffset, "tx crc offset");

// CRC-32 (IEEE 802.3, reflected polynomial 0xEDB88320, init and final XOR
// 0xFFFFFFFF) — the same CRC as zlib/binascii.crc32.  Used for packet
// integrity on both SPI and Ethernet.
uint32_t packetCrc32(const volatile uint8_t* data, size_t len);

// True if the CRC field of a packet matches its contents.
inline bool packetCrcValid(const volatile uint8_t* packet)
{
    uint32_t stored = (uint32_t)packet[Config::crcOffset]
                    | ((uint32_t)packet[Config::crcOffset + 1] << 8)
                    | ((uint32_t)packet[Config::crcOffset + 2] << 16)
                    | ((uint32_t)packet[Config::crcOffset + 3] << 24);
    return stored == packetCrc32(packet, Config::crcOffset);
}

// Fill in the CRC field of a packet.
inline void packetCrcStore(volatile uint8_t* packet)
{
    uint32_t crc = packetCrc32(packet, Config::crcOffset);
    packet[Config::crcOffset]     = (uint8_t)(crc);
    packet[Config::crcOffset + 1] = (uint8_t)(crc >> 8);
    packet[Config::crcOffset + 2] = (uint8_t)(crc >> 16);
    packet[Config::crcOffset + 3] = (uint8_t)(crc >> 24);
}

// Global Data Buffers
extern volatile txData_t txData;
extern volatile rxData_t rxData;
extern volatile DMA_RxBuffer_t rxDMABuffer;	// DMA SPI double buffers

#endif
