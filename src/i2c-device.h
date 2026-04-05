/* Copyright (c) 2024, Thomas Franzkowiak
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef I2C_DEVICE_H
#define I2C_DEVICE_H

#include <stdint.h>

/*
 * Represents an I2C device.
 */
class I2CDevice {
  public:
    I2CDevice();

    uint8_t address() const;

    void    begin(uint8_t addr);

    void    read(uint8_t reg, void *data, uint8_t size) const;
    void    read(uint8_t reg, int8_t   &value) const { read(reg, &value, sizeof(value)); }
    void    read(uint8_t reg, int16_t  &value) const { read(reg, &value, sizeof(value)); }
    void    read(uint8_t reg, uint8_t  &value) const { read(reg, &value, sizeof(value)); }
    void    read(uint8_t reg, uint16_t &value) const { read(reg, &value, sizeof(value)); }
    
    void    write(uint8_t reg, const void *data, uint8_t size) const;
    void    write(uint8_t reg, int8_t   value) const { write(reg, &value, sizeof(value)); }
    void    write(uint8_t reg, int16_t  value) const { write(reg, &value, sizeof(value)); }
    void    write(uint8_t reg, uint8_t  value) const { write(reg, &value, sizeof(value)); }
    void    write(uint8_t reg, uint16_t value) const { write(reg, &value, sizeof(value)); }

  private:
    uint8_t addr;
};

#endif // I2C_DEVICE_H
