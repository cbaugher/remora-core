#ifndef COMMSHANDLER_H
#define COMMSHANDLER_H

#include <cstdint>
#include <memory>

#include "../../modules/module.h"
#include "../../comms/commsInterface.h"

class CommsHandler : public Module {
private:
	std::unique_ptr<CommsInterface> interface;
	volatile bool data;          // set by the comms ISR (Core 1) on every valid packet, cleared by the servo thread
	uint32_t noDataCount;        // servo cycles since the last valid packet
	uint32_t timeoutCycles;      // servo cycles without a valid packet before comms is declared lost
	volatile bool status;        // comms alive
	volatile bool* outputsSafe;  // Remora::outputsSafe
	volatile bool* forceSafe;    // Remora::forceSafe
	volatile rxData_t* rxData;   // for the host-enable flag

public:
	CommsHandler();
	virtual ~CommsHandler();

	void update(void) override;
	void tasks();

    void setInterface(std::unique_ptr<CommsInterface> commsInterface) {
        interface = std::move(commsInterface);
    }

    void init();
    void start();

    void setData(bool value) { data = value; }
    void setNoDataCount(uint32_t count) { noDataCount = count; }
    void setStatus(bool value) { status = value; }
    void setTimeoutCycles(uint32_t cycles) { timeoutCycles = cycles > 0 ? cycles : 1; }
    void setOutputsSafe(volatile bool* safe, volatile bool* force) { outputsSafe = safe; forceSafe = force; }
    void setRxData(volatile rxData_t* ptr) { rxData = ptr; }

    bool getData() const { return data; }
    uint32_t getNoDataCount() const { return noDataCount; }
    bool getStatus() const { return status; }
};

#endif
