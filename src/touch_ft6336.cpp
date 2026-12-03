#include "touch_ft6336.h"

#include "board_config.h"

namespace {
constexpr uint8_t FT6336_ADDR = 0x38;
constexpr uint8_t REG_TD_STATUS = 0x02;
}  // namespace

bool TouchFT6336::begin(TwoWire &wire) {
    _wire = &wire;

    pinMode(ES3C28P_TOUCH_RST, OUTPUT);
    digitalWrite(ES3C28P_TOUCH_RST, LOW);
    delay(12);
    digitalWrite(ES3C28P_TOUCH_RST, HIGH);
    delay(120);

    _wire->begin(ES3C28P_TOUCH_SDA, ES3C28P_TOUCH_SCL, ES3C28P_I2C_FREQ_HZ);
    _wire->setTimeOut(20);

    _wire->beginTransmission(FT6336_ADDR);
    _present = (_wire->endTransmission() == 0);

    if (!_present) {
        Serial.println("[touch] FT6336G nao respondeu no I2C (0x38)");
    } else {
        Serial.println("[touch] FT6336G OK");
    }
    return _present;
}

bool TouchFT6336::read(uint16_t &x, uint16_t &y) {
    if (!_present || _wire == nullptr) {
        return false;
    }

    _wire->beginTransmission(FT6336_ADDR);
    _wire->write(REG_TD_STATUS);
    if (_wire->endTransmission(false) != 0) {
        return false;
    }

    if (_wire->requestFrom(FT6336_ADDR, static_cast<uint8_t>(5)) != 5) {
        return false;
    }

    uint8_t buf[5];
    for (uint8_t i = 0; i < 5; ++i) {
        buf[i] = _wire->read();
    }

    const uint8_t touches = buf[0] & 0x0F;
    if (touches == 0) {
        return false;
    }

    // Evento: 0 = press, 1 = lift, 2 = contact, 3 = none.
    const uint8_t event = buf[1] >> 6;
    if (event == 1) {
        return false;
    }

    uint16_t rawX = (static_cast<uint16_t>(buf[1] & 0x0F) << 8) | buf[2];
    uint16_t rawY = (static_cast<uint16_t>(buf[3] & 0x0F) << 8) | buf[4];

#if TOUCH_SWAP_XY
    const uint16_t tmp = rawX;
    rawX = rawY;
    rawY = tmp;
#endif

#if TOUCH_MIRROR_X
    rawX = (UI_SCREEN_W > 0) ? (UI_SCREEN_W - 1 - rawX) : rawX;
#endif

#if TOUCH_MIRROR_Y
    rawY = (UI_SCREEN_H > 0) ? (UI_SCREEN_H - 1 - rawY) : rawY;
#endif

    if (rawX >= UI_SCREEN_W) rawX = UI_SCREEN_W - 1;
    if (rawY >= UI_SCREEN_H) rawY = UI_SCREEN_H - 1;

    x = rawX;
    y = rawY;
    return true;
}
