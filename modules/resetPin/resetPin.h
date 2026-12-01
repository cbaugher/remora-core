#ifndef RESETPIN_H
#define RESETPIN_H

#include <string>
#include <memory>
#include "../../remora.h"
#include "../../modules/module.h"
#include "../../../remora-hal/pin/pin.h"

// Reset request input (e.g. RP23-SV-P GP15 from Pi GPIO25, LinuxCNC
// remora.PRU-reset).  A rising edge, sampled every servo tick, reboots the
// board from any state once the threads are running, including when comms
// are down.

class ResetPin : public Module {
private:
    volatile bool* ptrReset;  // Pointer to PRUreset
    std::string portAndPin;   // Pin identifier
    Pin* pin;                 // Pin object
    bool lastLevel;           // previous sample, for rising-edge detection

public:
    ResetPin(volatile bool* ptrReset, const std::string& portAndPin, int modifier);
    static std::shared_ptr<Module> create(const JsonObject& config, Remora* instance);

    void update() override;
    void slowUpdate() override;
};

#endif // RESETPIN_H
