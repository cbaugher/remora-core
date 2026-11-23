#ifndef DIGITALPIN_H
#define DIGITALPIN_H

#include <cstdint>
#include <memory>
#include <string>

#include "../../remora.h"
#include "../../modules/module.h"
#include "../../../remora-hal/pin/pin.h"

/**
 * @class DigitalPin
 * @brief Digital I/O pin control module.
 *
 * Inputs set bit "Data Bit" of txData.inputs; outputs follow bit "Data Bit"
 * of rxData.outputs.  While the board is in its safe state (no host, comms
 * lost, host not enabled) an output is driven to its logical "off" state
 * (bit = 0, then "Invert" applied), so an inverted active-low output also
 * turns off.
 */
class DigitalPin : public Module
{
private:
    volatile uint32_t* ptrData; /**< Pointer to the data source. */
    int mode;                   /**< Pin mode (input or output). */
    std::string portAndPin;     /**< Pin identifier. */
    int bitNumber;              /**< Bit position in the data source. */
    bool invert;                /**< Flag for inverting logic. */
    int modifier;               /**< Modifier (e.g., pull-up, open-drain). */
    std::unique_ptr<Pin> pin;   /**< Pointer to the GPIO pin object. */
    uint32_t mask;              /**< Bit mask for data manipulation. */
    volatile bool* ptrSafe;     /**< Remora::outputsSafe */

public:
    DigitalPin(volatile uint32_t& _ptrData, int _mode, std::string _portAndPin,
               int _bitNumber, bool _invert, int _modifier, volatile bool* _ptrSafe);
    static std::shared_ptr<Module> create(const JsonObject& config, Remora* instance);
    void update(void) override;
    void slowUpdate(void) override;
};

#endif // DIGITALPIN_H
