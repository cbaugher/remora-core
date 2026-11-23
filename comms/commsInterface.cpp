#include "commsInterface.h"

CommsInterface::CommsInterface() {
    // Constructor implementation
}

void CommsInterface::init(){}
void CommsInterface::start(){}
void CommsInterface::tasks(){}

uint8_t CommsInterface::read_byte(void) { return 0; }
uint8_t CommsInterface::write_byte(uint8_t byte) { return 0; }
void CommsInterface::DMA_write(uint8_t *data, uint16_t len) {}
void CommsInterface::DMA_read(uint8_t *data, uint16_t len) {}
void CommsInterface::flag_new_data(void) {}

uint32_t CommsInterface::acceptRxPacket(const volatile uint8_t* packet)
{
    const volatile rxData_t* pkt = reinterpret_cast<const volatile rxData_t*>(packet);
    uint32_t header = (uint32_t)pkt->header;

    if (header != Config::pruRead && header != Config::pruWrite) {
        rxBadHeader = rxBadHeader + 1;
        return 0;
    }

    if (!packetCrcValid(packet)) {
        rxBadCrc = rxBadCrc + 1;
        return 0;
    }

    lastSeq = pkt->seq;
    rxGood = rxGood + 1;

    if (header == Config::pruWrite && ptrRxData) {
        // Word copy: each 32-bit field lands atomically for the servo thread.
        volatile uint32_t* dst = reinterpret_cast<volatile uint32_t*>(ptrRxData->rxBuffer);
        const volatile uint32_t* src = reinterpret_cast<const volatile uint32_t*>(packet);
        for (uint32_t i = 0; i < Config::dataBuffSize / 4; i++) {
            dst[i] = src[i];
        }
    }

    if (dataCallback) {
        dataCallback(true);
    }
    return header;
}

void CommsInterface::buildTxPacket(volatile uint8_t* dst, uint32_t header)
{
    volatile uint32_t* d = reinterpret_cast<volatile uint32_t*>(dst);
    const volatile uint32_t* s = reinterpret_cast<const volatile uint32_t*>(ptrTxData->txBuffer);
    for (uint32_t i = 0; i < Config::dataBuffSize / 4; i++) {
        d[i] = s[i];
    }

    volatile txData_t* pkt = reinterpret_cast<volatile txData_t*>(dst);
    pkt->header = (int32_t)header;
    pkt->seq = lastSeq;
    packetCrcStore(dst);
}
