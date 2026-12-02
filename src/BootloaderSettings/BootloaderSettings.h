#pragma once
#include <Arduino.h>
#include <EEPROM.h>
#include <string>
#include <array>

class BootloaderSettings {
public:
    static constexpr int NAME_LENGTH = 16;
    static constexpr int SHA256_SIZE = 32;
    using SHA256 = std::array<uint8_t, SHA256_SIZE>;

    static constexpr uint32_t MAGIC   = 0xD8EF5197;
    static constexpr uint16_t VERSION = 1;

    struct Data {
        uint32_t magic = 0;
        uint16_t version = 0;
        uint32_t id = 0;
        char name[NAME_LENGTH] = {0};
        bool recovery = true;
        uint32_t applicationSize = 0;
        SHA256 sha256 = {0};
    };

    BootloaderSettings(uint32_t _id, std::string _name, uint32_t _eepromAddr = 0);

    void begin();
    void reset();
    uint32_t size();

    uint32_t getId();
    std::string getName();

    void setApplicationSize(uint32_t size);
    uint32_t getApplicationSize();

    void setApplicationSHA256(const SHA256& sha256);
    SHA256 getApplicationSHA256();

    void setRecovery(bool state);
    bool isRecovery();

private:
    void save();
    void applyDefaults();

    uint32_t id;
    std::string name;
    uint32_t address;
    Data data;
};
