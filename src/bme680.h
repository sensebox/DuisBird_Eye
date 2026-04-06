/* Copyright (c) 2024, Thomas Franzkowiak
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Changes:
 * 2024-04 WB   - added _TF postfix to the class name to avoid conflicts with other arduino libs
 * 2025-03 WB   - removed _TF postfix to the class name 
 */

#ifndef BME680_CUSTOM_H
#define BME680_CUSTOM_H

#include "stdint.h"
#include "i2c-device.h"

/*
 * Represents a BOSCH BME280 sensor.
 * This sensor is a combined temperature, pressure and humidity sensor
 * with an operating range -40...+85 °C, 300...1100 hPa and 0...100 % 
 * rel. humidity.
 * The BME280 sensor module communicates via I2C and supports two I2C
 * addresses - 0x76 and 0x77 -allowing up to two sensors to be used on
 * the same bus. 
 * 
 * Usage
 * -----
 *
 * // The variable 'BME680_CUSTOM' represents a BME680 sensor.
 * BME680_CUSTOM BME680;
 *
 * void setup() {
 *   // Initialize BME680 sensor with I2C address.
 *   BME680.begin(BME680::Addr0x76);
 * }
 *
 * void loop() { 
 *   BME680::Data data;
 *
 *   // Read temperature, temperature and humidity from sensor.
 *   BME680.read(data);
 *
 *   // Process read data.
 *   // ...
 * }
 * 
 */
class BME680_CUSTOM {
  public:
    // The 7-bit I2C device address.
    // - primary:   0x76
    // - secondary: 0x77
    // DS: 6.2 I²C Interface
    typedef enum {
      Addr0x76 = 0x76,
      Addr0x77 = 0x77
    } Addr;

 // Holds result of BME680_CUSTOM::read() operation.
    // - humidity: 0 .. 1000 per mille rel. humidity (‰RH)
    // - temperature: -40000 .. 85000 milli deg. Celsius (m°C)   
    struct Data {
      uint16_t humidity;
      int32_t  temperature;
    };


    BME680_CUSTOM();

    // Initialze sensor of given I2C address.
    bool begin();
    
    // Reads temperature, pressure and humidity values from sensor.
    void read(BME680_CUSTOM::Data &data);
};

#endif //  BME680_CUSTOM_H
