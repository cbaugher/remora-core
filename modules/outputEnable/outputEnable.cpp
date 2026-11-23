#include "outputEnable.h"
#include "../moduleConfig.h"

using namespace ModuleConfig;

std::shared_ptr<Module> OutputEnable::create(const JsonObject& config, Remora* instance)
{
    const char* pin = strOr(config["Pin"], "");
    bool inv = isTrue(config["Invert"]);
    printf("Creating Output Enable on %s (%s)\n", pin, inv ? "active low" : "active high");
    return std::make_unique<OutputEnable>(pin, inv, instance->getOutputsSafe());
}

OutputEnable::OutputEnable(const std::string& portAndPin, bool _invert, volatile bool* _ptrSafe) :
    pin(std::make_unique<Pin>(portAndPin, OUTPUT)),
    invert(_invert),
    ptrSafe(_ptrSafe)
{
    pin->set(invert);   // disabled
}

void OutputEnable::update()
{
    bool enabled = !(ptrSafe && *ptrSafe);
    pin->set(invert ? !enabled : enabled);
}
