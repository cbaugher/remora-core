#include <cstdio>
#include <algorithm>
#include "pruThread.h"
#include "../modules/module.h"

pruThread::pruThread(const std::string& _name)
    : threadName(_name)
{}

void pruThread::setTimer(std::unique_ptr<pruTimer> _timer)
{
	timerPtr = std::move(_timer);
    timerPtr->setOwner(this);
}

bool pruThread::executeModules()
{
    for (const auto& module : modules) if (module) module->runModule();
    if (hasModulesPost) for (const auto& module : modulesPost) if (module) module->runModulePost();
    return true;
}

bool pruThread::registerModule(std::shared_ptr<Module> module)
{
    if (!module) return false;
    modules.push_back(module);
    return true;
}

bool pruThread::registerModulePost(std::shared_ptr<Module> module)
{
    if (!module) return false;
    hasModulesPost = true;
    modulesPost.push_back(module);
    return true;
}

bool pruThread::unregisterModule(std::shared_ptr<Module> module)
{
    if (!module) return false;

    auto iter = std::remove_if(modules.begin(), modules.end(),
        [&module](const std::shared_ptr<Module>& mod) {
            return mod == module;
        });
    modules.erase(iter, modules.end());

    auto postIter = std::remove_if(modulesPost.begin(), modulesPost.end(),
        [&module](const std::shared_ptr<Module>& mod) {
            return mod == module;
        });
    modulesPost.erase(postIter, modulesPost.end());

    hasModulesPost = !modulesPost.empty();

    return true;
}

bool pruThread::startThread()
{
    if (isRunning()) return true;
    setThreadRunning(true);
    setThreadPaused(false);
	timerPtr->configTimer();
    timerPtr->startTimer();
    return true;
}

void pruThread::stopThread()
{
    setThreadRunning(false);
    setThreadPaused(false);
    timerPtr->stopTimer();
}

// Runs in the thread's timer ISR on every tick.  The flags are read relaxed:
// an acquire load is a DMB on Cortex-M, and a DMB here waits for the timer
// ISR's own status-flag write to reach the peripheral (about 100 CPU cycles
// on the i.MX RT1062), which a relaxed load lets the module code overlap.
// Nothing is published through these flags: they only gate the tick, and a
// change made from thread mode (or the other core) is seen on a later tick.
bool pruThread::update()
{
    if (!threadRunning.load(std::memory_order_relaxed) ||
        threadPaused.load(std::memory_order_relaxed)) return true;
    return executeModules();
}

void pruThread::pauseThread() { setThreadPaused(true); }
void pruThread::resumeThread() { setThreadPaused(false); }
const std::string& pruThread::getName() const { return threadName; }
uint32_t pruThread::getFrequency() const { return timerPtr ? timerPtr->getFrequency() : 0; }
