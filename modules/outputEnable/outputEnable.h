#ifndef OUTPUTENABLE_H
#define OUTPUTENABLE_H

#include <memory>
#include <string>

#include "../../remora.h"
#include "../../modules/module.h"
#include "../../../remora-hal/pin/pin.h"

/*
 * Output Enable — drives a board-level output-enable line from the safe state.
 *
 * The pin is "enabled" only while the board is running with a live host that
 * has set Config::flagHostEnable; at every other time (boot, comms loss, host
 * disabled, fatal error) it is "disabled".  Use it for buffer OE lines, drive
 * enable relays, charge-pump style enables, etc.
 *
 *   {"Thread": "Servo", "Type": "Output Enable", "Pin": "GP26", "Invert": "True"}
 *
 * "Invert": "True" for an active-low enable (driven low when enabled).
 */
class OutputEnable : public Module
{
private:
    std::unique_ptr<Pin> pin;
    bool invert;
    volatile bool* ptrSafe;

public:
    OutputEnable(const std::string& portAndPin, bool invert, volatile bool* ptrSafe);
    static std::shared_ptr<Module> create(const JsonObject& config, Remora* instance);
    void update(void) override;
};

#endif
