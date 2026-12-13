#ifndef RESETPIN_H
#define RESETPIN_H

#include <string>
#include <memory>
#include "../../remora.h"
#include "../../modules/module.h"
#include "../../../remora-hal/pin/pin.h"

// Global PRUreset variable (declared in extern.h or another source file)
extern volatile bool PRUreset;

// Reset request input (e.g. from a host GPIO driven by LinuxCNC
// remora.PRU-reset).  A rising edge, sampled every servo tick, reboots the
// board from any state once the threads are running, including when comms
// are down.  "Modifier": "Pull Down" (default), "Pull Up" or "Pull None".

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
