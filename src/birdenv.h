
/**
 * @file birdenv.h
 * @brief Header file for the BirdEnvironment class, which handles environment data such as temperature, 
 *        humidity, and air pressure. It includes data gathering from sensors using hardware abstraction layer (HAL) classes.
 * 
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 * 
 * This file defines the BirdEnvironment class and its associated methods for managing environmental data.
 * It supports sensors such as BME280 and optionally AM2302 (DHT22).
 * 
 * @details
 * - The BirdEnvironment class provides methods to initialize sensors, retrieve environmental data, 
 *   and format the data as JSON for various use cases.
 * - The class includes functionality to check sensor availability and simulate data for testing purposes.
 * - GPIO pin definitions are provided for different hardware configurations, including CAMERA_MODEL_XIAO_ESP32S3.
 * 
 * @note The implementation assumes the use of the BME280 sensor by default. The AM2302 sensor is commented out 
 *       and can be enabled if required.
 * 
 * @author WB
 * @date 2024
 */

#pragma once
#include "birdiary.h"
#include "bme680.h"
//#include <AM2302-Sensor.h>


// GPIO Defintions for the supported sensors

 #ifdef CAMERA_MODEL_XIAO_ESP32S3 

// DHT 
  #define DHT_Pin 3 //was 1 

// BME680_CUSTOM
  #define  I2C_SDA 5 //  D4 an Seeed XIAO sense,  18 an UICPAL
  #define  I2C_SCL 6 //  D5 an Seeed XIAO sense,  17 an UICPAL
 #endif
 #ifdef CAMERA_MODEL_SENSEBOX_EYE
  #define DHT_Pin  -1 
  #define  I2C_SDA 2 // D2 an Sensebox Eye
  #define  I2C_SCL 1 // D1 an Sensebox Eye

#else
// DHT 
  #define DHT_Pin  1 

// BME680_CUSTOM
  #define  I2C_SCL  17    
  #define  I2C_SDA  18

#endif 




class BirdEnvironment
{

  public:

    bool begin();
    bool GetEnvironmentDataAsJson(char* jsonString, int maxlen);

    bool isSensorAvailable();

    bool CheckSensorBME680_CUSTOM();

    float getTemperatur();
    float getrelHumidity();
    float getairPressure();
   // bool CheckSensorDHT22();

    int createJsonForMovement(char *jsonString);

    int simulateJsonForMovement(char *jsonString);

    int createJsonForEnvTracking(char *jsonString);

    int simulateJsonForEnvTracking(char *jsonString);
    
    bool startCollectEnvironmentForMovement();

    bool startCollectEnvironment();

private:

    BME680_CUSTOM _bme680; 
    bool _bme680IsAvailable = false;
    
    //AM2302::AM2302_Sensor _am2302{ DHT_Pin };

    bool _am2302IsAvailable = false;

    bool _wireInitilized = false;

    bool checkI2C(byte adress);

  

    float temperature;
    float relHumidity; 
    float airPressure;
    unsigned long lastReadMillis;

     bool readSensorValues();
};

extern BirdEnvironment oBirdEnvironment;

