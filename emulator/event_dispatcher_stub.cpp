#include "event_dispatcher.hpp"

// The event dispatcher runs on core 1 using the PIO, neither of which is emulated

EventDispatcher::EventDispatcher()
{
    // nothing to see here
}

bool EventDispatcher::is_dispatcher_running()
{
    return false;
}
