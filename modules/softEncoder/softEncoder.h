#ifndef SOFTENCODER_H
#define SOFTENCODER_H

#include <string>
#include "../../remora.h"
#include "../../modules/module.h"

/**
 * @class SoftEncoder
 * @brief Quadrature decoding in software, run in the base thread.
 *
 * Same count and index behaviour as the QEI module (see qei.h); use QEI where
 * PIO state machines are available — it does not miss edges at high rates.
 */

class SoftEncoder : public Module
{
	private:
		volatile int32_t *ptrEncoderCount; 	// txData.encoderCount[slot]
        volatile uint8_t *ptrIndexEnable;   // rxData.indexEnable
        volatile uint8_t *ptrIndexLatched;  // txData.indexLatched
        uint8_t mask;

        std::string portAndPinChA;			    // physical pin connection
        std::string portAndPinChB;			    // physical pin connection
        std::string portAndPinIndex;			// physical pin connection ("" = no index)

        int8_t  modifier;

        uint8_t state;
        int32_t count;
        int32_t offset;
        bool    hasIndex;
        bool    latched;
        bool    lastIndex;

		Pin* pinA;      // channel A
        Pin* pinB;      // channel B
        Pin* pinI;      // index

	public:
        SoftEncoder(volatile int32_t &ptrEncoderCount, int slot,
                    volatile uint8_t &ptrIndexEnable, volatile uint8_t &ptrIndexLatched,
                    std::string ChA, std::string ChB, std::string Index, int modifier);

        static std::shared_ptr<Module> create(const JsonObject& config, Remora* instance);
		virtual void update(void);	// Module default interface
};

#endif
