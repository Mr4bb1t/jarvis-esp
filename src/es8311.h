#pragma once

#include <Arduino.h>
#include <Wire.h>

/*
 * Driver minimo do codec ES8311 (LCDWiki ES3C28P).
 *
 * O barramento I2C e compartilhado com o touch FT6336G (GPIO15/16), entao
 * usamos o mesmo objeto TwoWire ja iniciado pelo driver de touch.
 * O I2S (MCLK/BCLK/WS/DIN/DOUT) e configurado separadamente em AudioIO.
 */
class Es8311 {
public:
    bool begin(TwoWire &wire, uint32_t sampleRate = 24000);
    bool present() const { return _present; }

    void setVolume(uint8_t percent);
    void setMicGain(uint8_t regValue);

private:
    bool writeReg(uint8_t reg, uint8_t value);
    uint8_t readReg(uint8_t reg);

    TwoWire *_wire = nullptr;
    uint8_t _addr = 0x18;
    bool _present = false;
};
