#include "BootloaderSettings.h"
#include <pico/sha256.h>

#if defined(ID) != defined(NAME)
#error "ID and NAME must both be defined in platformio.ini, or neither"
#endif

using namespace std;

bool BootloaderSettings::begin() {
    EEPROM.begin(EEPROM_SIZE);
    EEPROM.get(ADDR, data);

    if (data.magic != MAGIC || data.version != VERSION) {
        data = Data();
    }

    applyIdentity(data);
    save();
    return data.magic == MAGIC;
}

bool BootloaderSettings::applyIdentity(Data &d) {
    #if defined(ID) && defined(NAME)
    static_assert(ID >= 0 && ID < UDS_MAX_DEVICES, "ID in platformio.ini must be 0-15");
    static_assert(sizeof(NAME) - 1 < NAME_LENGTH, "NAME in platformio.ini must be at most 31 characters");

    d.magic = MAGIC;
    d.version = VERSION;
    d.id = ID;
    strncpy(d.name, NAME, NAME_LENGTH); // also clears the rest of a longer old name
    return true;
    #else
    return false;
    #endif
}

void BootloaderSettings::reset() {
    Data defaults;
    if (applyIdentity(defaults)) {
        data = defaults;
        save();
    }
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
