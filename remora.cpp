/*
    Remora is a free, opensource LinuxCNC component and Programmable Realtime
	Unit (PRU) firmware to implement a LinuxCNC based CNC controller.
	Copyright (C) 2025 Scott Alford (scotta)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

#include "remora.h"
#include "../irqHandlers.h"
#include "halHooks.h"
#include "interrupt/interrupt.h"
#include "json/jsonConfigHandler.h"

// unions for TX and RX data
volatile txData_t txData;
volatile rxData_t rxData;

Remora::Remora(std::shared_ptr<CommsHandler> commsHandler,
               std::unique_ptr<pruTimer> baseTimer,
               std::unique_ptr<pruTimer> servoTimer,
               std::unique_ptr<pruTimer> serialTimer)
	: currentState(ST_SETUP),
	  prevState(ST_SETUP),
	  ptrTxData(&txData),
	  ptrRxData(&rxData),
	  reset(false),
	  configHandler(nullptr),
	  comms(std::move(commsHandler)),
	  baseThread(nullptr),
	  servoThread(nullptr),
	  serialThread(nullptr),
	  onLoad(),
	  baseFreq(baseTimer->getFrequency()),
	  servoFreq(servoTimer->getFrequency()),
	  serialFreq(serialTimer ? serialTimer->getFrequency() : 0),
	  remoraStatus(0),
	  fatalErrorHandled(false),
	  outputsSafe(true),
	  forceSafe(false),
	  threadsRunning(false)
{
	configHandler = std::make_unique<JsonConfigHandler>(this);

    // JSON may have updated baseFreq/servoFreq via setBaseFreq/setServoFreq.
    // Sync those values back to the timer objects now, before they are moved into
    // the threads and started — pruTimer::setFrequency() with timerRunning=false
    // just updates the frequency field, so the correct rate is used on first startTimer().
    // The timer may round the frequency to what its hardware can produce; read
    // it back so modules (e.g. stepgen DDS scaling) use the real thread rate.
    baseTimer->setFrequency(baseFreq);
    servoTimer->setFrequency(servoFreq);
    baseFreq  = baseTimer->getFrequency();
    servoFreq = servoTimer->getFrequency();

    comms->setOutputsSafe(&outputsSafe, &forceSafe);
    comms->setRxData(ptrRxData);
    comms->setTimeoutCycles((servoFreq * Config::commsTimeoutMs) / 1000u);

    updateHeader();

    // comms->init() and comms->start() are intentionally NOT called here.
    // On RP2350, comms runs on Core 1; core1_entry() in main.cpp calls them
    // so that DMA and GPIO IRQs are registered on Core 1's NVIC.

    baseThread = std::make_unique<pruThread>("BaseThread");
    baseTimer->setOwner(baseThread.get());
    baseThread->setTimer(std::move(baseTimer));

    servoThread = std::make_unique<pruThread>("ServoThread");
    servoTimer->setOwner(servoThread.get());
    servoThread->setTimer(std::move(servoTimer));

    if (serialTimer) {
        serialThread = std::make_unique<pruThread>("SerialThread");
        serialTimer->setOwner(serialThread.get());      // before the move — serialTimer is null afterwards
        serialThread->setTimer(std::move(serialTimer));
    }

    servoThread->registerModule(comms);
}

void Remora::updateHeader()
{
    // The header is a fixed value; status travels in its own byte so the
    // host's header check never depends on the board's error state.
    ptrTxData->header = Config::pruData;
    ptrTxData->status = remoraStatus;
}

void Remora::transitionToState(State newState)
{
    if (currentState != newState) {
        printStateEntry(newState);
        prevState = currentState;
        currentState = newState;
    }
}

void Remora::printStateEntry(State state)
{
    const char* stateNames[] = {
        "Setup", "Start", "Idle", "Running", "Stop", "Reset", "System Reset"
    };
    printf("\n## Transitioning to %s state\n", stateNames[state]);
}

void Remora::handleSetupState()
{
    loadModules();
    transitionToState(ST_START);
}

void Remora::handleStartState()
{
    for (const auto& module : onLoad) {
        if (module) {
            module->configure();
        }
    }

    if (!threadsRunning) {
        startThread(servoThread, "Servo");
        startThread(baseThread, "Base");
        threadsRunning = true;
        hal_watchdog_start();
    }

    transitionToState(ST_IDLE);
}

void Remora::handleIdleState()
{
    if (comms->getStatus()) {
        transitionToState(ST_RUNNING);
    }
}

void Remora::handleRunningState()
{
    if (!comms->getStatus()) {
        transitionToState(ST_RESET);
    }
    // Reset requests are handled in run() for every state.
}

void Remora::handleResetState()
{
    // Communication was lost.  Go safe first, then clear the stale commands.
    outputsSafe = true;
    printf("Comms lost — outputs to safe state, resetting rxBuffer\n");
    resetBuffer(ptrRxData->rxBuffer, Config::dataBuffSize);
    transitionToState(ST_IDLE);
}

void Remora::handleSysResetState()
{
    forceSafe = true;
    outputsSafe = true;
    HAL_NVIC_SystemReset();
}

void Remora::startThread(const std::unique_ptr<pruThread>& thread, const char* name)
{
    printf("\nStarting the %s thread\n", name);
    thread->startThread();
}

void Remora::resetBuffer(volatile uint8_t* buffer, size_t size)
{
    memset((void*)buffer, 0, size);
}

void Remora::run()
{
    while (true) {
        updateHeader();
        hal_watchdog_service();     // optional HAL hardware watchdog (halHooks.h)
        hal_main_loop_tasks();      // optional HAL main-loop work, e.g. polling a network stack

        // Reset request (Reset Pin module, rising edge, latched).  Honoured in
        // every state, including Idle with comms down and after a fatal error,
        // so the host can recover a board whose link is broken.  The flag can
        // only be set once the servo thread runs (after Start).
        if (reset && currentState != ST_SYSRESET) {
            transitionToState(ST_SYSRESET);
        }
        if (currentState == ST_SYSRESET) {
            handleSysResetState();      // does not return
        }

        if (remoraStatus & 0x80) {
            forceSafe = true;
            outputsSafe = true;
            if (!fatalErrorHandled) {
                printf("Fatal error detected. Halting Remora state machine.\n");
                fatalErrorHandled = true;
            }

            continue;   // comms runs on Core 1 (RP2350) or in hal_main_loop_tasks()
        }

        switch (currentState) {
            case ST_SETUP:
                handleSetupState();
                break;
            case ST_START:
                handleStartState();
                break;
            case ST_IDLE:
                handleIdleState();
                break;
            case ST_RUNNING:
                handleRunningState();
                break;
            case ST_RESET:
                handleResetState();
                break;
            case ST_SYSRESET:
                handleSysResetState();
                break;
            default:
                printf("Error: Invalid state\n");
                break;
        }

        // comms->tasks() is not called here: comms runs on Core 1 (RP2350) or is
        // polled by the HAL in hal_main_loop_tasks() (single-core HALs).
    }
}

void Remora::loadModules()
{
    ModuleFactory* factory = ModuleFactory::getInstance();
    JsonArray modules = configHandler->getModules();
    if (modules.isNull()) {
      // Log something about missing modules or return early
    }

    printf("\nCreating modules from config\n");

    for (size_t i = 0; i < modules.size(); i++) {
        if (modules[i]["Thread"].is<const char*>() && modules[i]["Type"].is<const char*>()) {
            const char* threadName = modules[i]["Thread"];
            const char* moduleType = modules[i]["Type"];
            uint32_t threadFreq = 0;

            // Determine the thread frequency based on the thread name
            if (strcmp(threadName, "Servo") == 0) {
                threadFreq = servoFreq;
            } else if (strcmp(threadName, "Base") == 0) {
                threadFreq = baseFreq;
            }

            // Add the "ThreadFreq" key and its value to the module's JSON object
            modules[i]["ThreadFreq"] = threadFreq;

            // Create module using factory
            std::shared_ptr<Module> _mod = factory->createModule(threadName, moduleType, modules[i], this);

            // Check if the module creation was successful
            if (!_mod) {
                printf("Error: Failed to create module of type '%s' for thread '%s'. Skipping registration.\n",
                        moduleType, threadName);
                continue; // Skip to the next iteration
            }

            bool _modPost = _mod->getUsesModulePost();

            if (strcmp(threadName, "Servo") == 0) {
                servoThread->registerModule(_mod);
                if (_modPost) {
                    servoThread->registerModulePost(_mod);
                }
            }
            else if (strcmp(threadName, "Base") == 0) {
                baseThread->registerModule(_mod);
                if (_modPost) {
                    baseThread->registerModulePost(_mod);
                }
            }
            else {
                onLoad.push_back(std::move(_mod));
            }
        }
    }
}
