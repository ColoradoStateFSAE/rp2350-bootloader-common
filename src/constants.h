#pragma once
#include <cstdint>

const uint32_t KB                = 1024;
const uint32_t MB                = KB * KB;

const int CAN_SCK_PIN               = 10;
const int CAN_MOSI_PIN              = 11;
const int CAN_MISO_PIN              = 12;
const int CAN_CS                    = 9;
const int CAN_INT                   = 8;

const uint32_t QUARTZ_FREQUENCY     = 16UL * 1000UL * 1000UL;
const uint32_t CAN_BITRATE          = 1000000;

// UDS
const uint32_t UDS_FUNC_ID          = 0x7DF;
const uint32_t UDS_BASE_ID          = 0x4000;
const uint32_t UDS_MAX_DEVICES      = 16;

// Reported to the tester when a session starts
const uint16_t UDS_P2_MS            = 1000; // longest time until an answer
const uint32_t UDS_P2_STAR_MS       = 5000; // the same after a ResponsePending (0x78)

// maxNumberOfBlockLength: whole TransferData (0x36) request = SID + blockSequenceCounter + data
const uint16_t MAX_BLOCK_LENGTH = 2 + 2048;
const uint32_t CHUNK_SIZE = 16 * KB;

// RoutineControl routineStatusRecord of ROUTINE_CHECK_INTEGRITY
const uint8_t STATUS_CORRECT = 0x01;
const uint8_t STATUS_SHA256_MISMATCH = 0x02;

// Flash layout
const uint32_t FLASH_BASE        = 0x10000000;
const uint32_t FLASH_SIZE        = 2 * MB;
const uint32_t BOOT_SIZE         = 128 * KB;
const uint32_t EEPROM_SIZE       = 4 * KB;
const uint32_t EEPROM_BASE       = FLASH_BASE + FLASH_SIZE - EEPROM_SIZE;
const uint32_t APPLICATION_BASE  = FLASH_BASE + BOOT_SIZE;
const uint32_t APPLICATION_SIZE  = EEPROM_BASE - APPLICATION_BASE;
const uint32_t APP_VECTOR_OFFSET = 0x3000;

const uint32_t FLASH_TIMEOUT_MS = 1000;

// Time to wait before booting to application
static constexpr uint32_t BOOT_WINDOW_MS = 250;
