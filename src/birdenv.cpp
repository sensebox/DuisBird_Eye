

/* Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg. 
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * 
 * WB 2024
 *
 *  Implementation of the BirdComm class with special data and utilities for the birdiary project

 * Implementation of the BirdEnvironment classfor handling of environment data such as temperatur, humidity 
 * including data gathering from sensors using hal classes
*/
#include "globals.h" 
#include "appGlobals.h"
#include "birdenv.h"
#include "birdfiles.h"
#include  <string.h>
#include <Wire.h>


BirdEnvironment oBirdEnvironment;



// Public methods
//=========================================================


/**
 * @brief Checks the availability and functionality of the BME680_CUSTOM sensor on the I2C bus.
 * 
 * This function initializes the I2C bus if it has not been initialized yet, 
 * identifies the presence of a device at the BME680_CUSTOM's default I2C address (0x76), 
 * and verifies that the device is a valid Bosch BME680_CUSTOM sensor. If the sensor is 
 * successfully detected and verified, it marks the sensor as available for use.
 * 
 * @return true  If the BME680_CUSTOM sensor is successfully detected and verified.
 * @return false If the sensor is not present, or if the detected device is not a valid BME680_CUSTOM sensor.
 */
bool BirdEnvironment::CheckSensorBME680_CUSTOM(){


 
    if(!this->_wireInitilized) 
    {
       Wire.setPins(I2C_SDA, I2C_SCL );       // Set I2C  Pins:  DA & CL  for reading BME680_CUSTOM
       Wire.begin();
       LOG_INF("I2C started at %dkHz", Wire.getClock() / 1000);
       this->_wireInitilized = true;
    }
    

  // identify address of active I2C device at Addr0x76
 
    if (checkI2C(BME680_CUSTOM::Addr0x76)) {
      LOG_INF("I2C device present at address: 0x%02X\n", BME680_CUSTOM::Addr0x76); 
    }
    else {
      LOG_ERR("missing I2C device at address: 0x%02X\n", BME680_CUSTOM::Addr0x76);
      return false;
    }
    // device is on I2C Bus , Now check for the correct type.  Must be an Bosch BME680_CUSTOM
    bool  id = _bme680.begin();
    if(!id)
    { 
      LOG_ERR("Could not start bme680!"); 
      return false;
    }
  // remember the working sensor in this object
  LOG_INF("BME680_CUSTOM sensor found and working at address: 0x%02X\n", BME680_CUSTOM::Addr0x76); 
  this->_bme680IsAvailable = true;
  return true;   // Success

}


/*

// CheckSensorDHT22
// returns 0  if a working DHT22 Sensor is available
// returns 1  if sensor is present but not working
// returns 2  if there no sensor found

bool BirdEnvironment::CheckSensorDHT22(){

// Setup DHT and try  to read;

  Serial.println("Setup DHT");
  _am2302.begin();
  _am2302.read();
  float temp = _am2302.get_Temperature();
  float hum = _am2302.get_Humidity();
  if (temp == 0.0 || hum == 0.0)           //TODO:  This is not suffient  ,  make better
    return false;
  else {
    // remember the working sensor in this object
    this->_am2302IsAvailable = true;
     return true;  
  }
                       
}
*/
bool BirdEnvironment::begin()
{
  bool ret;
  // Initialize environment  sensors.
    ret = CheckSensorBME680_CUSTOM();
//    if(!ret)
//      ret = CheckSensorDHT22();
    lastReadMillis = 0;
    return ret;
}

bool BirdEnvironment::GetEnvironmentDataAsJson(char *jsonString, int maxlen)
{
  return false;
}

bool BirdEnvironment::isSensorAvailable() { return _bme680IsAvailable; }

float BirdEnvironment::getTemperatur() {readSensorValues(); return temperature;}
float BirdEnvironment::getrelHumidity() {readSensorValues(); return relHumidity;}
float BirdEnvironment::getairPressure() {readSensorValues(); return airPressure;}

// private methods


/**
 * @brief Reads sensor values from the BME680_CUSTOM sensor if available and updates the environment data.
 * 
 * This function checks if the BME680_CUSTOM sensor is available and reads temperature, relative humidity, 
 * and air pressure data from the sensor. The sensor values are normalized and stored in the 
 * corresponding member variables. The function ensures that sensor readings are performed at 
 * intervals greater than 3000 milliseconds to avoid excessive polling.
 * 
 * @return true if the sensor values were successfully read and updated, false otherwise.
 * 
 * @note The BME680_CUSTOM sensor provides:
 *       - Temperature in milli-degrees Celsius (m°C), which is converted to degrees Celsius (°C).
 *       - Relative humidity in per mille (‰RH), which is converted to percentage (%RH).
 *       - Pressure in Pascal (Pa), which is converted to hectopascal (hPa).
 */
bool BirdEnvironment::readSensorValues() {
   if(_bme680IsAvailable) 
   {
    // Read temperature, temperature and humidity data from sensor.
    // after successful read, data result of BME680_CUSTOM::read() operation is:
    // - humidity: 0 .. 1000 per mille rel. humidity (‰RH)
    // - pressure: 30000 .. 110000 Pascal (Pa)
    // - temperature: -40000 .. 85000 milli deg. Celsius (m°C)   
        BME680_CUSTOM::Data data;

      // Read unnormalized  temperature, temperature and humidity from sensor.
      //  LOG_INF("current millis %d, last millis %d , diff = %d", millis(), lastReadMillis, millis() - lastReadMillis);
        if(millis() - lastReadMillis > 3000) {
           this->_bme680.read(data);
           temperature=data.temperature;
           relHumidity=data.humidity; 
           lastReadMillis =millis();
        }
        LOG_INF("BME680_CUSTOM sensor values read: temperature = %0.1f°C ,  humidity = %0.1f rH", temperature, relHumidity);
        return true;
    } else {
        LOG_ERR("BME680_CUSTOM sensor not available, cannot read values.");
    }
  return false;
}


/**
 * @brief Checks if an I2C device is present at the specified address.
 * 
 * This function initiates an I2C transmission to the given address and checks
 * if the device responds. It is useful for verifying the presence of a device
 * on the I2C bus.
 * 
 * @param addr The 7-bit I2C address of the device to check.
 * @return true if a device is present at the specified address, false otherwise.
 */
bool BirdEnvironment::checkI2C(byte addr) {
  // check if device present at address
    Wire.beginTransmission(addr);
    return !Wire.endTransmission(true);
    }

/**
 * @brief Starts the process of collecting environmental data for movement.
 * 
 * This function allocates memory for a JSON string, collects environmental data 
 * either from sensors or through simulation, and writes the data to a JSON file. 
 * It also handles state transitions for the station and logs relevant information.
 * 
 * @return true if the process completes successfully, false if memory allocation fails.
 * 
 * @note The function uses dynamic memory allocation for the JSON string. Ensure 
 *       sufficient memory is available to avoid allocation failure.
 * 
 * @details
 * - Allocates memory for a JSON string using `ps_malloc`.
 * - Logs an error and transitions to the `ENVREADING_FAILED` state if memory allocation fails.
 * - Retrieves the current time and checks if the sensor is available.
 * - If the sensor is available, it collects data using `createJsonForMovement`.
 * - If the sensor is unavailable, it simulates data using `simulateJsonForMovement`.
 * - Writes the JSON data to a file specified by `oBirdiary.CurrentMovementFiles.currentJsnFileName`.
 * - Frees the allocated memory for the JSON string.
 * - Transitions to the `ENVREADING_DONE` state upon successful completion.
 */
bool BirdEnvironment::startCollectEnvironmentForMovement(){

  char* jsonString = (char*)ps_malloc(1000);
  if(!jsonString) 
  {
    LOG_ERR(" malloc failed to get json string");
    oBirdiary.sendStateTransition(StationTransitions::ENVREADING_FAILED);
    return false;
  }
  
  LOG_DBG(" using file (%s)",oBirdiary.CurrentMovementFiles.currentJsnFileName);
  gettimeofday(&oBirdiary.environmentCollectTimeRaw,NULL);
  if(oBirdEnvironment.isSensorAvailable())
  {
    createJsonForMovement(jsonString);
  } else
  {
    simulateJsonForMovement(jsonString);
  }
  oBirdFiles.writeJsonFile(jsonString, oBirdiary.CurrentMovementFiles.currentJsnFileName) ;    // TODO: make file in the right spot of the SD
  free (jsonString);
  oBirdiary.sendStateTransition(StationTransitions::ENVREADING_DONE);
  return true;
};

/**
 * @brief Starts the process of collecting environmental data.
 * 
 * This function initializes the collection of environmental data by creating
 * a JSON file to store the data, publishing the data to MQTT topics if the 
 * MQTT connection is active, and writing the data to a file. If the sensor 
 * is unavailable, simulated data is used instead.
 * 
 * @details
 * - The function builds a file name based on the current date and time.
 * - Creates a folder for the date if it does not already exist.
 * - Checks if the sensor is available:
 *   - If available, retrieves temperature, humidity, and air pressure data,
 *     and publishes them to MQTT topics if WiFi is connected.
 *   - If unavailable, generates simulated data.
 * - Writes the collected or simulated data to a JSON file.
 * - Frees allocated memory for the JSON string.
 * 
 * @return true Always returns true to indicate the process was initiated.
 * 
 * @note 
 * - Ensure that the `STORAGE` object is properly initialized for file operations.
 * - MQTT publishing requires an active WiFi connection and `mqtt_active` to be true.
 * - The function logs warnings if the file name is truncated.
 * 
 * @warning 
 * - Memory for the JSON string is dynamically allocated and must be freed to avoid memory leaks.
 * - Ensure `FILE_NAME_LEN` is sufficient to avoid truncation of file names.
 */
bool BirdEnvironment::startCollectEnvironment(){

 // build name file to include actual dateTime
  char partName[64];
  gettimeofday(&oBirdiary.environmentCollectTimeRaw,NULL);

  folderNameFromDate(partName, sizeof(partName));
  STORAGE.mkdir(partName);  // make date folder if not present
  fileNameFromDateAndTime(partName, sizeof(partName));

   // build name file to include extension
  int alen = snprintf(oBirdiary.currentJsnEnvFileName, FILE_NAME_LEN - 1, "%s.%s",  partName, ENV_EXT);
  if (alen > FILE_NAME_LEN - 1) LOG_WRN("file name truncated");

  char* jsonString = (char*)ps_malloc(400);
  LOG_DBG("startCollectEnvironment using file (%s)",oBirdiary.currentJsnEnvFileName);
  if(oBirdEnvironment.isSensorAvailable())
  {
     createJsonForEnvTracking(jsonString);
     if (mqtt_active) {   
       if ((WiFi.status() == WL_CONNECTED))
       {        
          char floatText[10]; 
          sprintf(floatText,"%.2f",this->getTemperatur());              
          mqttPublishToTopic(floatText,"weather/temperature");
          sprintf(floatText,"%.2f",this->getrelHumidity());  
          mqttPublishToTopic(floatText,"weather/humidity");
          sprintf(floatText,"%.2f",this->getairPressure());  
          mqttPublishToTopic(floatText,"weather/airpressure");
          currentStackUsage();

       }
     }

  } else
  {
     simulateJsonForEnvTracking(jsonString);
  }
  oBirdFiles.writeJsonFile(jsonString, oBirdiary.currentJsnEnvFileName) ;
  
   free (jsonString);
   return true;
};


int BirdEnvironment::createJsonForMovement(char* jsonString ) {

  char movementStartTimeString[MAXDTLEN], movementEndTimeString[MAXDTLEN], environmentCollectTimeString[MAXDTLEN];
  //movementWeight is set from the scale at the time when the bird disappears

  oBirdiary.dtStringFromEpoch(movementStartTimeString,oBirdiary.movementStartTimeRaw);
  oBirdiary.dtStringFromEpoch(movementEndTimeString, oBirdiary.movementEndTimeRaw);
  oBirdiary.dtStringFromEpoch(environmentCollectTimeString, oBirdiary.environmentCollectTimeRaw);

  return sprintf(jsonString, "{\"start_date\": \"%s\", \"end_date\": \"%s\", \"environment\": {\"date\": \"%s\", \"temperature\": %.2f, \"humidity\": %.2f , \"airpressure\": %.2f, \"illuminance\": %.2f }, \"weight\": %.2f, \"audio\": \"audioKey\", \"video\": \"videoKey\"}\r\n",
                 movementStartTimeString, movementEndTimeString, environmentCollectTimeString, 
                 oBirdEnvironment.getTemperatur(), oBirdEnvironment.getrelHumidity() ,oBirdEnvironment.getairPressure(), lightLevel * 1000.0, oBirdiary.birdRealWeight);
}
int BirdEnvironment::simulateJsonForMovement(char* jsonString) {

  char movementStartTimeString[MAXDTLEN], movementEndTimeString[MAXDTLEN], environmentCollectTimeString[MAXDTLEN];
  //movementWeight is set from the scale at the time when the bird disappears

  oBirdiary.dtStringFromEpoch(movementStartTimeString, oBirdiary.movementStartTimeRaw);
  oBirdiary.dtStringFromEpoch(movementEndTimeString, oBirdiary.movementEndTimeRaw);
  oBirdiary.dtStringFromEpoch(environmentCollectTimeString, oBirdiary.environmentCollectTimeRaw);

  return sprintf(jsonString, "{\"start_date\": \"%s\", \"end_date\": \"%s\", \"environment\": {\"date\": \"%s\", \"temperature\": %.2f, \"humidity\": %.2f , \"airpressure\": %.2f, \"illuminance\": %.2f }, \"weight\": %.2f, \"audio\": \"audioKey\", \"video\": \"videoKey\"}\r\n",
                 movementStartTimeString, movementEndTimeString, environmentCollectTimeString, 
                 0.0,  0.0,  0.0, lightLevel * 1000.0, oBirdiary.birdRealWeight);
}


int BirdEnvironment::createJsonForEnvTracking(char* jsonString) {

  char  environmentCollectTimeString[MAXDTLEN];
  oBirdiary.dtStringFromEpoch(environmentCollectTimeString, oBirdiary.environmentCollectTimeRaw);

  return sprintf(jsonString, "{\"date\": \"%s\", \"temperature\": %.2f, \"humidity\": %.2f, \"airpressure\": %.2f, \"illuminance\": %.2f }\r\n",
                environmentCollectTimeString,oBirdEnvironment.getTemperatur(), oBirdEnvironment.getrelHumidity(),oBirdEnvironment.getairPressure(), lightLevel * 1000.0);
}

int BirdEnvironment::simulateJsonForEnvTracking(char* jsonString) {

  char  environmentCollectTimeString[MAXDTLEN];
  oBirdiary.dtStringFromEpoch(environmentCollectTimeString,oBirdiary.environmentCollectTimeRaw);

  return sprintf(jsonString, "{\"date\": \"%s\", \"temperature\": %.2f, \"humidity\": %.2f, \"airpressure\": %.2f, \"illuminance\": %.2f }\r\n",
                environmentCollectTimeString,0.0, 0.0, 0.0, lightLevel * 1000.0);
}
