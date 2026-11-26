#include "Settings.h"

using namespace std;

Settings::Settings(uint32_t _id, string _name, uint32_t _address) : id(_id), name(_name), address(_address) {
    name = name.substr(0, 8);
    name.resize(8, '\0');
}

void Settings::begin() {
    EEPROM.begin(4096);
    EEPROM.get(address, data);

    if (data.id != id || data.name != name) {
        data.id = id;
        memcpy(data.name, name.c_str(), 8);
        save();
    }
}

void Settings::reset() {
    data = Data();
    save();
}

uint32_t Settings::size() {
    return sizeof(data);
}

uint32_t Settings::getId() {
    return data.id;
}

std::string Settings::getName() {
    return data.name;
}

void Settings::setApplicationSize(uint32_t size) {
    data.applicationSize = size;
    save();
}

uint32_t Settings::getApplicationSize() {
    return data.applicationSize;
}

void Settings::setApplicationSHA256(const SHA256& sha256) {
    data.sha256 = sha256;
    save();
}

Settings::SHA256 Settings::getApplicationSHA256() {
    return data.sha256;
}

void Settings::setRecovery(bool state) {
    data.recovery = state;
    save();
}

bool Settings::isRecovery() {
    return data.recovery;
}

void Settings::save() {
    EEPROM.put(address, data);
    EEPROM.commit();
}
