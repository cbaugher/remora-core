#include "digitalPin.h"
#include "../moduleConfig.h"
#include "../../halHooks.h"

using namespace ModuleConfig;

std::shared_ptr<Module> DigitalPin::create(const JsonObject& config, Remora* instance) {
	const char* pin = strOr(config["Pin"], "");
	const char* mode = strOr(config["Mode"], "Input");
	int dataBit = config["Data Bit"] | -1;

	if (!slotOk("Digital Pin", "Data Bit", dataBit, Config::digitalBits)) {
		return nullptr;
	}

	int mod = parseModifier(config["Modifier"]);
	bool inv = isTrue(config["Invert"]);
	bool isOutput = !strcmp(mode, "Output");

	volatile uint32_t* ptrData = isOutput ? &instance->getRxData()->outputs : &instance->getTxData()->inputs;

	printf("Creating DigitalPin module: Mode=%s, Pin=%s, Data Bit=%d%s\n", mode, pin, dataBit, inv ? ", inverted" : "");
	if (isOutput && pin[0] != '\0') {
		hal_register_safe_level(pin, inv);   // the "off" level
	}
	return std::make_unique<DigitalPin>(*ptrData, isOutput ? OUTPUT : INPUT, pin, dataBit, inv, mod, instance->getOutputsSafe());
}

DigitalPin::DigitalPin(volatile uint32_t& _ptrData, int _mode, std::string _portAndPin,
                       int _bitNumber, bool _invert, int _modifier, volatile bool* _ptrSafe) :
    ptrData(&_ptrData),
    mode(_mode),
    portAndPin(std::move(_portAndPin)),
    bitNumber(_bitNumber),
    invert(_invert),
    modifier(_modifier),
    pin(std::make_unique<Pin>(portAndPin, mode, modifier)),
    mask(1u << _bitNumber),
    ptrSafe(_ptrSafe)
{
    if (mode == OUTPUT) {
        pin->set(invert);   // start in the logical "off" state
    }
}

void DigitalPin::update()
{
    bool pinState;
    if (mode == INPUT) {
        pinState = pin->get();
        if (invert) {
            pinState = !pinState;
        }
        if (pinState) {
            *ptrData |= mask;
        } else {
            *ptrData &= ~mask;
        }
    } else {
        bool safe = ptrSafe && *ptrSafe;
        pinState = (!safe && (*ptrData & mask)) ? true : false;
        if (invert) {
            pinState = !pinState;
        }
        pin->set(pinState);
    }
}

void DigitalPin::slowUpdate()
{
    return;
}
