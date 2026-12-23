#ifndef RFC_IARM_TEST_STATE_H
#define RFC_IARM_TEST_STATE_H

#include "libIBus.h"
#include <string>
#include <vector>

struct IarmTestState {
    int registered = 1;
    IARM_Result_t initResult = IARM_RESULT_SUCCESS;
    IARM_Result_t connectResult = IARM_RESULT_SUCCESS;
    unsigned int initCalls = 0;
    unsigned int connectCalls = 0;
    unsigned int registerCalls = 0;
    unsigned int isConnectedCalls = 0;
    IARM_EventHandler_t handler = nullptr;
    IARM_Result_t cleanupResult = IARM_RESULT_SUCCESS;
    std::vector<std::string> cleanupCalls;
    std::string unregisterOwner;
    IARM_EventId_t unregisterEvent = 0;
};

extern IarmTestState iarmTestState;

#endif
