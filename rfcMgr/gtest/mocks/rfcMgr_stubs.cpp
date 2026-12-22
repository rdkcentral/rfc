/*##############################################################################
# If not stated otherwise in this file or this component's LICENSE file the
# following copyright and licenses apply:
#
# Copyright 2020 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
##############################################################################
*/

#include "libIBus.h"
#include "iarm_test_state.h"
#include <cstdlib> 

IarmTestState iarmTestState;

IARM_Result_t IARM_Bus_Init(const char *name)
{
    ++iarmTestState.initCalls;
    IARM_Result_t retCode = iarmTestState.initResult;
    if (name == NULL) {
        retCode = IARM_RESULT_INVALID_PARAM;
    }
    return retCode;
}

IARM_Result_t IARM_Bus_Connect(void)
{
    ++iarmTestState.connectCalls;
    IARM_Result_t retCode = iarmTestState.connectResult;
    if (retCode == IARM_RESULT_SUCCESS || retCode == IARM_RESULT_INVALID_STATE) {
        iarmTestState.registered = 1;
    }
    return retCode;
}

IARM_Result_t IARM_Bus_Disconnect(void)
{
    iarmTestState.cleanupCalls.push_back("disconnect");
    return iarmTestState.cleanupResult;
}

IARM_Result_t IARM_Bus_Term(void)
{
    iarmTestState.cleanupCalls.push_back("term");
    return iarmTestState.cleanupResult;
}

IARM_Result_t IARM_Bus_IsConnected(const char *memberName, int *isRegistered)
{
    ++iarmTestState.isConnectedCalls;
    IARM_Result_t retCode = IARM_RESULT_SUCCESS;
    if (memberName == NULL) {
        retCode = IARM_RESULT_INVALID_PARAM;
        *isRegistered = 0;
    } else {
        *isRegistered = iarmTestState.registered;
    }

    return retCode;
}

IARM_Result_t IARM_Bus_RegisterEventHandler(const char* ownerName, IARM_EventId_t eventId, IARM_EventHandler_t handler)
{
    ++iarmTestState.registerCalls;
    iarmTestState.handler = handler;
    IARM_Result_t retCode = IARM_RESULT_SUCCESS;
    return retCode;
}
IARM_Result_t IARM_Bus_UnRegisterEventHandler(const char* ownerName, IARM_EventId_t eventId)
{
    iarmTestState.cleanupCalls.push_back("unregister");
    iarmTestState.unregisterOwner = ownerName;
    iarmTestState.unregisterEvent = eventId;
    return iarmTestState.cleanupResult;
}
