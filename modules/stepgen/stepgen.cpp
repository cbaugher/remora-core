#include "stepgen.h"
#include "../moduleConfig.h"
#include "../../halHooks.h"


std::shared_ptr<Module> Stepgen::create(const JsonObject& config, Remora* instance)
	{
	    const char* comment = ModuleConfig::strOr(config["Comment"], "Stepgen");
	    uint32_t threadFreq = config["ThreadFreq"] | 0;
	    // Pulse timing in Base-thread ticks (25 µs each at 40 kHz).
	    int stepTicks = config["Step Ticks"] | 1;
	    int dirSetupTicks = config["Dir Setup Ticks"] | 1;

	    printf("%s\n", comment);

	    if (threadFreq == 0) {
	        printf("Error: Stepgen must run in the Base thread. Module not created.\n");
	        return nullptr;
	    }
	    if (stepTicks < 1 || stepTicks > 1000 || dirSetupTicks < 1 || dirSetupTicks > 1000) {
	        printf("Error: Stepgen \"Step Ticks\" and \"Dir Setup Ticks\" must be 1-1000. Module not created.\n");
	        return nullptr;
	    }

	    int joint = config["Joint Number"] | -1;
	    const char* enable = ModuleConfig::strOr(config["Enable Pin"], "");
	    const char* step = ModuleConfig::strOr(config["Step Pin"], "");
	    const char* dir = ModuleConfig::strOr(config["Direction Pin"], "");
	    const char* enableActive = ModuleConfig::strOr(config["Enable Active"], "Low");
	    bool enableActiveHigh = false;
	    if (!strcmp(enableActive, "High") || !strcmp(enableActive, "high")) {
	        enableActiveHigh = true;
	    } else if (strcmp(enableActive, "Low") && strcmp(enableActive, "low")) {
	        printf("Error: Stepgen \"Enable Active\" must be \"Low\" or \"High\". Module not created.\n");
	        return nullptr;
	    }

	    if (!ModuleConfig::slotOk("Stepgen", "Joint Number", joint, Config::joints)) {
	        return nullptr;
	    }

	    // Configure pointers to data source and feedback location
	    volatile int32_t* ptrJointFreqCmd = &instance->getRxData()->jointFreqCmd[joint];
	    volatile int32_t* ptrJointFeedback = &instance->getTxData()->jointFeedback[joint];
	    volatile uint8_t* ptrJointEnable = &instance->getRxData()->jointEnable;

	    // Pulses are held for whole ticks now, so the post-update pass that
	    // used to end each pulse a few hundred ns later is not used.
	    bool usesModulePost = false;

	    // Create the step generator and register it in the thread
	    auto stepgen = std::make_unique<Stepgen>(threadFreq, joint, enable, step, dir, Config::stepBit, *ptrJointFreqCmd, *ptrJointFeedback, *ptrJointEnable, usesModulePost);
	    stepgen->setSafePointer(instance->getOutputsSafe());
	    stepgen->setTiming(stepTicks, dirSetupTicks);
	    stepgen->setEnableActiveHigh(enableActiveHigh);
	    if (enable[0] != '\0') {
	        hal_register_safe_level(enable, !enableActiveHigh);   // disabled level
	        printf("Stepgen joint %d: enable %s active %s\n", joint, enable, enableActiveHigh ? "high" : "low");
	    }
	    printf("Stepgen joint %d: step %d tick(s), dir setup %d tick(s), max %lu steps/s\n",
	           joint, stepTicks, dirSetupTicks, (unsigned long)(threadFreq / (2u * (uint32_t)stepTicks)));
	    return stepgen;
	}

/**
 * @brief Constructor for the Stepgen class.
 * 
 * Initializes the step generator with the provided configuration parameters
 * and allocates the necessary pins for the step, direction, and enable signals.
 * 
 * @param _threadFreq The thread frequency used for scaling the frequency command.
 * @param _jointNumber The joint number for which the step generator is configured.
 * @param _enable The name of the pin used to enable the step generator.
 * @param _step The name of the pin used for stepping.
 * @param _direction The name of the pin used for direction.
 * @param _stepBit The number of bits used for the step value.
 * @param _ptrFrequencyCommand A reference to the frequency command data for the joint.
 * @param _ptrFeedback A reference to the feedback data for the joint.
 * @param _ptrJointEnable A reference to the joint enable data.
 */
Stepgen::Stepgen(int32_t _threadFreq, int _jointNumber, const char* _enable, const char* _step, const char* _direction, int _stepBit, volatile int32_t& _ptrFrequencyCommand, volatile int32_t& _ptrFeedback,  volatile uint8_t& _ptrJointEnable, bool _usesModulePost)
    : jointNumber(_jointNumber),
      enable(_enable),
      step(_step),
      direction(_direction),
      stepBit(_stepBit),
      ptrFrequencyCommand(&_ptrFrequencyCommand),
      ptrFeedback(&_ptrFeedback),
      ptrJointEnable(&_ptrJointEnable),
	  enablePin(_enable, OUTPUT),
      stepPin(_step, OUTPUT),
      directionPin(_direction, OUTPUT),
      rawCount(0),
      DDSaccumulator(0),
      frequencyScale(1.0f * (1 << _stepBit) / _threadFreq),  // Frequency scaling without unnecessary cast
      mask(1 << _jointNumber),  // Mask for checking the joint number
      isEnabled(false),
      enableActiveHigh(false),
      isForward(false),
      isStepping(false),
      ptrSafe(nullptr),
      stepTicks(1),
      dirSetupTicks(1),
      highLeft(0),
      lowLeft(0),
      dirLeft(0),
      pending(0),
      dirState(false),
      dirKnown(false)
{
	usesModulePost = _usesModulePost;
}

// Called by create() right after construction: drives the enable pin to
// its disabled level at once, so the driver stays off until the Base thread
// enables it.
void Stepgen::setEnableActiveHigh(bool high)
{
	enableActiveHigh = high;
	enablePin.set(!enableActiveHigh);
}

/**
 * @brief Updates the Stepgen by generating pulses.
 * 
 * This method generates pulses for stepping according to the current
 * frequency command and direction.
 */
void Stepgen::update()
{
    makePulses();  // Generate pulses for stepping and direction
}

/**
 * @brief Post-update method for the Stepgen.
 * 
 * This method stops any ongoing pulses after the update phase.
 */
void Stepgen::updatePost()
{
    stopPulses();  // Stop pulse generation after update
}

/**
 * @brief Performs a slow update (no operation in this case).
 * 
 * This is a placeholder for performing any slow or low-priority updates,
 * though it currently does nothing.
 */
void Stepgen::slowUpdate()
{
    // Currently no operation for slow update
}

/**
 * @brief Generates pulses for step and direction.
 * 
 * This method calculates the next step and updates the step and direction
 * pins accordingly. It uses the DDS (Direct Digital Synthesis) technique
 * to generate precise frequency-based stepping.
 */
void Stepgen::makePulses()
{
    // Disabled while the board is in its safe state (no host, comms lost,
    // host not enabled) as well as when LinuxCNC clears the joint enable.
    isEnabled = !(ptrSafe && *ptrSafe) && ((*(ptrJointEnable) & mask) != 0);
    if (!isEnabled)
    {
        enablePin.set(!enableActiveHigh);	// Disable the driver if not enabled
        stepPin.set(false);
        isStepping = false;
        highLeft = lowLeft = dirLeft = 0;
        pending = 0;
        return;
    }

    enablePin.set(enableActiveHigh);	// Enable the driver

    // DDS: one step each time bit stepBit of the accumulator toggles.
    frequencyCommand = *ptrFrequencyCommand;
    DDSaddValue = frequencyCommand * frequencyScale;

    int32_t stepNow = DDSaccumulator;
    DDSaccumulator += DDSaddValue;
    stepNow ^= DDSaccumulator;
    stepNow &= (1L << stepBit);

    if (stepNow)
    {
        // Steps owed.  Bounded: faster than the pulse timing allows is
        // dropped, and feedback counts only steps actually output.
        pending += (DDSaddValue > 0) ? 1 : -1;
        if (pending > 2)  pending = 2;
        if (pending < -2) pending = -2;
    }

    // STEP high for stepTicks ticks, then low for at least stepTicks ticks.
    if (highLeft > 0)
    {
        if (--highLeft == 0)
        {
            stepPin.set(false);
            isStepping = false;
            lowLeft = stepTicks - 1;   // this tick counts as the first low tick
        }
        return;
    }
    if (lowLeft > 0)
    {
        lowLeft--;
        return;
    }
    if (dirLeft > 0)
    {
        dirLeft--;
        return;
    }
    if (pending == 0)
    {
        return;
    }

    isForward = pending > 0;
    if (!dirKnown || isForward != dirState)
    {
        // Change DIR and wait dirSetupTicks before the next STEP edge.
        // The low time above already held the old DIR after the last step.
        directionPin.set(isForward);
        dirState = isForward;
        dirKnown = true;
        dirLeft = dirSetupTicks - 1;
        return;
    }

    stepPin.set(true);
    isStepping = true;
    highLeft = stepTicks;
    pending += isForward ? -1 : 1;
    rawCount += isForward ? 1 : -1;
    *ptrFeedback = rawCount;
}

/**
 * @brief Ends a step pulse.  Unused: pulses are ended in makePulses() after
 * "Step Ticks" ticks.  Kept for the Module interface.
 */
void Stepgen::stopPulses()
{
}

/**
 * @brief Enables or disables the Stepgen.
 * 
 * @param state The desired state of the Stepgen (true to enable, false to disable).
 */
void Stepgen::setEnabled(bool state)
{
    isEnabled = state;
}
