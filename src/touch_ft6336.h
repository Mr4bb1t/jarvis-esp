#pragma once

#include <Arduino.h>
#include <Wire.h>

class TouchFT6336 {
public:
    bool begin(TwoWire &wire = Wire);
    bool read(uint16_t &x, uint16_t &y);
    bool present() const { return _present; }

private:
    TwoWire *_wire = nullptr;
    bool _present = false;
};
