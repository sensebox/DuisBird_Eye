/* Copyright (c) 2024, Thomas Franzkowiak
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Changes:
 * 2024-04 WB   - added _TF postfix to the class name to avoid conflicts with other arduino libs
 * 2025-03 WB   - removed _TF postfix to the class name 
 */

#ifndef BME280_H
#define BME280_H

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
 * For more information see:
 * - Design guide: https://community.bosch-sensortec.com/t5/Knowledge-base/BME280-series-humidity-sensor-design-guide/ta-p/7385
 * - Datasheet (DS): https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf
 * - Reference implementation: https://github.com/boschsensortec/BME280_SensorAPI
 *
 * Usage
 * -----
 *
 * // The variable 'BME280' represents a BME280 sensor.
 * BME280 BME280;
 *
 * void setup() {
 *   // Initialize BME280 sensor with I2C address.
 *   BME280.begin(BME280::Addr0x76);
 * }
 *
 * void loop() { 
 *   BME280::Data data;
 *
 *   // Read temperature, temperature and humidity from sensor.
 *   BME280.read(data);
 *
 *   // Process read data.
 *   // ...
 * }
 * 
 */
class BME280 {
  public:
    // The 7-bit I2C device address.
    // - primary:   0x76
    // - secondary: 0x77
    // DS: 6.2 I²C Interface
    typedef enum {
      Addr0x76 = 0x76,
      Addr0x77 = 0x77
    } Addr;

 // Holds result of BME280::read() operation.
    // - humidity: 0 .. 1000 per mille rel. humidity (‰RH)
    // - pressure: 30000 .. 110000 Pascal (Pa)
    // - temperature: -40000 .. 85000 milli deg. Celsius (m°C)   
    struct Data {
      uint16_t humidity;
      uint32_t pressure;
      int32_t  temperature;
    };

    BME280();

    // Initialze sensor of given I2C address.
    int begin(BME280::Addr addr);
    
    // Reads temperature, pressure and humidity values from sensor.
    void read(BME280::Data &data);

  private:
    uint16_t calcHumidity(uint32_t);
    uint32_t calcPressure(uint32_t);
    int32_t  calcTemperature(uint32_t);
    void     readCalibration();
    void     readRawValues(uint32_t &, uint32_t &, uint32_t &); 
    void     reset();

    // Holds calibration values.
    // DS: 4.2.2 Trimming parameter readout
    struct Calibration {
      // Temperature compensation
      uint16_t digT1;
      int16_t  digT2;
      int16_t  digT3;

      // Pressure compensation
      uint16_t digP1;
      int16_t  digP2;
      int16_t  digP3;
      int16_t  digP4;
      int16_t  digP5;
      int16_t  digP6;
      int16_t  digP7;
      int16_t  digP8;
      int16_t  digP9;

      // Humidity compensation
      uint8_t  digH1;
      int16_t  digH2;
      uint8_t  digH3;
      int16_t  digH4;
      int16_t  digH5;
      int8_t   digH6;

      // Holds intermediate temperature coefficient 't_fine'.
      // DS: 4.2.3 Compensation formulas
      int32_t  tFine;
    };

    I2CDevice   device;
    Calibration calib;
    uint8_t     config;
    uint8_t     ctrlHumid;
    uint8_t     ctrlMeas;
};

#endif //  BME280_H
