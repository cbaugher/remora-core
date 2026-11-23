#ifndef COMMSINTERFACE_H
#define COMMSINTERFACE_H

#include <functional>
#include "../data.h"
#include "../modules/module.h"

class CommsInterface : public Module {
private:
	volatile uint16_t lastSeq = 0;      // seq of the last valid host packet, echoed back

public:
	std::function<void(bool)> dataCallback;

	volatile rxData_t*  		ptrRxData;
	volatile txData_t*  		ptrTxData;

	// Diagnostics (read with a debugger or print from tasks())
	volatile uint32_t rxGood = 0;
	volatile uint32_t rxBadCrc = 0;
	volatile uint32_t rxBadHeader = 0;

	CommsInterface();

	virtual void init(void);
	virtual void start(void);
	virtual void tasks(void);

	virtual uint8_t read_byte(void);
	virtual uint8_t write_byte(uint8_t);
	virtual void DMA_write(uint8_t*, uint16_t);
	virtual void DMA_read(uint8_t*, uint16_t);
	virtual void flag_new_data(void);

    void setDataCallback(const std::function<void(bool)>& callback) {
        dataCallback = callback;
    }

	// Validate a complete host packet (header + CRC).  A valid WRITE packet is
	// copied into rxData.  Every valid packet (READ or WRITE) feeds the comms
	// watchdog.  Returns the packet header if valid, 0 otherwise.
	uint32_t acceptRxPacket(const volatile uint8_t* packet);

	// Copy txData into dst as a complete board packet: given header, echoed
	// seq, CRC.  dst must hold Config::dataBuffSize bytes.
	void buildTxPacket(volatile uint8_t* dst, uint32_t header);
};

#endif
