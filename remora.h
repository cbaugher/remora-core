#ifndef REMORA_H
#define REMORA_H

#include <memory>
#include <vector>

#include <ArduinoJson.h>

#include "configuration.h"
#include "data.h"
#include "remoraStatus.h"
#include "comms/commsInterface.h"
#include "modules/moduleFactory.h"
#include "modules/moduleList.h"
#include "thread/pruThread.h"

#define MAJOR_VERSION 	2
#define MINOR_VERSION	1
#define PATCH			0

class CommsHandler;
class JsonConfigHandler;

class Remora {
private:

    enum State {
        ST_SETUP = 0,
        ST_START,
        ST_IDLE,
        ST_RUNNING,
        ST_STOP,
        ST_RESET,
        ST_SYSRESET
    };

    State currentState;
    State prevState;

    volatile txData_t*  ptrTxData;
    volatile rxData_t*  ptrRxData;
    volatile bool reset = false;

    std::unique_ptr<JsonConfigHandler> configHandler;
    std::shared_ptr<CommsHandler> comms;

    std::unique_ptr<pruThread> baseThread;
    std::unique_ptr<pruThread> servoThread;
    std::unique_ptr<pruThread> serialThread;
    std::vector<std::shared_ptr<Module>> onLoad;

    uint32_t baseFreq;
    uint32_t servoFreq;
    uint32_t serialFreq;

    uint8_t remoraStatus = 0;
    bool fatalErrorHandled = false;

    // True while outputs must be held in their safe state: before the host
    // has connected, after a comms timeout, while the host has not set
    // Config::flagHostEnable, and during reset.  Written by the servo thread
    // (CommsHandler) and the state machine; read by output modules.
    volatile bool outputsSafe = true;
    volatile bool forceSafe = false;     // latched on fatal error / system reset

    bool threadsRunning = false;

    void updateHeader();
    void transitionToState(State);
	void printStateEntry(State);
    void handleSetupState();
    void handleStartState();
    void handleIdleState();
    void handleRunningState();
    void handleResetState();
    void handleSysResetState();
    void startThread(const std::unique_ptr<pruThread>&, const char*);
    void resetBuffer(volatile uint8_t*, size_t);
    void loadModules();

public:

    Remora(std::shared_ptr<CommsHandler> commsHandler,
           std::unique_ptr<pruTimer> baseTimer,
           std::unique_ptr<pruTimer> servoTimer,
           std::unique_ptr<pruTimer> serialTimer = nullptr);

    void run();
	
    // Store freq for now; the Remora constructor syncs it to the timer after JSON loads,
    // before startTimer() is called. Changing frequency at runtime (after threads are
    // running) would additionally require pruThread::setFrequency() — not yet implemented.
    void setBaseFreq(uint32_t freq)  { baseFreq  = freq; }
    void setServoFreq(uint32_t freq) { servoFreq = freq; }
    uint32_t getBaseFreq(void)  { return baseFreq; }
    uint32_t getServoFreq(void) { return servoFreq; }    
    void setStatus(uint8_t status) { remoraStatus = status; }
    uint8_t getStatus() { return remoraStatus; }

    volatile txData_t* getTxData() { return &txData; }
    volatile rxData_t* getRxData() { return &rxData; }
    volatile bool* getReset() { return &reset; }
    volatile bool* getOutputsSafe() { return &outputsSafe; }
    bool isRunning() const { return currentState == ST_RUNNING; }
    pruThread* getSerialThread() { return serialThread.get(); }
};

#endif
