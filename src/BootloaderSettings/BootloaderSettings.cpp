#include "BootloaderSettings.h"

using namespace std;

BootloaderSettings::BootloaderSettings(uint32_t _id, string _name) : hasDefaults(true), id(_id), name(_name) {
    name.resize(NAME_LENGTH, '\0');
}

bool BootloaderSettings::begin() {
    EEPROM.begin(EEPROM_SIZE);
    EEPROM.get(ADDR, data);

    if (data.magic == MAGIC && data.version == VERSION) {
        return true;
    }
    if (!hasDefaults) {
        data = Data();
        return false;
    }
    applyDefaults();
    save();
    return true;
}

void BootloaderSettings::applyDefaults() {
    data = Data();
    data.magic = MAGIC;
    data.version = VERSION;
    data.id = id;
    strncpy(data.name, name.c_str(), NAME_LENGTH);
}

void BootloaderSettings::reset() {
    if (!hasDefaults) {
        return;
    }
    applyDefaults();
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
