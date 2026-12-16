#ifndef HAL_HOOKS_H
#define HAL_HOOKS_H

#include <memory>
#include <string>
#include <ArduinoJson.h>

/*
 * Optional hooks a HAL can implement.  remora-core provides weak defaults
 * (halHooks.cpp) that do nothing, so a HAL that doesn't need a hook doesn't
 * have to define it.  A HAL overrides a hook by defining a function with the
 * same signature.
 */

class Module;
class Remora;

// HAL-specific modules (e.g. a stepgen using processor-specific hardware).
// Called by ModuleFactory for a thread/type it doesn't know.  Set handled to
// true if the type belongs to the HAL (even if creation failed and nullptr is
// returned, so the HAL's own error message stands); leave it false otherwise.
// Default: handles nothing.
std::shared_ptr<Module> hal_create_module(const char* thread, const char* type,
                                          JsonVariant config, Remora* instance,
                                          bool& handled);

// Hardware watchdog.  start() is called once the threads are running;
// service() on every pass of Remora::run()'s main loop.  Default: no watchdog.
void hal_watchdog_start();
void hal_watchdog_service();

// Main-loop work for the HAL: called on every pass of Remora::run()'s main
// loop, in every state (including after a fatal error, so the host can still
// read the status).  A single-core HAL with no comms core polls its network
// stack here (e.g. lwIP on the i.MX RT1062); HAL diagnostics that print can
// also live here.  Runs in thread mode, never from an ISR.  Default: nothing.
void hal_main_loop_tasks();

// Pad drive strength for an output pin, in mA (config key "Drive mA").
// Returns false if the value or the feature isn't supported.  Default: false.
bool hal_set_pin_drive(const std::string& pin, int mA);

// Safe level of an output pin, as the config sets it: a Stepgen's enable pin
// at its disabled level ("Enable Active"), a Digital Pin output at its "off"
// level ("Invert").  Called while the modules load.  A HAL can drive these
// levels at reset or on a fault, before the config is read again.
// Default: ignored.
void hal_register_safe_level(const std::string& pin, bool level);

#endif
