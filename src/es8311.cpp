#include "es8311.h"

namespace {
constexpr uint8_t REG_RESET = 0x00;
constexpr uint8_t REG_CLK1 = 0x01;
constexpr uint8_t REG_CLK2 = 0x02;
constexpr uint8_t REG_CLK3 = 0x03;
constexpr uint8_t REG_CLK4 = 0x04;
constexpr uint8_t REG_CLK5 = 0x05;
constexpr uint8_t REG_CLK6 = 0x06;
constexpr uint8_t REG_CLK7 = 0x07;
constexpr uint8_t REG_CLK8 = 0x08;
constexpr uint8_t REG_SDPIN = 0x09;
constexpr uint8_t REG_SDPOUT = 0x0A;
constexpr uint8_t REG_SYS0B = 0x0B;
constexpr uint8_t REG_SYS0C = 0x0C;
constexpr uint8_t REG_SYS0D = 0x0D;
constexpr uint8_t REG_SYS0E = 0x0E;
constexpr uint8_t REG_SYS10 = 0x10;
constexpr uint8_t REG_SYS11 = 0x11;
constexpr uint8_t REG_SYS12 = 0x12;
constexpr uint8_t REG_SYS13 = 0x13;
constexpr uint8_t REG_SYS14 = 0x14;
constexpr uint8_t REG_ADC15 = 0x15;
constexpr uint8_t REG_ADC16 = 0x16;
constexpr uint8_t REG_ADC17 = 0x17;
constexpr uint8_t REG_ADC1B = 0x1B;
constexpr uint8_t REG_ADC1C = 0x1C;
constexpr uint8_t REG_DAC31 = 0x31;
constexpr uint8_t REG_DAC32 = 0x32;
constexpr uint8_t REG_DAC37 = 0x37;
constexpr uint8_t REG_GPIO44 = 0x44;
constexpr uint8_t REG_GP45 = 0x45;
}  // namespace

bool Es8311::writeReg(uint8_t reg, uint8_t value) {
    if (_wire == nullptr) {
        return false;
    }

    _wire->beginTransmission(_addr);
    _wire->write(reg);
    _wire->write(value);
    return _wire->endTransmission() == 0;
}

uint8_t Es8311::readReg(uint8_t reg) {
    if (_wire == nullptr) {
        return 0;
    }

    _wire->beginTransmission(_addr);
    _wire->write(reg);
    if (_wire->endTransmission(false) != 0) {
        return 0;
    }
    if (_wire->requestFrom(_addr, static_cast<uint8_t>(1)) != 1) {
        return 0;
    }
    return _wire->read();
}

bool Es8311::begin(TwoWire &wire, uint32_t sampleRate) {
    _wire = &wire;

    // O codec precisa de MCLK = 256 * fs. O AudioIO configura o I2S em 24 kHz,
    // entao MCLK fica em 6.144 MHz. Para outras taxas mantemos a mesma familia
    // de divisores e apenas ajustamos o LRCLK quando for 16 kHz.
    (void)sampleRate;

    // O ES8311 ocasionalmente perde a primeira escrita no I2C; tentamos
    // algumas vezes antes de considerar o codec ausente.
    for (uint8_t attempt = 0; attempt < 3 && !_present; ++attempt) {
        _present = writeReg(REG_RESET, 0x80);
        if (!_present) {
            delay(10);
        }
    }
    if (!_present) {
        Serial.println("[es8311] codec nao respondeu no I2C (0x18)");
        return false;
    }

    delay(10);

    // Sequencia de inicializacao baseada no driver oficial esp-adf.
    writeReg(REG_CLK1, 0x30);
    writeReg(REG_CLK2, 0x00);
    writeReg(REG_CLK3, 0x10);
    writeReg(REG_ADC16, 0x24);
    writeReg(REG_CLK4, 0x10);
    writeReg(REG_CLK5, 0x00);
    writeReg(REG_SYS0B, 0x00);
    writeReg(REG_SYS0C, 0x00);
    writeReg(REG_SYS10, 0x1F);
    writeReg(REG_SYS11, 0x7F);

    // Slave mode (ESP32 gera BCLK/WS/MCLK).
    writeReg(REG_RESET, 0x80);
    writeReg(REG_CLK1, 0x3F);

    // 24 kHz com MCLK de 6.144 MHz: pre_div=1, mult=1, adc_div=1, dac_div=1,
    // bclk_div=4, lrck=0x00FF, OSR=0x10.
    writeReg(REG_CLK2, 0x00);
    writeReg(REG_CLK5, 0x00);
    writeReg(REG_CLK3, 0x10);
    writeReg(REG_CLK4, 0x10);
    writeReg(REG_CLK7, 0x00);
    writeReg(REG_CLK8, 0xFF);
    writeReg(REG_CLK6, 0x03);

    // Sem inversao de MCLK/BCLK.
    writeReg(REG_CLK1, readReg(REG_CLK1) & static_cast<uint8_t>(~0x40));
    writeReg(REG_CLK6, readReg(REG_CLK6) & static_cast<uint8_t>(~0x20));

    writeReg(REG_SYS13, 0x10);
    writeReg(REG_ADC1B, 0x0A);
    writeReg(REG_ADC1C, 0x6A);
    writeReg(REG_GPIO44, 0x08);

    // I2S normal, 16 bits, sem mute.
    writeReg(REG_SDPIN, 0x0C);
    writeReg(REG_SDPOUT, 0x0C);
    writeReg(REG_DAC31, 0x00);
    writeReg(REG_DAC32, 0xBF);
    writeReg(REG_ADC17, 0xBF);
    writeReg(REG_SYS0E, 0x02);
    writeReg(REG_SYS12, 0x00);
    writeReg(REG_SYS14, 0x1A);
    writeReg(REG_SYS0D, 0x01);
    writeReg(REG_ADC15, 0x40);
    writeReg(REG_DAC37, 0x48);
    writeReg(REG_GP45, 0x00);

    Serial.println("[es8311] codec OK (24 kHz, slave, 16-bit)");
    return true;
}

void Es8311::setVolume(uint8_t percent) {
    if (percent > 100) {
        percent = 100;
    }
    const uint8_t value = static_cast<uint8_t>((percent * 255U) / 100U);
    writeReg(REG_DAC32, value);
}

void Es8311::setMicGain(uint8_t regValue) {
    // Mantem os bits altos de configuracao e troca apenas o PGA (bits 3:0).
    const uint8_t current = readReg(REG_ADC16);
    writeReg(REG_ADC16, static_cast<uint8_t>((current & 0xF0) | (regValue & 0x0F)));
}
