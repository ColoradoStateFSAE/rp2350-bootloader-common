#pragma once
#include <Arduino.h>
#include <EEPROM.h>
#include <string>
#include <array>

class BootloaderSettings {
    const static int NAME_LENGTH = 16;
    const static int SHA256_SIZE = 32;

public:
    struct Data {
        uint8_t initialized = 1;
        uint32_t id = 0x00;
        char name[NAME_LENGTH] = {0};
        bool recovery = true;
        uint32_t applicationSize = 0;
        std::array<uint8_t, 32> sha256 = {0};
    };

    BootloaderSettings(uint32_t _id, std::string _name, uint32_t _eepromAddr = 0);

    void begin();
    void reset();
    uint32_t size();

    uint32_t getId();
    std::string getName();

    void setApplicationSize(uint32_t size);
    uint32_t getApplicationSize();

    void setApplicationSHA256(const std::array<uint8_t, 32>& sha256);
    std::array<uint8_t, 32> getApplicationSHA256();

    void setRecovery(bool state);
    bool isRecovery();

private:
    void save();

    Data data;
    uint32_t address;
    uint32_t id;
    std::string name;
};
