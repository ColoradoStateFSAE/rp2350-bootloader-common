#include "CAN.h"
#include "UDS/UDS.h"

CANPrint CAN;

void CANPrint::begin(uint32_t _id) {
    id = _id;
}

size_t CANPrint::write(uint8_t c) {
    return write(&c, 1);
}

// Up to 8 characters per frame. If nobody is on the bus, the text is dropped,
// and only the first dropped frame waits
size_t CANPrint::write(const uint8_t *data, size_t size) {
    if (id == 0 || !uds_tx_enabled) {
        return 0;
    }

    size_t sent = 0;
    while (sent < size) {
        const uint8_t len = min(size - sent, (size_t)8);
        offline = !can_send(id, data + sent, len, offline ? 0 : CAN_TX_TIMEOUT_MS);
        if (offline) {
            break;
        }
        sent += len;
    }
    return sent;
}
