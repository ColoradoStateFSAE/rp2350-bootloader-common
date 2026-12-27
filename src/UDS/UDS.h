#pragma once
#include <ACAN2515.h>
#include <iso14229.h>
#include "BootloaderSettings/BootloaderSettings.h"

// CAN TX control
extern bool uds_tx_enabled;

// Programming is allowed when true
extern bool uds_programming_preconditions_met;

void uds_server_init(ACAN2515 &_can, BootloaderSettings &_settings);
void isotp_recv(const CANMessage &msg);
void uds_server_poll();
uint8_t uds_session_type(); // diagnosticSessionType, once the answer to the change is sent
UDSErr_t uds_user_event(UDSServer_t *srv, UDSEvent_t ev, void *arg);
