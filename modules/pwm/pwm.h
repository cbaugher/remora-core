#ifndef PWM_H
#define PWM_H

#include <string>
#include <memory>

#include "../../remora.h"
#include "../../modules/module.h"
#include "remora-hal/hardware_pwm/hardware_pwm.h"

#define DEFAULT_PWM_PERIOD 100 // 100us
#define PWMMAX 256

/*
 * Hardware PWM output.
 *
 *   "SP[i]"          set point slot holding the duty cycle in percent (0-100)
 *   "Period us"      fixed PWM period in microseconds
 *   "Variable Freq"  "True" to take the period from "Period SP[i]" instead
 *   "PWM Max"        optional duty limit, 1-256 (256 = 100%)
 *   "Safe Duty"      duty in percent used while the board is in its safe state
 *                    (before the host connects, on comms loss, while the host
 *                    has not enabled outputs).  Default 0.  For a +/-10 V
 *                    servo command where 50% is 0 V, set 50.
 *   "Drive mA"       optional pad drive strength: 2, 4 (default), 8 or 12.
 *                    RP23-SV-P (GP1) and RP23-ST-P (GP33) set 8: the spindle PWM
 *                    drives two opto LEDs.
 */
class PWM : public Module
{
	private:
		std::string pin;			        // PWM output pin
		int pwmMax;					        // maximum PWM output

		HardwarePWM *hardware_PWM;

        volatile float *ptrPwmPeriod; 	    // pointer to the data source (variable frequency only)
		volatile float *ptrPwmPulseWidth; 	// pointer to the data source
        volatile bool  *ptrSafe;            // Remora::outputsSafe

        float pwmPeriod_us;                 // Period (us)
        float requestedDuty;                // last duty requested (before clamping)
        float safeDuty;                     // duty used in the safe state (%)
        bool  wasSafe;

		bool variable_freq;

		void applyDuty(float duty);

	public:
		PWM(volatile float* ptrPeriod, volatile float& ptrDuty, volatile bool* ptrSafe,
		    bool variableFreq, int fixedPeriodUs, int pwmMax, float safeDuty, std::string pin);
		static std::shared_ptr<Module> create(const JsonObject& config, Remora* instance);

		virtual void update(void);          // Module default interface
		virtual void slowUpdate(void);      // Module default interface

		void setPwmMax(int);
		bool setDriveStrength(int mA);
		float getPwmPeriod(void) { return pwmPeriod_us; }
		float getPwmPulseWidth(void) { return requestedDuty; }
};

#endif
