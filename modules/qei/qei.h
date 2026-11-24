#ifndef QEI_H
#define QEI_H

#include <string>
#include "../../remora.h"
#include "../../modules/module.h"
#include "remora-hal/hardware_qei/hardware_qei.h"

/*
 * Hardware quadrature encoder (PIO on RP2350).
 *
 * The count goes to txData.encoderCount[slot] as a signed 32-bit integer and
 * is updated every servo cycle — it is never frozen.
 *
 * Index (LinuxCNC index-enable semantics): the host arms slot i by setting
 * bit i of rxData.indexEnable.  On the first index pulse after arming, the
 * count is re-zeroed at the index position and bit i of txData.indexLatched
 * is set in the same packet as the first re-zeroed count.  The bit stays set
 * until the host clears its arm bit.
 *
 * "Index Invert": "True" latches on the falling edge, for boards whose input
 * buffers invert the index (RP23-PP2-E).  Default "False" (rising edge).
 */
class QEI : public Module
{
	private:
        Hardware_QEI*           hardware_qei;
        volatile int32_t*       ptrEncoderCount;
        volatile uint8_t*       ptrIndexEnable;     // rxData.indexEnable
        volatile uint8_t*       ptrIndexLatched;    // txData.indexLatched
        uint8_t                 mask;
        bool                    hasIndex;
        bool                    latched;
        int32_t                 offset;

	public:
        QEI(volatile int32_t &ptrEncoderCount, int slot, bool hasIndex,
            volatile uint8_t &ptrIndexEnable, volatile uint8_t &ptrIndexLatched,
            int modifier, int chAPin, int chBPin, int indexPin, bool indexInvert);

        static std::shared_ptr<Module> create(const JsonObject& config, Remora* instance);
		virtual void update(void);
        bool ok() const { return hardware_qei && hardware_qei->ok(); }
};

#endif
