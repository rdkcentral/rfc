#ifndef RFC_SECURE_WRAPPER_TEST_H
#define RFC_SECURE_WRAPPER_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

void configureSecureSystemMock(int enabled, int telemetryResult);
unsigned int getTelemetryNotificationCount(void);
unsigned int getAccountNotificationCount(void);

#ifdef __cplusplus
}
#endif

#endif
