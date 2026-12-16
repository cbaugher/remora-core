#include "qei.h"
#include "../moduleConfig.h"

using namespace ModuleConfig;

/***********************************************************************
                MODULE CONFIGURATION AND CREATION FROM JSON
************************************************************************/
std::shared_ptr<Module> QEI::create(const JsonObject& config, Remora* instance)
{
    printf("%s\n", strOr(config["Comment"], "QEI"));

    // "Encoder[i]" selects the int32 count slot.  Older configs used "PV[i]";
    // accept it as the slot number so they keep working.
    int slot = config["Encoder[i]"] | (config["PV[i]"] | -1);
    if (!slotOk("QEI", "Encoder[i]", slot, Config::encoders)) {
        return nullptr;
    }

    const char* chAStr = strOr(config["ChA Pin"], "");
    const char* chBStr = strOr(config["ChB Pin"], "");
    const char* idxStr = strOr(config["Index Pin"], "");
    bool indexEnabled  = isTrue(config["Enable Index"]) || (idxStr[0] != '\0' && config["Enable Index"].isNull());

#ifdef HARDWARE_QEI_PIN_NAMES
    // The HAL takes the pin names as written in config.txt and checks them
    // itself (which pins can reach its encoder hardware is HAL knowledge);
    // Hardware_QEI::ok() is false if it can't use them.
    if (chAStr[0] == '\0' || chBStr[0] == '\0') {
        printf("Error: QEI needs \"ChA Pin\" and \"ChB Pin\". Module not created.\n");
        return nullptr;
    }
    if (indexEnabled && idxStr[0] == '\0') {
        printf("Warning: QEI index enabled but no \"Index Pin\"; index disabled\n");
        indexEnabled = false;
    }
    std::string indexPin = indexEnabled ? idxStr : "";
#else
    // RP2350-style HAL: GPIO numbers parsed from "GPn" names.
    if (strncmp(chAStr, "GP", 2) || strncmp(chBStr, "GP", 2)) {
        printf("Error: QEI needs \"ChA Pin\" and \"ChB Pin\" (e.g. \"GP3\", \"GP4\"). Module not created.\n");
        return nullptr;
    }
    if (indexEnabled && strncmp(idxStr, "GP", 2)) {
        printf("Warning: QEI index enabled but no valid \"Index Pin\"; index disabled\n");
        indexEnabled = false;
    }
    std::string indexPin = indexEnabled ? idxStr : "";
#endif

    int mod = parseModifier(config["Modifier"]);
    bool indexInvert = isTrue(config["Index Invert"]);

    printf("Creating QEI: ChA=%s ChB=%s slot=%d%s%s\n", chAStr, chBStr, slot,
           indexPin.empty() ? "" : " index=", indexPin.c_str());
    if (!indexPin.empty() && indexInvert) {
        printf("  index on the falling edge\n");
    }

    auto qei = std::make_shared<QEI>(instance->getTxData()->encoderCount[slot], slot, !indexPin.empty(),
                                     instance->getRxData()->indexEnable, instance->getTxData()->indexLatched,
                                     mod, chAStr, chBStr, indexPin, indexInvert);
    if (!qei->ok()) {
        printf("Error: QEI hardware could not be allocated. Module not created.\n");
        return nullptr;
    }
    return qei;
}

/***********************************************************************
*                METHOD DEFINITIONS                                    *
************************************************************************/

QEI::QEI(volatile int32_t &_ptrEncoderCount, int slot, bool _hasIndex,
         volatile uint8_t &_ptrIndexEnable, volatile uint8_t &_ptrIndexLatched,
         int modifier, const std::string& chAPin, const std::string& chBPin,
         const std::string& indexPin, bool indexInvert) :
	ptrEncoderCount(&_ptrEncoderCount),
    ptrIndexEnable(&_ptrIndexEnable),
    ptrIndexLatched(&_ptrIndexLatched),
    mask((uint8_t)(1u << slot)),
    hasIndex(_hasIndex),
    latched(false),
    offset(0)
{
#ifdef HARDWARE_QEI_PIN_NAMES
    hardware_qei = new Hardware_QEI(hasIndex, modifier, chAPin, chBPin, indexPin, indexInvert);
#else
    // "GPn" -> n (create() has checked the prefix)
    auto gpio = [](const std::string& name) { return name.empty() ? -1 : atoi(name.c_str() + 2); };
    hardware_qei = new Hardware_QEI(hasIndex, modifier, gpio(chAPin), gpio(chBPin),
                                    hasIndex ? gpio(indexPin) : -1, indexInvert);
#endif
    hardware_qei->init();
}

void QEI::update()
{
    if (hasIndex)
    {
        bool armed = (*ptrIndexEnable & mask) != 0;

        if (!armed)
        {
            // Host has not asked for (or has acknowledged) an index event.
            hardware_qei->armed = false;
            hardware_qei->indexDetected = false;
            if (latched) {
                latched = false;
                __atomic_fetch_and(ptrIndexLatched, (uint8_t)~mask, __ATOMIC_RELAXED);
            }
        }
        else if (!latched)
        {
            if (hardware_qei->indexDetected)
            {
                // Re-zero at the index and report it in the same packet as
                // the first re-zeroed count.
                offset = hardware_qei->indexCount;
                latched = true;
                hardware_qei->armed = false;
                hardware_qei->indexDetected = false;
                __atomic_fetch_or(ptrIndexLatched, mask, __ATOMIC_RELAXED);
            }
            else
            {
                hardware_qei->armed = true;
            }
        }
    }

    // Wrap-around arithmetic: the host unwraps the 32-bit count.
    *ptrEncoderCount = (int32_t)((uint32_t)hardware_qei->get() - (uint32_t)offset);
}
