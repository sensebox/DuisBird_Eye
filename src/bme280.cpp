/* Copyright (c) 2024, Thomas Franzkowiak
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Changes:
 * 2024-04 WB   - added _TF postfix to the class name to avoid conflicts with other arduino libs
 * 2025-01 WB   - fix for negative temperature values 
 * 2025-03 WB   - removed _TF postfix to the class name 
 */
#include "globals.h"
#include <Arduino.h>
#include "bme280.h"

// Used register addresses.
enum {
  // DS: 4.2.2 Trimming parameter readout
  REG_DIG_T1 = 0x88,
  REG_DIG_P2 = 0x90,
  REG_DIG_P6 = 0x98,
  REG_DIG_P9 = 0x9E,
  REG_DIG_H1 = 0xA1,
  REG_DIG_H2 = 0xE1,

  // DS: 5.4.1 Register 0xD0 "id"
  REG_ID = 0xD0,

  // DS: 5.4.2 Register 0xE0 "reset"
  REG_RESET = 0xE0,

  // DS: 5.4.3 Register 0xF2 "ctrl_hum"
  REG_CTRL_HUMID = 0xF2,

  // DS: 5.4.4 Register 0xF3 "status"   
  REG_STATUS = 0XF3,

  // DS: 5.4.5 Register 0xF4 "ctrl_meas"
  REG_CTRL_MEAS = 0xF4,

  // DS: 5.4.6 Register 0xF5 "config"
  REG_CONFIG = 0xF5,
  
  // DS: 5.4.8 Register 0xFF...0xF9 "press" (_msb, _lsb, _xlsb)
  REG_PRESS = 0xF7,
};

// Oversampling rates (OSRS)
// DS: Table 20: register settings osrs_h
// DS: Table 23: register settings osrs_p
// DS: Table 24: register settings osrs_t
enum {
  OSRS_NONE = 0b000,
  OSRS_X01  = 0b001,
  OSRS_X02  = 0b010,
  OSRS_X04  = 0b011,
  OSRS_X08  = 0b100,
  OSRS_X16  = 0b101
};

// Sensor mode
// DS: Table 25: register settings mode
enum {
  MODE_SLEEP  = 0b00,
  MODE_FORCED = 0b01,
  MODE_NORMAL = 0b11
};

// Controls inactive duration "t_standby" in normal mode.
// DS: Table 27: t_sb settings
enum {
  STANDBY_MS_0_5  = 0b000,
  STANDBY_MS_10   = 0b110,
  STANDBY_MS_20   = 0b111,
  STANDBY_MS_62_5 = 0b001,
  STANDBY_MS_125  = 0b010,
  STANDBY_MS_250  = 0b011,
  STANDBY_MS_500  = 0b100,
  STANDBY_MS_1000 = 0b101
};

// Controls the time constant of the IIR filter.
// DS: Table 28: filter settings
enum {
  FILTER_OFF = 0b000,
  FILTER_X02 = 0b001,
  FILTER_X04 = 0b010,
  FILTER_X08 = 0b011,
  FILTER_X16 = 0b100
};

// Controls 3-wire SPI interface
// DS: Table 26: Registr 0xF5 "config"
enum {
  SPI3W_OFF = 0b0,
  SPI3W_ON  = 0b1
};

BME280::BME280()
{
  // Configure sensor for weather monitoring. 
  // Humidity, pressure and temperature are monitored.
  // Perform one measurement, store results and return to sleep mode.
  // So, the power consumption is minimal.
  // Oversampling settings: pressure x 16, temperature x 16, humidity x 16
  // IIR filter settings is off.
  // Use I2C-Interface (SPI3W_OFF)

  // DS: 5.4.3 Register 0xF2 "ctrl_hum" 
  ctrlHumid = (uint8_t)OSRS_X16;

  // DS: 5.4.5 Register 0xF4 "ctrl_meas"  
  ctrlMeas = ((uint8_t)OSRS_X16 << 5) | ((uint8_t)OSRS_X16 << 2) | (uint8_t)MODE_FORCED;

  // DS: 5.4.6 Register 0xF5 "config"
  config = ((uint8_t)STANDBY_MS_0_5 << 5) | ((uint8_t)FILTER_OFF << 2) | (uint8_t)SPI3W_OFF;
}

/**
 * /  WB 2025 Added return of the chip id if it is not a Bosch BME280
 * @brief Initializes the BME280 sensor.
 *
 * This function initializes the BME280 sensor by setting up the I2C device,
 * verifying the sensor's chip ID, resetting the sensor to factory defaults,
 * reading factory calibration data, and configuring the sensor with the
 * specified parameters.
 *
 * @param addr The I2C address of the BME280 sensor.
 * @return int Returns 0 on successful initialization, or a non-zero value
 * indicating an error. If the chip ID is invalid or the device is not connected,
 * it returns the invalid chip ID or -1 if the ID could not be read.
 */
int BME280::begin(BME280::Addr addr) {

  // Initialize I2C device.
  device.begin(addr);

  // Is BME280 sensor device ready for communication? 
  // Test it by reading the chip identification code from register 0xD0.
  uint8_t id;
  device.read(REG_ID, id);

  if (id != 0x60) {
    // Invalid chip ID or device is not connected!
    return id != 0 ? id : -1;
 
  }

  // First reset sensor to factory defaults
  reset();
    
  // Read factory settings
  readCalibration();

  // Setup sensor with defined parameters
  // Making sure sensor is in sleep mode before setting configuration
  // as it otherwise may be ignored.
  device.write(REG_CTRL_MEAS, (uint8_t)MODE_SLEEP);

  // DS: 5.4.3 Register 0xF2 "ctrl_hum" 
  device.write(REG_CTRL_HUMID, ctrlHumid);

  // DS: 5.4.5 Register 0xF4 "ctrl_meas"  
  device.write(REG_CTRL_MEAS, ctrlMeas);
  
  // DS: 5.4.6 Register 0xF5 "config"
  device.write(REG_CONFIG, config);

  delay(100);

  return 0;
}

void BME280::read(BME280::Data &data)
{
  uint32_t rawTemp;
  uint32_t rawPress;
  uint32_t rawHumid;

  // Read raw values from sensor.
  readRawValues(rawPress, rawTemp, rawHumid);

  // Calculate the temperature first to determine the 
  // intermediate temperature coefficient 'calib.tFine'.
  // It is used for the calculation of pressure and humidity.
  data.temperature = calcTemperature(rawTemp);
  data.pressure = calcPressure(rawPress);
  data.humidity = calcHumidity(rawHumid);
}

// ------------------ private part ------------------------------------------

/*
 * Returns humidity in ‰RH (per mille rel. humidity )
 * Output value of “463” represents 463 ‰RH or 46.3 %RH
 * DS: 4.2.3 Compensation formulas
 */
uint16_t BME280::calcHumidity(uint32_t raw)
{
  int32_t var = (calib.tFine - ((int32_t)76800));

  var = (((((raw << 14) - (((int32_t)calib.digH4) << 20) - (((int32_t)calib.digH5) * var)) + ((int32_t)16384)) >> 15) *
	      (((((((var * ((int32_t)calib.digH6)) >> 10) *
	      (((var * ((int32_t)calib.digH3)) >> 11) + ((int32_t)32768))) >> 10) + ((int32_t)2097152)) *
	      ((int32_t)calib.digH2) + 8192) >> 14));

  var = (var - (((((var >> 15) * (var >> 15)) >> 7) * ((int32_t)calib.digH1)) >> 4));

  var = (var < 0 ? 0 : var);
  var = (var > 419430400 ? 419430400 : var);
  
  return (((var >> 12) * 10) / 1024);
}

/*
 * Returns preasure in Pa.
 * Output value of “96386” represents 96386 Pa or 963.86 hPa
 * DS: 4.2.3 Compensation formulas
 * DS: 8.2 Pressure compensation in 32 bit fixed point
 */
uint32_t BME280::calcPressure(uint32_t raw)
{
  int32_t var1 = (((int32_t)calib.tFine) >> 1) - (int32_t)64000;
  int32_t var2 = (((var1 >> 2) * (var1 >> 2)) >> 11 ) * ((int32_t)calib.digP6);
  
  var2 = var2 + ((var1 * ((int32_t)calib.digP5)) << 1);
  var2 = (var2 >> 2) + (((int32_t)calib.digP4) << 16);
  var1 = (((calib.digP3 * (((var1 >> 2) * (var1 >> 2)) >> 13 )) >> 3) + ((((int32_t)calib.digP2) * var1) >> 1)) >>18;
  var1 = ((((32768 + var1)) * ((int32_t)calib.digP1)) >> 15);
  
  if (var1 == 0) {
    // Avoid exception caused by division by zero.
    return 0; 
  }

  uint32_t p = (((int32_t)(((int32_t)1048576) - raw) - (var2 >> 12))) * 3125;
  
  if (p < 0x80000000) {
    p = (p << 1) / ((uint32_t)var1);
  } else {
    p = (p / (uint32_t)var1) * 2;
  }

  var1 = (((int32_t)calib.digP9) * ((int32_t)(((p >> 3) * (p >> 3)) >> 13))) >> 12;
  var2 = (((int32_t)(p >> 2)) * ((int32_t)calib.digP8)) >> 13;
  p = (uint32_t)((int32_t)p + ((var1 + var2 + calib.digP7) >> 4));
  
  return p;
}

/*
 * Returns temperature in m°C (mili deg. Celsius).
 * A return value of 51230 represents 51.23 °C
 * DS: 4.2.3 Compensation formulas
 * DS: 8.2 Pressure compensation in 32 bit fixed point
 */
int32_t BME280::calcTemperature(uint32_t raw)
{

  int32_t tf_temperature;
  int32_t var1 = (((int32_t)((raw >> 3) - ((int32_t)calib.digT1 << 1))) * ((int32_t)calib.digT2)) >> 11;
  int32_t var2 = (((((raw >> 4) - ((int32_t)calib.digT1)) * ((raw >> 4) - ((int32_t)calib.digT1))) >> 12) * ((int32_t)calib.digT3)) >> 14;
  
  calib.tFine = var1 + var2;
  
  tf_temperature = (((calib.tFine * 5 + 128) >> 8) * 10);

  return tf_temperature ;
}

/*
 * Reads the factory-set trimming paramters.
 */
void BME280::readCalibration()
{
  // Read the trimming parameters in chuncks of max. 8 bytes.
  // This values are programmed into the devices' non-volatile memory (NVM)
  // during production and cannot be altered by the customer.
  // DS: 4.2.2 Trimming parameter readoud
  uint8_t data[8];

  // Read values from register: 0x8C .. 0x8F
  device.read(REG_DIG_T1, data, 8);
  calib.digT1 = ((uint16_t)data[1] << 8) | (uint16_t)data[0];
  calib.digT2 = ((int16_t) data[3] << 8) | (int16_t) data[2];
  calib.digT3 = ((int16_t) data[5] << 8) | (int16_t) data[4];
  calib.digP1 = ((uint16_t)data[7] << 8) | (uint16_t)data[6];

  // Read values from register: 0x90 .. 0x97
  device.read(REG_DIG_P2, data, 8);
  calib.digP2 = ((int16_t)data[1] << 8) | (int16_t)data[0];
  calib.digP3 = ((int16_t)data[3] << 8) | (int16_t)data[2];
  calib.digP4 = ((int16_t)data[5] << 8) | (int16_t)data[4];
  calib.digP5 = ((int16_t)data[7] << 8) | (int16_t)data[6];

  // Read values from register: 0x98 .. 0x9F
  device.read(REG_DIG_P6, data, 8);
  calib.digP6 = ((int16_t)data[1] << 8) | (int16_t)data[0];
  calib.digP7 = ((int16_t)data[3] << 8) | (int16_t)data[2];
  calib.digP8 = ((int16_t)data[5] << 8) | (int16_t)data[4];
  calib.digP9 = ((int16_t)data[7] << 8) | (int16_t)data[6];

  // Read values from register: 0XA1
  device.read(REG_DIG_H1, data, 1);
  calib.digH1 = data[0];

  // Read values from register: 0xE1 .. 0xE7
  device.read(REG_DIG_H2, data, 7);
  calib.digH2 = ((int16_t)data[1] << 8) | (int16_t)data[0];
  calib.digH3 = data[2];
  calib.digH4 = ((int16_t)data[3] * 16) | ((int16_t)data[4] & 0x0F);
  calib.digH5 = ((int16_t)data[5] * 16) | ((int16_t)data[4] >> 4);
  calib.digH6 = (int8_t)data[6];
}

/* 
 * Reads uncompensated temperature, pressure and humidity data.
 */
void BME280::readRawValues(uint32_t &press, uint32_t &temp, uint32_t &humid)
{
  if ((ctrlMeas & 0b11) != MODE_NORMAL) {
    // In forced mode, the sensor goes back to sleep after each
    // measurement and we need to set it to forced mode once at
    // this point.
    device.write(REG_CTRL_MEAS, ctrlMeas);
  }
 
  // Wait until measurement has been completed, otherwise we would read
  // the values from the last measurement
  // The Bit 3 of status register indicates the measuring status
  // - 0x00: Results have been transferred
  // - 0x08: Conversion is running
  // DS: 5.5.5 Register 0xF3 "status"
  uint8_t status;

  do {
    device.read(REG_STATUS, status);
  } while (status == 0x08);

  // Read all measurement output data in one transaction.
  // DS: 5.4.7 Register 0xF7 ... 0xF9 "press"
  // DS: 5.4.8 Register 0xFA ... 0xFC "temp"
  // DS: 5.4.9 Register 0xFD ... 0xFE "hum"
  uint8_t data[8];
  device.read(REG_PRESS, data, sizeof(data));

  // Store the parsed register values for pressure data.
  // The resolution of the pressure data depends on IIR filter and oversampling setting.
  // DS: 3.4.4 IIR filter
  // DS: 5.4.5 Register 0xF4 "ctrl_meas"
  press = ((uint32_t)data[0] << 12) | ((uint32_t)data[1] << 4) | ((uint32_t)data[2] >> 4);

  // Store the parsed register values for temperature data.
  // The resolution of the temperature data depends on IIR filter and oversampling setting.
  // DS: 3.4.4 IIR filter
  // DS: 5.4.5 Register 0xF4 "ctrl_meas"
  temp = ((uint32_t)data[3] << 12) | ((uint32_t)data[4] << 4) | ((uint32_t)data[5] >> 4);

  // Store the parsed register values for humidity data.
  // The resolution of the humidity data is always 16 bit.
  humid = ((uint32_t)data[6] << 8) | (uint32_t)data[7];

}

/*
 * Resets to factory defaults.
 */
void BME280::reset()
{
  // Trigger Soft-Reset
  // This internal sensor API reloads the already existing device
  // settings in the sensor after soft reset.
  // DS: 5.4.2 Register 0xE0 "reset"
  device.write(REG_RESET, (uint8_t)0xB6);

  // Wait 5ms for chip to wake up.
  // As per data sheet - Table 1, startup time is 2 ms.
  delay(5);

  // The Bit 0 of status register indicates the update status.
  // - 0x00: Copy to image registers is done.
  // - 0x01: Copy to image registers inprogress.
  // DS: 5.5.5 Register 0xF3 "status"
  uint8_t status;

  do {
    device.read(REG_STATUS, status);
  } while (status == 0x01);
}
