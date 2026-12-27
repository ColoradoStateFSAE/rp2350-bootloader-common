#pragma once
#include <Arduino.h>
#include <EEPROM.h>
#include <string>
#include <array>
#include "constants.h"

class BootloaderSettings {
public:
    static constexpr uint32_t ADDR            = 0;
    static constexpr uint32_t SIZE            = 256;
    static constexpr uint32_t MAGIC           = 0xD8EF5197;
    static constexpr uint16_t VERSION         = 1;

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

        uint32_t bitrate = 0;
    };

    // Application: false if there are no settings
    bool begin();
    // Bootloader: overwrites these three, keeps the rest
    void begin(uint32_t id, const char *name, uint32_t bitrate);
    uint32_t size();

    uint32_t getId();
    std::string getName();
    uint32_t getBitrate();

    void setApplicationSize(uint32_t size);
    uint32_t getApplicationSize();

    void setSHA256(const SHA256& sha256);
    SHA256 getSHA256();

    bool applicationMatches(const SHA256& sha256);
    bool applicationMatches();

    void setRecovery(bool state);
    bool isRecovery();

private:
    void save();

    Data data;
};
