#pragma once
#include <ACAN2515.h>
#include <iso14229.h>
#include "BootloaderSettings/BootloaderSettings.h"

// Unlocks all services. Only the bootloader uses this
extern bool bootloader_mode;

// CAN TX control
extern bool uds_tx_enabled;

// Programming is allowed when true
extern bool uds_programming_preconditions_met;

// Waits up to timeout_ms for space in the transmit buffer
bool can_send(uint32_t id, const uint8_t *data, uint8_t size, uint32_t timeout_ms);

void uds_server_init(ACAN2515 &_can, BootloaderSettings &_settings);
bool is_uds_frame(const CANMessage &msg);
bool uds_is_tester_frame(const CANMessage &msg);
void isotp_recv(const CANMessage &msg);
void uds_server_poll();
uint8_t uds_session_type();
UDSErr_t uds_user_event(UDSServer_t *srv, UDSEvent_t ev, void *arg);
