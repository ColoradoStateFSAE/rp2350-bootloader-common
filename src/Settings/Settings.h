#pragma once
#include <Arduino.h>
#include <EEPROM.h>
#include <string>

class Settings {
public:
    struct Data {
        uint32_t id = 0;
        char name[8] = {0};
        bool recovery = true;
        uint32_t applicationSize = 0;
        pico_sha256_state_t state;
    };

    Settings(uint32_t _id, std::string _name, uint32_t _address=0);

    void begin();
    void reset();
    uint32_t size();

    uint32_t getId();

    std::string getName();

    void setApplicationSize(uint32_t size);
    uint32_t getApplicationSize();

    void setApplicationCrc(uint32_t crc);
    uint32_t getApplicationCrc();

    void setRecovery(bool state);
    bool isRecovery();

private:
    void save();

    Data data;
    uint32_t address;
    uint32_t id;
    std::string name;

    uint8_t encodeChar(char c) {
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c >= 'A' && c <= 'Z') return c - 'A' + 1;
        if (c >= '0' && c <= '9') return c - '0' + 27;
        if (c == '_') return 37;
        if (c == '-') return 38;
        if (c == ' ') return 39;
        return 0;
    }
    
};
