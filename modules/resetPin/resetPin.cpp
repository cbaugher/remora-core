#include "resetPin.h"
#include <cstdio>
#include <cstring>

std::shared_ptr<Module> ResetPin::create(const JsonObject& config, Remora* instance) {
	const char* comment = config["Comment"];
	printf("%s\n", comment);

	const char* pin = config["Pin"] | "";
	// Default pull-down: a floating reset-request line must not reset the board.
	const char* modifierStr = config["Modifier"] | "Pull Down";
	int modifier = !strcmp(modifierStr, "Pull Up") ? PULLUP :
	               !strcmp(modifierStr, "Pull None") ? NONE : PULLDOWN;
	printf("Make Reset Pin at pin %s (%s)\n", pin, modifierStr);

	return std::make_unique<ResetPin>(instance->getReset(), pin, modifier);
}

ResetPin::ResetPin(volatile bool* ptrReset, const std::string& portAndPin, int modifier) :
    ptrReset(ptrReset),
    portAndPin(portAndPin),
    pin(new Pin(portAndPin, INPUT, modifier)),
    lastLevel(true) {}   // assume high at boot: needs low -> high to trigger

// Rising-edge triggered and latched.
// - Edge, not level: a line held high (stuck host output, or the host still
//   asserting after the reboot) cannot cause a reboot loop.  The line must be
//   seen low at least once after boot before a rising edge counts.
// - Latched: the main loop acts on the flag whenever it next runs, so a pulse
//   of one servo period is enough.  The flag is only cleared by the reboot.
void ResetPin::update() {
    bool level = pin->get();
    if (level && !lastLevel) {
        *ptrReset = true;
    }
    lastLevel = level;
}

void ResetPin::slowUpdate() {
    return;
}
