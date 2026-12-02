#include "BootloaderSettings.h"

using namespace std;

BootloaderSettings::BootloaderSettings(uint32_t _id, string _name, uint32_t _eepromAddr) : id(_id), name(_name), address(_eepromAddr) {
    name.resize(NAME_LENGTH, '\0');
}

void BootloaderSettings::begin() {
    EEPROM.begin(4096);
    EEPROM.get(address, data);

    if (data.magic != MAGIC || data.version != VERSION) {
        applyDefaults();
        save();
    }
}

void BootloaderSettings::applyDefaults() {
    data = Data();
    data.magic = MAGIC;
    data.version = VERSION;
    data.id = id;
    strncpy(data.name, name.c_str(), NAME_LENGTH);
}

void BootloaderSettings::reset() {
    applyDefaults();
    save();
}

uint32_t BootloaderSettings::size() {
    return sizeof(data);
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

void BootloaderSettings::setApplicationSHA256(const std::array<uint8_t, 32>& sha256) {
    data.sha256 = sha256;
    save();
}

std::array<uint8_t, 32> BootloaderSettings::getApplicationSHA256() {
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
    EEPROM.put(address, data);
    EEPROM.commit();
}
