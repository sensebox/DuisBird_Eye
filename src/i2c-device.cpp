/* Copyright (c) 2024, Thomas Franzkowiak
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <Arduino.h>
#include <Wire.h>
#include "i2c-device.h"

I2CDevice::I2CDevice()
{
  // empty
}

/* Gets device I2C address. 
 */
uint8_t I2CDevice::address() const {
  return addr;
}

/* Sets device I2C address and initializes the Wire library.
 */ 
void I2CDevice::begin(uint8_t addr)
{
  this->addr = addr;
 
  Wire.begin();
}

/* Reads data from device register. 
 */
void I2CDevice::read(uint8_t reg, void *data, uint8_t size) const
{
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.endTransmission();

  Wire.requestFrom(addr, size);

  for (uint8_t idx = 0; idx < size; idx++) {
    while(!Wire.available());

    static_cast<uint8_t*>(data)[idx] = Wire.read();
  }
}

/* Writes data to device register.
 */
void I2CDevice::write(uint8_t reg, const void *data, uint8_t size) const
{
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(static_cast<const uint8_t*>(data), size);
  Wire.endTransmission();
}
