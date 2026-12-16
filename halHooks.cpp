#include "halHooks.h"
#include "modules/module.h"

// Weak defaults for the optional HAL hooks (see halHooks.h).

#if defined(__GNUC__) || defined(__clang__)
#  define REMORA_WEAK __attribute__((weak))
#else
#  define REMORA_WEAK
#endif

REMORA_WEAK std::shared_ptr<Module> hal_create_module(const char*, const char*,
                                                      JsonVariant, Remora*, bool& handled)
{
    handled = false;
    return nullptr;
}

REMORA_WEAK void hal_watchdog_start() {}

REMORA_WEAK void hal_watchdog_service() {}

REMORA_WEAK void hal_main_loop_tasks() {}

REMORA_WEAK bool hal_set_pin_drive(const std::string&, int)
{
    return false;
}

REMORA_WEAK void hal_register_safe_level(const std::string&, bool) {}
