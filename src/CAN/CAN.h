#pragma once
#include <Arduino.h>

// Like Serial, but sends the text over CAN. Works after uds_server_init()
class CANPrint : public Print {
public:
    void begin(uint32_t _id);

    using Print::write;
    size_t write(uint8_t c) override;
    size_t write(const uint8_t *data, size_t size) override;

private:
    uint32_t id = 0;
    bool offline = false;
};

extern CANPrint CAN;
