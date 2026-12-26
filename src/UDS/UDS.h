#pragma once
#include <ACAN2515.h>
#include <iso14229.h>
#include <BootloaderSettings/BootloaderSettings.h>
#include "../constants.h"

extern bool uds_tx_enabled;

void uds_server_init(ACAN2515 &_can, BootloaderSettings &_settings);
void isotp_recv(const CANMessage &msg);
void uds_server_poll();
UDSErr_t uds_user_event(UDSServer_t *srv, UDSEvent_t ev, void *arg);
