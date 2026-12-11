#include "outputEnable.h"
#include "../moduleConfig.h"

using namespace ModuleConfig;

std::shared_ptr<Module> OutputEnable::create(const JsonObject& config, Remora* instance)
{
    const char* pin = strOr(config["Pin"], "");
    bool inv = isTrue(config["Invert"]);
    bool od  = isTrue(config["Open Drain"]);
    printf("Creating Output Enable on %s (%s%s)\n", pin,
           inv ? "active low" : "active high", od ? ", open drain" : "");
    return std::make_unique<OutputEnable>(pin, inv, od, instance->getOutputsSafe());
}

OutputEnable::OutputEnable(const std::string& portAndPin, bool _invert, bool _openDrain,
                           volatile bool* _ptrSafe) :
    // Start as an input (no pull) so the pin never drives the enabled level
    // while being configured; apply() then sets the disabled state.
    pin(std::make_unique<Pin>(portAndPin, INPUT, NONE)),
    invert(_invert),
    openDrain(_openDrain),
    lastEnabled(true),
    ptrSafe(_ptrSafe)
{
    apply(false);
}

void OutputEnable::apply(bool enabled)
{
    bool level = invert ? !enabled : enabled;
    if (openDrain && !enabled) {
        pin->setAsInput();          // released: external pull sets the level
    } else {
        pin->set(level);            // set the latch before driving
        pin->setAsOutput();
    }
    lastEnabled = enabled;
}

void OutputEnable::update()
{
    bool enabled = !(ptrSafe && *ptrSafe);
    if (enabled != lastEnabled) {
        apply(enabled);
    }
}
