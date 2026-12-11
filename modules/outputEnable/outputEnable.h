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
 * "Open Drain": "True" drives the enabled level only and releases the pin
 * (input, no pull) when disabled, so an external pull sets the disabled level
 * — the same level the pin has after a reset or watchdog timeout.  Used for
 * the RP23-SV-P drive-enable interlock: GP2 drives the gate of an N-MOSFET
 * that sinks the drive-enable opto LED's cathode (anode on Pi GPIO17), with a
 * 4.7k gate pull-down, so a released, reset or unpowered RP2354B is "off":
 *
 *   {"Thread": "Servo", "Type": "Output Enable", "Pin": "GP2",
 *    "Invert": "False", "Open Drain": "True"}
 *
 * The pin is configured at its disabled level from the start (no glitch).
 */
class OutputEnable : public Module
{
private:
    std::unique_ptr<Pin> pin;
    bool invert;
    bool openDrain;
    bool lastEnabled;
    volatile bool* ptrSafe;

    void apply(bool enabled);

public:
    OutputEnable(const std::string& portAndPin, bool invert, bool openDrain, volatile bool* ptrSafe);
    static std::shared_ptr<Module> create(const JsonObject& config, Remora* instance);
    void update(void) override;
};

#endif
