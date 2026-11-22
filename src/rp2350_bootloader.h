#pragma once
#include <Arduino.h>
#include <ACAN2515.h>
#include <string>
#include "constants.h"
#include "flash_layout.h"
#include "dbc/bootloader/bootloader.h"

const uint8_t MUX_ANNOUNCE      = 1;
const uint8_t MUX_REQUEST       = 2;
const uint8_t MUX_REQUEST_OK    = 3;
const uint8_t MUX_ERASE         = 4;
const uint8_t MUX_ERASE_OK      = 5;
const uint8_t MUX_WRITE         = 6;
const uint8_t MUX_WRITE_OK      = 7;

// Custom 6 bit character encoding
uint8_t encodeChar(char c) {
    if (c >= 'a' && c <= 'z') c -= 32; 
    if (c >= 'A' && c <= 'Z') return c - 'A' + 1;
    if (c >= '0' && c <= '9') return c - '0' + 27;
    if (c == '_') return 37;
    if (c == '-') return 38;
    if (c == ' ') return 39;
    return 0;
}

CANMessage getAnnounceMsg(std::string name) {
    std::string name = string(NAME).substr(0, 8);
    name.resize(8, '\0');

    bootloader_bootloader_t message;
    bootloader_bootloader_init(&message);

    message.s0 = bootloader_bootloader_s0_encode(MUX_ANNOUNCE);
    message.cpu_temperature = bootloader_bootloader_cpu_temperature_encode(analogReadTemp());
    message.c0 = bootloader_bootloader_c0_encode(encodeChar(name[0]));
    message.c1 = bootloader_bootloader_c1_encode(encodeChar(name[1]));
    message.c2 = bootloader_bootloader_c2_encode(encodeChar(name[2]));
    message.c3 = bootloader_bootloader_c3_encode(encodeChar(name[3]));
    message.c4 = bootloader_bootloader_c4_encode(encodeChar(name[4]));
    message.c5 = bootloader_bootloader_c5_encode(encodeChar(name[5]));
    message.c6 = bootloader_bootloader_c6_encode(encodeChar(name[6]));
    message.c7 = bootloader_bootloader_c7_encode(encodeChar(name[7]));

    CANMessage msg;
    msg.id  = ID;
    msg.len = BOOTLOADER_BOOTLOADER_LENGTH;
    bootloader_bootloader_pack(msg.data, &message, sizeof(msg.data));
    return msg;
}
