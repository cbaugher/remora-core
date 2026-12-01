#include "pwm.h"
#include "../moduleConfig.h"

using namespace ModuleConfig;

/***********************************************************************
                MODULE CONFIGURATION AND CREATION FROM JSON
************************************************************************/
std::shared_ptr<Module> PWM::create(const JsonObject& config, Remora* instance)
{
    int sp = config["SP[i]"] | -1;
    int pwmMax = config["PWM Max"] | 0;
    const char* pin = strOr(config["PWM Pin"], "");
    const char* hardware = strOr(config["Hardware PWM"], "True");
    bool variable_freq = isTrue(config["Variable Freq"]);
    int period_sp = config["Period SP[i]"] | -1;
    int period_us = config["Period us"] | DEFAULT_PWM_PERIOD;
    float safe_duty = config["Safe Duty"] | 0.0f;
    int drive_ma = config["Drive mA"] | 0;

    printf("\nCreating PWM at pin %s\n", pin);

    if (!slotOk("PWM", "SP[i]", sp, Config::variables)) {
        return nullptr;
    }
    if (variable_freq && !slotOk("PWM", "Period SP[i]", period_sp, Config::variables)) {
        return nullptr;
    }
    if (!strcmp(hardware, "False")) {
        printf("Software PWM not yet supported; using hardware PWM\n");
    }
    if (safe_duty < 0.0f || safe_duty > 100.0f) {
        printf("Error: PWM \"Safe Duty\" must be 0-100. Module not created.\n");
        return nullptr;
    }

    volatile float* ptrPeriod = variable_freq ? &instance->getRxData()->setPoint[period_sp] : nullptr;

    printf("  SP[%d], period %d us%s, safe duty %.1f%%\n", sp, period_us,
           variable_freq ? " (variable)" : "", (double)safe_duty);

	auto pwm = std::make_unique<PWM>(ptrPeriod, instance->getRxData()->setPoint[sp], instance->getOutputsSafe(),
	                                 variable_freq, period_us, pwmMax, safe_duty, pin);
	if (drive_ma != 0 && !pwm->setDriveStrength(drive_ma)) {
	    printf("Warning: PWM \"Drive mA\" must be 2, 4, 8 or 12; left at default\n");
	}
	return pwm;
}

/***********************************************************************
                METHOD DEFINITIONS
************************************************************************/

PWM::PWM(volatile float* _ptrPwmPeriod, volatile float &_ptrPwmPulseWidth, volatile bool* _ptrSafe,
         bool _variable_freq, int _fixed_period_us, int _pwmMax, float _safeDuty, std::string _pin) :
    pin(_pin),
    pwmMax(_pwmMax),
    hardware_PWM(nullptr),
    ptrPwmPeriod(_ptrPwmPeriod),
    ptrPwmPulseWidth(&_ptrPwmPulseWidth),
    ptrSafe(_ptrSafe),
    pwmPeriod_us((float)_fixed_period_us),
    requestedDuty(_safeDuty),
    safeDuty(_safeDuty),
    wasSafe(true),
    variable_freq(_variable_freq)
{
    if (variable_freq && ptrPwmPeriod && *ptrPwmPeriod >= 1.0f) {
        pwmPeriod_us = *ptrPwmPeriod;
    }
    if (pwmPeriod_us < 1.0f) {
        pwmPeriod_us = DEFAULT_PWM_PERIOD;
    }

    // Start at the safe duty — the board is always safe at power-up.
    hardware_PWM = new HardwarePWM((uint32_t)pwmPeriod_us, safeDuty, pin);
    applyDuty(safeDuty);
}

bool PWM::setDriveStrength(int mA)
{
    return hardware_PWM && hardware_PWM->setDriveStrength(mA);
}

void PWM::setPwmMax(int max)
{
    pwmMax = max;
}

void PWM::update()
{
    if (variable_freq && ptrPwmPeriod)
    {
        float p = *ptrPwmPeriod;
        if (p >= 1.0f && p != pwmPeriod_us)
        {
            pwmPeriod_us = p;
            hardware_PWM->change_period((uint32_t)pwmPeriod_us);
            applyDuty(requestedDuty);
        }
    }

    bool safe = ptrSafe && *ptrSafe;
    float duty = safe ? safeDuty : *ptrPwmPulseWidth;

    if (duty != requestedDuty || safe != wasSafe)
    {
        requestedDuty = duty;
        wasSafe = safe;
        applyDuty(duty);
    }
}

void PWM::applyDuty(float duty)
{
    // clamp the percentage in case LinuxCNC sends something other than 0-100%
    if (!(duty > 0.0f)) duty = 0.0f;        // also catches NaN
    if (duty > 100.0f)  duty = 100.0f;

    // Optional duty limit, "PWM Max" in 1/256ths
    if (pwmMax > 0 && pwmMax < PWMMAX)
    {
        float maxDuty = ((float)pwmMax / (float)PWMMAX) * 100.0f;
        if (duty > maxDuty) duty = maxDuty;
    }

    hardware_PWM->change_pulsewidth(duty);
}

void PWM::slowUpdate()
{
	return;
}
