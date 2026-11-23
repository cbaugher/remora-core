#include "softEncoder.h"
#include "../moduleConfig.h"

using namespace ModuleConfig;

/***********************************************************************
                MODULE CONFIGURATION AND CREATION FROM JSON
************************************************************************/
std::shared_ptr<Module> SoftEncoder::create(const JsonObject& config, Remora* instance)
{
    printf("%s\n", strOr(config["Comment"], "Encoder"));

    // "Encoder[i]" selects the int32 count slot; "PV[i]" accepted for older configs.
    int slot = config["Encoder[i]"] | (config["PV[i]"] | -1);
    if (!slotOk("Encoder", "Encoder[i]", slot, Config::encoders)) {
        return nullptr;
    }

    const char* pinA = strOr(config["ChA Pin"], "");
    const char* pinB = strOr(config["ChB Pin"], "");
    const char* pinI = strOr(config["Index Pin"], "");
    int mod = parseModifier(config["Modifier"]);

    printf("Creating Software Encoder at pins %s and %s, slot %d\n", pinA, pinB, slot);
    if (pinI[0] != '\0') {
        printf("  Encoder has index at pin %s\n", pinI);
    }

    return std::make_unique<SoftEncoder>(instance->getTxData()->encoderCount[slot], slot,
                                         instance->getRxData()->indexEnable, instance->getTxData()->indexLatched,
                                         pinA, pinB, pinI, mod);
}

/***********************************************************************
*                METHOD DEFINITIONS                                    *
************************************************************************/

SoftEncoder::SoftEncoder(volatile int32_t &_ptrEncoderCount, int slot,
                         volatile uint8_t &_ptrIndexEnable, volatile uint8_t &_ptrIndexLatched,
                         std::string _portAndPinChA, std::string _portAndPinChB,
                         std::string _portAndPinIndex, int _modifier) :
	ptrEncoderCount(&_ptrEncoderCount),
    ptrIndexEnable(&_ptrIndexEnable),
    ptrIndexLatched(&_ptrIndexLatched),
    mask((uint8_t)(1u << slot)),
	portAndPinChA(_portAndPinChA),
	portAndPinChB(_portAndPinChB),
    portAndPinIndex(_portAndPinIndex),
    modifier(_modifier),
    state(0),
    count(0),
    offset(0),
    hasIndex(!_portAndPinIndex.empty()),
    latched(false),
    lastIndex(false),
    pinI(nullptr)
{
	this->pinA = new Pin(this->portAndPinChA, INPUT, this->modifier);
    this->pinB = new Pin(this->portAndPinChB, INPUT, this->modifier);
    if (hasIndex) {
        this->pinI = new Pin(this->portAndPinIndex, INPUT, this->modifier);
        lastIndex = pinI->get();
    }
    // Start from the current pin state so the first update does not count a step.
    if (pinA->get()) state |= 1;
    if (pinB->get()) state |= 2;
}

void SoftEncoder::update()
{
    uint8_t s = this->state & 3;

    if (this->pinA->get()) s |= 4;
    if (this->pinB->get()) s |= 8;

    switch (s) {
		case 0: case 5: case 10: case 15:
			break;
		case 1: case 7: case 8: case 14:
			count++; break;
		case 2: case 4: case 11: case 13:
			count--; break;
		case 3: case 12:
			count += 2; break;
		default:
			count -= 2; break;
	}

	this->state = (s >> 2);

    if (hasIndex)
    {
        bool armed = (*ptrIndexEnable & mask) != 0;
        bool indexNow = pinI->get();
        bool rising = indexNow && !lastIndex;
        lastIndex = indexNow;

        if (!armed)
        {
            if (latched) {
                latched = false;
                __atomic_fetch_and(ptrIndexLatched, (uint8_t)~mask, __ATOMIC_RELAXED);
            }
        }
        else if (!latched && rising)
        {
            // Re-zero at the index and report it with the first re-zeroed count.
            offset = count;
            latched = true;
            __atomic_fetch_or(ptrIndexLatched, mask, __ATOMIC_RELAXED);
        }
    }

    *ptrEncoderCount = (int32_t)((uint32_t)count - (uint32_t)offset);
}


// credit to https://github.com/PaulStoffregen/Encoder/blob/master/Encoder.h

//                           _______         _______       
//               PinA ______|       |_______|       |______ PinA
// negative <---         _______         _______         __      --> positive
//               PinB __|       |_______|       |_______|   PinB

		//	new	new	old	old
		//	pinB	pinA	pinB	pinA	Result
		//	----	----	----	----	------
		//	0	0	0	0	no movement
		//	0	0	0	1	+1
		//	0	0	1	0	-1
		//	0	0	1	1	+2  (assume pinA edges only)
		//	0	1	0	0	-1
		//	0	1	0	1	no movement
		//	0	1	1	0	-2  (assume pinA edges only)
		//	0	1	1	1	+1
		//	1	0	0	0	+1
		//	1	0	0	1	-2  (assume pinA edges only)
		//	1	0	1	0	no movement
		//	1	0	1	1	-1
		//	1	1	0	0	+2  (assume pinA edges only)
		//	1	1	0	1	-1
		//	1	1	1	0	+1
		//	1	1	1	1	no movement
/*
	// Simple, easy-to-read "documentation" version :-)
	//
	void update(void) {
		uint8_t s = state & 3;
		if (digitalRead(pinA)) s |= 4;
		if (digitalRead(pinB)) s |= 8;
		switch (s) {
			case 0: case 5: case 10: case 15:
				break;
			case 1: case 7: case 8: case 14:
				position++; break;
			case 2: case 4: case 11: case 13:
				position--; break;
			case 3: case 12:
				position += 2; break;
			default:
				position -= 2; break;
		}
		state = (s >> 2);
	}
*/
