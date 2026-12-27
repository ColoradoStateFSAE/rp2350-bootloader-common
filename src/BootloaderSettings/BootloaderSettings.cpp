#include "BootloaderSettings.h"
#include <pico/sha256.h>

using namespace std;

bool BootloaderSettings::begin() {
    EEPROM.begin(EEPROM_SIZE);
    EEPROM.get(ADDR, data);

    if (data.magic != MAGIC || data.version != VERSION) {
        data = Data();
        return false;
    }
    return true;
}

void BootloaderSettings::begin(uint32_t id, const char *name, uint32_t bitrate) {
    begin();

    data.magic = MAGIC;
    data.version = VERSION;
    data.id = id;
    strncpy(data.name, name, NAME_LENGTH); // also clears the rest of a longer old name
    data.bitrate = bitrate;
    save();
}

uint32_t BootloaderSettings::size() {
    return SIZE;
}

uint32_t BootloaderSettings::getId() {
    return data.id;
}

std::string BootloaderSettings::getName() {
    return data.name;
}

uint32_t BootloaderSettings::getBitrate() {
    return data.bitrate;
}

void BootloaderSettings::setApplicationSize(uint32_t size) {
    data.applicationSize = size;
    save();
}

uint32_t BootloaderSettings::getApplicationSize() {
    return data.applicationSize;
}

void BootloaderSettings::setSHA256(const SHA256& sha256) {
    data.sha256 = sha256;
    save();
}

std::array<uint8_t, 32> BootloaderSettings::getSHA256() {
    return data.sha256;
}

bool BootloaderSettings::applicationMatches(const SHA256& sha256) {
    const uint32_t size = data.applicationSize;
    if (size == 0 || size > APPLICATION_SIZE) {
        return false;
    }

    pico_sha256_state_t state;
    if (pico_sha256_start_blocking(&state, SHA256_BIG_ENDIAN, false) != PICO_OK) {
        return false;
    }
    pico_sha256_update_blocking(&state, reinterpret_cast<const uint8_t *>(APPLICATION_BASE), size);
    sha256_result_t result;
    pico_sha256_finish(&state, &result);

    return memcmp(result.bytes, sha256.data(), sha256.size()) == 0;
}

bool BootloaderSettings::applicationMatches() {
    return applicationMatches(data.sha256);
}

void BootloaderSettings::setRecovery(bool state) {
    data.recovery = state;
    save();
}

bool BootloaderSettings::isRecovery() {
    return data.recovery;
}

void BootloaderSettings::save() {
    if (data.magic != MAGIC) {
        return;
    }
    EEPROM.put(ADDR, data);
    EEPROM.commit();
}
