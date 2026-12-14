// radio24.h: NRF24L01(+) as a 2.4 GHz channel-activity scanner (126 channels).
#pragma once

#include <Arduino.h>
#include <SPI.h>

namespace radio24 {

bool begin(SPIClass* spi);
bool present();
// One sweep over channels 0..125 (2400..2525 MHz). hits[ch] = 1 if a carrier was seen.
void sweep(uint8_t hits[126]);

}  // namespace radio24
