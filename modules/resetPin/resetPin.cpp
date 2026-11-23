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
    pin(new Pin(portAndPin, INPUT, modifier)) {}

void ResetPin::update() {
    *ptrReset = pin->get();
}

void ResetPin::slowUpdate() {
    return;
}
