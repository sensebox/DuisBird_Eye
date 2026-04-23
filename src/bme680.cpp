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
#include <bsec2.h>
#include "bme680.h"

float bmeTemperatur;
float bmeHumidity;

Bsec2 bme680;

BME680_CUSTOM::BME680_CUSTOM()
{
}

bool BME680_CUSTOM::begin() {

  bme680.begin(BME68X_I2C_ADDR_LOW, Wire);
  if (bme680.status < BSEC_OK || bme680.sensor.status < BME68X_OK) {
    return false;
  }

  bsecSensor sensorList[14] = {
    BSEC_OUTPUT_IAQ,
    BSEC_OUTPUT_RAW_TEMPERATURE,
    BSEC_OUTPUT_RAW_PRESSURE,
    BSEC_OUTPUT_RAW_HUMIDITY,
    BSEC_OUTPUT_RAW_GAS,
    BSEC_OUTPUT_STABILIZATION_STATUS,
    BSEC_OUTPUT_RUN_IN_STATUS,
    BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE,
    BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_HUMIDITY,
    BSEC_OUTPUT_STATIC_IAQ,
    BSEC_OUTPUT_CO2_EQUIVALENT,
    BSEC_OUTPUT_BREATH_VOC_EQUIVALENT,
    BSEC_OUTPUT_GAS_PERCENTAGE,
    BSEC_OUTPUT_COMPENSATED_GAS
  };

  bme680.updateSubscription(sensorList, ARRAY_LEN(sensorList), 1); // 1Hz
  if (bme680.status < BSEC_OK || bme680.sensor.status < BME68X_OK) {
    return false;
  }
  LOG_INF("warming up BME680 sensor...");
  for(int i = 0; i < 25; i++) {
    if (bme680.run()) {
      bmeTemperatur = bme680.getData(BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE).signal;
      bmeHumidity = bme680.getData(BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_HUMIDITY).signal;
    }
    delay(100);
  }
  LOG_INF("bmeTemperatur = %0.1f°C ,  bmeHumidity = %0.1f rH", bmeTemperatur, bmeHumidity);
  return true;
}

void BME680_CUSTOM::read(BME680_CUSTOM::Data &data)
{
  if (bme680.run()) {
    bmeTemperatur = bme680.getData(BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE).signal;
    bmeHumidity = bme680.getData(BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_HUMIDITY).signal;
  }
  data.temperature = bmeTemperatur;
  data.humidity = bmeHumidity;
}
