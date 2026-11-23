#include "commsHandler.h"
#include "../../remora.h"

CommsHandler::CommsHandler() :
	data(false),
	noDataCount(0),
	timeoutCycles(100),
	status(false),
	outputsSafe(nullptr),
	forceSafe(nullptr),
	rxData(nullptr)
{
}

CommsHandler::~CommsHandler() {}

void CommsHandler::init() {
    interface->setDataCallback([this](bool dataReceived) {
        if (dataReceived) {
            this->setData(true);
        }
    });

    interface->init();
}

void CommsHandler::start() {
	interface->start();
}

// tasks is run in the main loop to do polling tasks, eg Ethernet, processing data etc
void CommsHandler::tasks() {
	interface->tasks();
}

// update is run in the servo thread to monitor communications and decide
// whether outputs may leave their safe state.
void CommsHandler::update() {
	if (data)
	{
		data = false;
		noDataCount = 0;
		status = true;
	}
	else if (noDataCount < timeoutCycles)
	{
		noDataCount++;
	}
	else
	{
		// No valid packet for Config::commsTimeoutMs: comms lost.
		status = false;
	}

	if (outputsSafe)
	{
		bool hostEnabled = rxData && (rxData->flags & Config::flagHostEnable);
		bool forced = forceSafe && *forceSafe;
		*outputsSafe = forced || !(status && hostEnabled);
	}
}
