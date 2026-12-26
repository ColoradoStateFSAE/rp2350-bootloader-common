#pragma once
#include <Arduino.h>
#include <EEPROM.h>
#include <string>
#include <array>
#include <constants.h>
#include "flash_layout.h"

class BootloaderSettings {
public:
    static constexpr uint32_t ADDR            = 0;
    static constexpr uint32_t SIZE            = 256;
    static constexpr uint32_t MAGIC           = 0xD8EF5197;
    static constexpr uint16_t VERSION         = 1;

    static constexpr uint32_t UDS_FUNC_ID     = 0x7DF;
    static constexpr uint32_t UDS_BASE_ID     = 0x4000;
    static constexpr uint32_t UDS_MAX_DEVICES = 16;

    static constexpr int NAME_LENGTH          = 32;
    static constexpr int SHA256_SIZE          = 32;
    using SHA256 = std::array<uint8_t, SHA256_SIZE>;

    struct Data {
        uint32_t magic = 0;
        uint16_t version = 0;

        uint32_t id = 0;
        char name[NAME_LENGTH] = {0};

        uint32_t applicationSize = 0;
        SHA256 sha256 = {0};
        bool recovery = true;
    };

    BootloaderSettings() = default;
    BootloaderSettings(uint32_t _id, std::string _name);

    bool begin();
    void reset();
    uint32_t size();

    uint32_t getId();
    std::string getName();

    void setApplicationSize(uint32_t size);
    uint32_t getApplicationSize();

    void setSHA256(const SHA256& sha256);
    SHA256 getSHA256();

    void setRecovery(bool state);
    bool isRecovery();

private:
    void applyDefaults();
    void save();

    bool hasDefaults = false;
    uint32_t id = 0;
    std::string name;

    Data data;
};
