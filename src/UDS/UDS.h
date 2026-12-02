#pragma once
#include <ACAN2515.h>
#include <iso14229.h>
#include <BootloaderSettings/BootloaderSettings.h>

extern UDSServer_t srv;
extern UDSTpISOTpC_t tp;
extern ACAN2515 can;

void uds_server_init(ACAN2515 &_can, BootloaderSettings &_settings);
void isotp_recv(UDSTpISOTpC_t *tp, const CANMessage &msg);
