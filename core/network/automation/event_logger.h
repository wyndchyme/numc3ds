#ifndef NUMC3DS_AUTOMATION_EVENT_LOGGER_H
#define NUMC3DS_AUTOMATION_EVENT_LOGGER_H

#include "../../eventing/native_event.h"

namespace automation {

using EventResponseSink = void (*)(const NativeGstdString &response);

int install_event_logger(EventResponseSink sink);
void event_logger_set_connected(bool connected);
void event_logger_subscribe(void *body);
void event_logger_unsubscribe(void *body);
// returns false when recording or serialization could not allocate its storage
bool event_logger_tick();

}

#endif
