#ifndef STEPGEN_H
#define STEPGEN_H

#include <cstdint>

#include "../../remora.h"
#include "../../modules/module.h"
#include "../../../remora-hal/pin/pin.h"

/**
 * @class Stepgen
 * @brief Stepper motor control module for handling pulse generation.
 *
 * Software step generator in the Base thread.  STEP is held high for
 * "Step Ticks" ticks and low for at least as long; DIR changes "Dir Setup
 * Ticks" ticks before the next STEP edge.  Defaults (1 / 1) at a 40 kHz base
 * thread: 25 µs pulse, 25 µs dir setup, max 20 kHz.  Use a HAL hardware
 * stepgen, where the HAL provides one, for higher rates and exact µs timing.
 *
 * "Enable Active": "Low" (default) or "High", the enable pin level that
 * turns the driver on; it depends on the driver and its wiring.
 */
class Stepgen : public Module
{
private:

	int jointNumber;               			/**< LinuxCNC joint number */
	const char* enable;            			/**< Pin for enabling the stepper motor */
	const char* step;              			/**< Pin for generating step pulses */
	const char* direction;         			/**< Pin for setting direction */
	int32_t stepBit;               			/**< Position in the DDS accumulator that triggers a step pulse */

	volatile int32_t* ptrFrequencyCommand; 	/**< Pointer to the frequency command data */
	volatile int32_t* ptrFeedback; 			/**< Pointer for feedback data */
	volatile uint8_t* ptrJointEnable; 		/**< Pointer for joint enable data */

	Pin enablePin, stepPin, directionPin; 	/**< Pins for controlling the motor's enable, step, and direction */

	int32_t rawCount;              			/**< The current position raw count (not used yet) */
	int32_t DDSaccumulator;        			/**< The Direct Digital Synthesis (DDS) accumulator */
	float frequencyScale;          			/**< Frequency scale factor */
	int32_t frequencyCommand;      			/**< The frequency command from LinuxCNC */
	int32_t DDSaddValue;           			/**< Value added to the DDS accumulator */

	int mask;                      			/**< Mask for enabling the step generator for specific joint */

	bool isEnabled;                			/**< Flag indicating whether the step generator is enabled */
	bool enableActiveHigh;         			/**< enable pin level that turns the driver on */
	bool isForward;                			/**< Current direction (forward or backward) */
	bool isStepping;               			/**< Flag indicating whether stepping is occurring */
	volatile bool* ptrSafe;        			/**< Remora::outputsSafe */

	// Pulse timing, in base-thread ticks
	int stepTicks;                 			/**< STEP high (and minimum low) time */
	int dirSetupTicks;             			/**< DIR change to next STEP edge */
	int highLeft;                  			/**< ticks of STEP high remaining */
	int lowLeft;                   			/**< ticks of minimum STEP low remaining */
	int dirLeft;                   			/**< ticks of DIR setup remaining */
	int32_t pending;               			/**< steps owed by the DDS, signed */
	bool dirState;                 			/**< level last written to DIR */
	bool dirKnown;                 			/**< DIR has been written */

	void makePulses();             			/**< Generates step pulses */
	void stopPulses();             			/**< Stops the pulse generation */

public:

	Stepgen(int32_t _threadFreq, int _jointNumber, const char* _enable, const char* _step, const char* _direction, int _stepBit, volatile int32_t &_ptrFrequencyCommand, volatile int32_t &_ptrFeedback, volatile uint8_t &_ptrJointEnable, bool _usesModulePost);
	static std::shared_ptr<Module> create(const JsonObject& config, Remora* instance);

	void update(void) override;
	void updatePost(void) override;
	void slowUpdate(void) override;
	void setEnabled(bool state);
	void setEnableActiveHigh(bool high);
	void setSafePointer(volatile bool* p) { ptrSafe = p; }
	void setTiming(int stepTicks_, int dirSetupTicks_) { stepTicks = stepTicks_; dirSetupTicks = dirSetupTicks_; }

};

#endif // STEPGEN_H
