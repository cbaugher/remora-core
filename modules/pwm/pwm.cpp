#include "pwm.h"
#include "../configCheck.h"

#define PID_PWM_MAX 256		// 8 bit resolution

/***********************************************************************
                MODULE CONFIGURATION AND CREATION FROM JSON     
************************************************************************/
std::shared_ptr<Module> PWM::create(const JsonObject& config, Remora* instance)
{
    int sp = config["SP[i]"] | -1;  // when reading this value off the rx buffer, it will return the duty cycle.  
    int pwmMax = config["PWM Max"];
    const char* pin = config["PWM Pin"] | "";
    const char* hardware = config["Hardware PWM"] | "True";
    const char* variable = config["Variable Freq"] | "False";
    int period_sp = config["Period SP[i]"] | -1;
    int period_us = config["Period us"];
    bool variable_freq = !strcmp(variable, "True");

    if (!configSlotOk("PWM", "SP[i]", sp, Config::variables)) {
        return nullptr;
    }
    if (variable_freq && !configSlotOk("PWM", "Period SP[i]", period_sp, Config::variables)) {
        return nullptr;
    }

    //printf("\n%s\n",comment);
    printf("\nCreating PWM at pin %s\n", pin);

    /*printf("SP[i]: %d\n" // Enable debug if needed
       "PWM Max: %d\n"
       "PWM Pin: %s\n"
       "Hardware PWM: %s\n"
       "Variable Freq: %s\n"
       "Period SP[i]: %d\n"
       "Period us: %d\n",
       sp, pwmMax, pin, hardware, variable, period_sp, period_us);*/
   
    // Set point holding the duty cycle; the period set point is only read
    // when "Variable Freq" is set (otherwise it points at the duty and is unused).
    volatile float* ptrDuty   = &instance->getRxData()->setPoint[sp];
    volatile float* ptrPeriod = variable_freq ? &instance->getRxData()->setPoint[period_sp] : ptrDuty;

    if (!strcmp(hardware, "False")) // Software PWM
    {
        printf("Software PWM not yet supported\n");
    }

	return std::make_unique<PWM>(*ptrPeriod, *ptrDuty, variable_freq, period_us, pwmMax, pin);
}

/***********************************************************************
                METHOD DEFINITIONS
************************************************************************/

PWM::PWM(volatile float &_ptrPwmPeriod, volatile float &_ptrPwmPulseWidth, bool _variable_freq, int _fixed_period_us, int _pwmMax, std::string _pin):
    ptrPwmPeriod(&_ptrPwmPeriod),
    variable_freq(_variable_freq),
    ptrPwmPulseWidth(&_ptrPwmPulseWidth),
    pwmMax(_pwmMax),
    pin(_pin)
{
    // set initial period and pulse width
    if (variable_freq == true)
    {
        pwmPeriod_us = *ptrPwmPeriod;
    }
    else 
    {
        pwmPeriod_us = _fixed_period_us;    
    }

    if (pwmPeriod_us < 1)
    {
        pwmPeriod_us = DEFAULT_PWM_PERIOD;
    }

    pwmPulseWidth = *ptrPwmPulseWidth;
    requestedPulseWidth = pwmPulseWidth;

    setPwmMax(pwmMax);
    
    hardware_PWM = new HardwarePWM(pwmPeriod_us, pwmPulseWidth, pin); 
}

void PWM::setPwmMax(int max) 
{ 
    pwmMax = max;       // was "pwmMax = pwmMax", assigning the parameter to itself
}

void PWM::update()
{
    if (variable_freq == true) 
    {    
        if (*(ptrPwmPeriod) != 0 && (*(ptrPwmPeriod) != pwmPeriod_us))
        {
            // PWM period has changed
            pwmPeriod_us = *(ptrPwmPeriod);
            hardware_PWM->change_period(pwmPeriod_us);
            recalculate_pulsewidth();
        }
    }

    // Compare with the requested value, not the clamped one: when the request
    // is outside 0-100% or above PWM Max, pwmPulseWidth is clamped and would
    // never match, so the hardware was rewritten every servo cycle.
    if (*(ptrPwmPulseWidth) != requestedPulseWidth)
    {
        // PWM duty has changed
        requestedPulseWidth = *(ptrPwmPulseWidth);
        pwmPulseWidth = requestedPulseWidth;
        recalculate_pulsewidth();
    } 
}

void PWM::recalculate_pulsewidth(void) 
{
    // clamp the percentage in case LinuxCNC sends something other than 0-100%
    if (pwmPulseWidth <= 0) 
    {
        pwmPulseWidth = 0;
    }
    if (pwmPulseWidth > 100)
    {
        pwmPulseWidth = 100;
    }

    // Convert duty cycle % to us and update in hardware. 
    // First check if the the duty cycle has exceeded PWM Max 1-256, and substitute the value if so.
    // pwmPulseWidth and ptrPwmPulseWidth need to keep their values intact or else update method will run continuously.

    if (pwmMax > 0 && (pwmPulseWidth / 100) * PWMMAX > pwmMax)
    {
        pwmPulseWidth = ((float)pwmMax / (float)PWMMAX) * 100;
    }
    hardware_PWM->change_pulsewidth(pwmPulseWidth);
}


void PWM::slowUpdate()
{
	return;
}