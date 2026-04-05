/**
 * @file birdiary.cpp
 * @brief Implementation of the Birdiary class with special data and utilities for the Birdiary project.
 * 
 * This file contains the implementation of the Birdiary class, which provides functionalities 
 * for managing bird-related data, environmental tracking, and system configurations. It includes 
 * methods for initializing peripherals, handling JSON configuration files, managing state transitions, 
 * and generating data for bird movements and environmental tracking.
 * 
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 * 
 * @details
 * The Birdiary class is designed to support the Birdiary project by providing the following features:
 * - Initialization of hardware peripherals such as scales and environmental sensors.
 * - Management of bird movement data, including weight, timestamps, and environmental conditions.
 * - JSON-based configuration management for system settings.
 * - State transition handling using FreeRTOS queues.
 * - Utility functions for generating filenames and formatted date-time strings.
 * - Logging and error handling for system events.
 * 
 * The implementation leverages the ArduinoJson library for JSON parsing and serialization, 
 * and FreeRTOS for task synchronization.
 * 
 * @note This file is part of the Birdiary project and is intended for use with the Arduino platform.
 * 
 * @author WB 2024
 */



#include "FS.h"
#include "globals.h" 

#include "appGlobals.h"
#include "birdiary.h"
#include "birdenv.h"
#include "birdscale.h"
#include "birdfiles.h"
#include "birdcom.h"
#include  <string.h>
#include <queue.h>



Birdiary oBirdiary;
QueueHandle_t xMainStatesQueueHandle;
static fs::FS fp = STORAGE;

Birdiary::Birdiary(){
    stationMode=StationMode::STATION_TEST;   // for now, start in test mode
  /* Create a queue capable of containing 10 unsigned long values. */
    xMainStatesQueueHandle = xQueueCreate( 10, sizeof( StationStates) );
};

Birdiary::~Birdiary(){
};

// Public functions
/**
 * @brief Initializes the Birdiary system.
 * 
 * This function initializes the Birdiary system by setting up the necessary
 * peripherals and environment hardware. It logs the initialization process
 * and returns the status of the initialization.
 * 
 * @return true if all peripherals and environment hardware are initialized successfully, 
 *         false otherwise.
 */
bool Birdiary::begin()
{
    bool ret;
    LOG_INF("Birdiary begin()");
    
    oBirdFiles.begin();

    //Initialize periphery scale and environment hardware. 
    ret = oBirdScale.begin();
    ret |= oBirdEnvironment.begin();
    return ret;
    
}

/**
 * @brief Sets the box ID for the Birdiary object.
 * 
 * This function assigns the provided box ID to the oBirdCom.boxID member
 * and resets the station name to an empty string. It also updates the 
 * JSON configuration file to reflect these changes.
 * 
 * @param boxid The new box ID to be set.
 */
void Birdiary::setBoxID(String boxid)
{
  
  oBirdCom.boxID = boxid;
  oBirdCom.stationName = "";
  updateJsonConfigFile();
}

bool Birdiary::isBoxIDNotBlankOrComment()
{
   return oBirdCom.isBoxIDNotBlankOrComment();
}

void Birdiary::scaleStartUserCalibrating()
{
    recalibrateScale();
}

 void Birdiary::scaleEndUserCalibrating()
 {
  oBirdScale.scaleCalibrationDone(weightThreshold);
  updateJsonConfigFile();
 }

void Birdiary::recalibrateScale()
{
  oBirdScale.recalibrate();
}

bool Birdiary::tare()
{
  return oBirdScale.tare();
}
void Birdiary::scaleSetNewZeroValue()
{
  oBirdScale.scaleSetNewZeroValue();
}

bool Birdiary::isScaleAvailable() {    return oBirdScale.isSensorAvialable();}

bool Birdiary::isEnvAvailable()  {   return oBirdEnvironment.isSensorAvailable();}


bool Birdiary::isCalibrated(){    return oBirdScale.isCalibrated();}

bool Birdiary::isTared() {     return oBirdScale.isTared(); }




 void Birdiary::scaleSetNewCalibrationWeight(float w)  {
    oBirdScale.scaleSetCalibrationWeight(w ); 
    //updateJsonConfigFile();
    }


void Birdiary::startMovement() {
  LOG_INF("startMovement ()");
  forceRecord = true;
  gettimeofday(&movementStartTimeRaw,NULL);
}
void Birdiary::stopMovement() {
   LOG_INF("stopMovement ()");
     forceRecord = false;
  gettimeofday(&movementEndTimeRaw,NULL);
}

bool Birdiary::startCollectEnvironmentForMovement(){
   return oBirdEnvironment.startCollectEnvironmentForMovement(); 
};

bool Birdiary::startCollectEnvironment(){
  return oBirdEnvironment.startCollectEnvironment();
}


/**
 * @brief Converts an epoch time to a formatted date-time string.
 *
 * This function takes an epoch time (in the form of a timeval structure) and converts it to a 
 * human-readable date-time string in the format "YYYY-MM-DD HH:MM:SS".
 *
 * @param timeString A character array where the formatted date-time string will be stored.
 *                   The array should be large enough to hold the resulting string.
 * @param rawtime A timeval structure containing the epoch time to be converted.
 */
void Birdiary::dtStringFromEpoch(char* timeString, struct timeval rawtime) {
  struct tm* timeinfo;
  timeinfo = localtime( &rawtime.tv_sec);
  // 2024-02-29 14:04:26.792235
  strftime(timeString, MAXDTLEN, "%F %T", timeinfo );
  //printf("%s.%06u\n", timeString,rawtime.tv_usec);
 
  
}

/**
 * @brief Generates a filename based on the given epoch time and extension.
 *
 * This function converts the given epoch time to a formatted string representing
 * the date and time, and appends the provided file extension to create a complete
 * filename.
 *
 * @param filename A pointer to a character array where the generated filename will be stored.
 * @param rawtime A struct timeval containing the epoch time to be converted.
 * @param ext A string representing the file extension to be appended to the filename.
 */
void Birdiary::dtFilenameFromEpoch(char* filename, struct timeval rawtime, const char *ext) {
  struct tm* timeinfo;
  timeinfo = localtime( &rawtime.tv_sec);
  // 2024-02-29 14:04:26.792235
  strftime(filename, MAXDTLEN, "%Y%m%d%H%M%S", timeinfo );
  //printf("%s\n", timeString,rawtime.ext);
  sprintf(filename,"%s.%s",filename,ext);
  
}

// Upload Video, Audio and Environment Data files from SD card  remote server using HTTP Post
//

int Birdiary::createJsonForMovement(char* jsonString) {

  char movementStartTimeString[MAXDTLEN], movementEndTimeString[MAXDTLEN], environmentCollectTimeString[MAXDTLEN];
  //movementWeight is set from the scale at the time when the bird disappears

  dtStringFromEpoch(movementStartTimeString, movementStartTimeRaw);
  dtStringFromEpoch(movementEndTimeString, movementEndTimeRaw);
  dtStringFromEpoch(environmentCollectTimeString, environmentCollectTimeRaw);

  return sprintf(jsonString, "{\"start_date\": \"%s\", \"end_date\": \"%s\", \"environment\": {\"date\": \"%s\", \"temperature\": %.2f, \"humidity\": %.2f , \"airpressure\": %.2f, \"illuminance\": %.2f }, \"weight\": %.2f, \"audio\": \"audioKey\", \"video\": \"videoKey\"}\r\n",
                 movementStartTimeString, movementEndTimeString, environmentCollectTimeString, 
                 oBirdEnvironment.getTemperatur(), oBirdEnvironment.getrelHumidity() ,oBirdEnvironment.getairPressure(), lightLevel * 1000.0, birdRealWeight);
}
/**
 * @brief Simulates a JSON string for bird movement data.
 *
 * This function generates a JSON string containing information about bird movement,
 * including start and end times, environmental data, weight, and media keys.
 *
 * @param jsonString A pointer to a character array where the generated JSON string will be stored.
 * @return The number of characters written to the jsonString, excluding the null terminator.
 *
 * The JSON string format is as follows:
 * {
 *   "start_date": "YYYY-MM-DDTHH:MM:SSZ",
 *   "end_date": "YYYY-MM-DDTHH:MM:SSZ",
 *   "environment": {
 *     "date": "YYYY-MM-DDTHH:MM:SSZ",
 *     "temperature": float,
 *     "humidity": float,
 *     "airpressure": float,
 *     "illuminance": float
 *   },
 *   "weight": float,
 *   "audio": "audioKey",
 *   "video": "videoKey"
 * }
 */
int Birdiary::simulateJsonForMovement(char* jsonString) {

  char movementStartTimeString[MAXDTLEN], movementEndTimeString[MAXDTLEN], environmentCollectTimeString[MAXDTLEN];
  //movementWeight is set from the scale at the time when the bird disappears

  dtStringFromEpoch(movementStartTimeString, movementStartTimeRaw);
  dtStringFromEpoch(movementEndTimeString, movementEndTimeRaw);
  dtStringFromEpoch(environmentCollectTimeString, environmentCollectTimeRaw);

  return sprintf(jsonString, "{\"start_date\": \"%s\", \"end_date\": \"%s\", \"environment\": {\"date\": \"%s\", \"temperature\": %.2f, \"humidity\": %.2f , \"airpressure\": %.2f, \"illuminance\": %.2f }, \"weight\": %.2f, \"audio\": \"audioKey\", \"video\": \"videoKey\"}\r\n",
                 movementStartTimeString, movementEndTimeString, environmentCollectTimeString, 
                 0.0,  0.0,  0.0, lightLevel * 1000.0, birdRealWeight);
}


int Birdiary::createJsonForEnvTracking(char* jsonString) {
  return oBirdEnvironment.createJsonForEnvTracking(jsonString);
}
 
int Birdiary::simulateJsonForEnvTracking(char* jsonString) {
   return   oBirdEnvironment.simulateJsonForEnvTracking(jsonString);
}


/**
 * @brief Sends a state transition to the main states queue.
 *
 * This function attempts to send a state transition event to the main states queue.
 * If the queue is full or the send operation fails, an error message is logged.
 *
 * @param sTr The state transition to be sent.
 */
void Birdiary::sendStateTransition(StationTransitions sTr)
{
      StationTransitions  recorderStopped = sTr;      
    if( xQueueSend( xMainStatesQueueHandle,  ( void * ) &sTr, ( TickType_t ) 1000 ) != pdPASS )     
      { LOG_ERR("xQueueSend %d, sende Fehler", sTr);  }
}

void Birdiary::resetInitBirdStat()
{
  LOG_DBG("resetInitBirdStat()");
  char currentDateString[MAXDTLEN];
  folderNameFromDate(currentDateString, sizeof(currentDateString));
    if (strcmp(oBirdiary.TodaysBirdStat.todaysDate, currentDateString+1) != 0) {
      LOG_DBG("clear TodaysBirdStat");
      memset(&oBirdiary.TodaysBirdStat, 0, sizeof(TodaysBirdStat));
      strncpy(oBirdiary.TodaysBirdStat.todaysDate,currentDateString+1,  sizeof(oBirdiary.TodaysBirdStat.todaysDate));
      
    }
    LOG_DBG("TodaysBirdStat.todaysDate=%s ",oBirdiary.TodaysBirdStat.todaysDate  );
}

/**
 * @brief Sets the file names for different movement file types based on the given base file name.
 *
 * This function sets the file names for WAV, AVI, and JSON files in the provided MovementFileSet
 * structure by copying the base file name and changing the file extension accordingly.
 *
 * @param mvs Pointer to a MovementFileSet structure where the file names will be set.
 * @param fname The base file name to be used for setting the movement file names.
 */
void Birdiary::setMovementFileNames(MovementFileSet *mvs, const char * fname) {
    strcpy(mvs->currentWavFileName, fname);   changeExtension(mvs->currentWavFileName,WAV_EXT);
    strcpy(mvs->currentAviFileName, fname);   changeExtension(mvs->currentAviFileName,AVI_EXT);
    strcpy(mvs->currentJsnFileName, fname);   changeExtension(mvs->currentJsnFileName,JSON_EXT);
  }

 const char *Birdiary::GetResetReasonString()
  {
      return resetReason;
  }

  /**
   * @brief Sets the reset reason string and optionally logs it.
   *
   * This function sets the reset reason string to the provided value and, if requested,
   * logs the reason string. It also writes the reset reason along with the current timestamp
   * to a remote log file stored in the LittleFS filesystem.
   *
   * @param reasonString The reason string to set.
   * @param useLog If true, the reason string will be logged using the LOG_INF macro.
   */
  void Birdiary::SetResetReasonString(const char *reasonString, bool useLog)
  {
    resetReason = reasonString;
    if(useLog)LOG_INF("%s", reasonString);

    // Open remote file
    LittleFS.mkdir(LOG_DIR);   //Just in case it is not there
    fs:File bootlog_remote_fp = LittleFS.open(BOOTLOG_FILE_PATH, "a");
    if (bootlog_remote_fp == 0)
    {
      if(useLog) LOG_ERR("Failed to open LittleFS bootlog file %s", BOOTLOG_FILE_PATH);
    }
    else
    {
      char outbuf[24];
      time_t currEpoch = getEpoch();
      strftime(outbuf, sizeof(outbuf), "%Y-%m-%d %H:%M:%S", localtime(&currEpoch));
      bootlog_remote_fp.printf("%s %s\n", outbuf, reasonString);     
      bootlog_remote_fp.close();
       if(useLog) LOG_INF("geschrieben: %s %s\n", outbuf, reasonString);
    }
  }

  void Birdiary::setMovementWeight(float w) { 
     movementWeight = round(w);
     if(movementWeight < 0.1) movementWeight = 0.0; // avoid negative weight   
  }
  float Birdiary::getMovementWeight()  {    return movementWeight;  }

   void Birdiary::setBirdRealWeigth(float w) { birdRealWeight = w; }
   float Birdiary::getBirdRealWeight(){ return birdRealWeight;   }
  

   void Birdiary::setCalibrationWeight(float w) { oBirdScale.calibration_weight = w; }

   void Birdiary::setCalibrationWeight() { oBirdScale.recalibrate(); }

   /* Constants that aren't configurable in menuconfig */
   // #define WEB_SERVER "85.215.162.142"     // IONOS Server
   // #define WEB_PORT "80"

   // #define WEB_SERVER "192.168.178.110"  // Wilfrieds Ubuntu

#define WEB_SERVER "wiediversistmeingarten.org" // Wilfrieds Ubuntu

#define WEB_PORT "443"
#define WEB_PORT_BIN 443
   // TestStation am 25.Apr.2024
   // #define WEB_PATH "/api/movement/0545a063-89a8-4598-8092-0cf7a207b91d"   // Station: Duisbird from  Maker Space Duisburg (Type is Exhibit)
#define WEB_PATH "/api/movement/2edc81b1-3bd4-4690-9b14-322e74e96d74" // Station Makespace   (Type Test)
#define BOUNDARY "X-ESP32S3_CAM"

   /**
    * @brief Reads the JSON configuration file and updates the Birdiary settings.
    *
    * This function attempts to read a JSON configuration file from the filesystem.
    * If the file does not exist, it creates a new one using internal default data.
    * The JSON data is then parsed and used to update various configuration settings
    * for the Birdiary system.
    *
    * The function performs the following steps:
    * 1. Attempts to open the configuration file.
    * 2. If the file does not exist, creates a new file with default configuration data.
    * 3. Reads the content of the file into a buffer.
    * 4. Parses the JSON data from the buffer.
    * 5. Updates the Birdiary settings based on the parsed JSON data.
    *
    * The settings updated include:
    * - Server URL
    * - Station information (box ID, weight thresholds, time settings, calibration data)
    * - Miscellaneous settings (log level)
    *
    * If parsing the JSON data fails, the function logs an error and attempts to use
    * the internal default configuration data.
    *
    * @note This function uses the ArduinoJson library for JSON parsing.
    */
   void Birdiary::readJsonConfigFile()
   {

       // Allocate the JSON document
       JsonDocument json_doc;
       JsonObject json_obj; // json accessor

       int read_len;
       char buf[1000];

       LOG_INF("Reading JSON Config File from:  %s\n", Config_Filename);

       fs::File file = fp.open(Config_Filename);
       if (!file)
       {
           LOG_ERR("Can't open  %s, try to create one from internal data", Config_Filename);
           file = fp.open(Config_Filename, FILE_WRITE);
           if (file)
           {
               LOG_INF("creating JSON Config File on:  %s", Config_Filename);
               file.write((uint8_t *)setupConfig_json, strlen(setupConfig_json));
               file.close();
               file = fp.open(Config_Filename);
           }
       }
       if (!file)
       {
           LOG_ERR("Can't open  file: %s, using internal values\n", Config_Filename);
           memset(buf, 0, sizeof(buf));
           strncpy(buf, setupConfig_json, sizeof(buf) - 1);
           read_len = strlen(buf);
       }
       else
       { // file exists try to read
           int avail_len = file.available();
           if (avail_len > sizeof(buf) - 1)
               avail_len = sizeof(buf) - 1;
           int read_len = file.readBytes(buf, avail_len); // read all to
           file.close();
       }
       DeserializationError error = deserializeJson(json_doc, buf); // convert test to json
                                                                    // Test if parsing succeeds.
       if (error)
       {
           LOG_ERR("deserializeJson() failed: %s,  len= %d", error.c_str(), read_len);
           LOG_INF("buf: [%s]", buf);

           error = deserializeJson(json_doc, setupConfig_json); // convert test to json
           if (error)
           {
               LOG_ERR("deserializeJson() on template failed: %s", error.c_str());
           }
       }

       JsonVariant server = json_doc["server"];
       oBirdCom.url = !server.isNull() ? server["url"].as<String>() : String("");

       JsonVariant station = json_doc["station"];
       if (!station.isNull())
       {

           oBirdCom.boxID = station["boxId"].as<String>();

           weightThreshold = station["weightThreshold"];
           maxAcceptedWeight = station["maxAcceptedWeight"];
           minimumTimeBetweenBirds = station["minimumTimeBetweenBirds"];
           if (minimumTimeBetweenBirds == 0)
               minimumTimeBetweenBirds = 20;
           minimumBirdStayToKeepRecords = station["minimumBirdStayToKeepRecords"];
           if (minimumBirdStayToKeepRecords == 0)
               minimumBirdStayToKeepRecords = 6;
           maximumBirdStayForRecording = station["maximumBirdStayForRecording"];
           if (maximumBirdStayForRecording == 0)
               maximumBirdStayForRecording = 30;

           oBirdScale.calibration_weight = station["calibration_weight"];                           // calibration wait in gramm
           oBirdScale.calibration_weight_sensor_value = station["calibration_weight_sensor_value"]; // sensor raw zero value
           oBirdScale.terminal_weight_sensor_value = station["terminal_weight_sensor_value"];       // sensor row value with calibrate weight
           oBirdScale.scale_is_calibrated = station["scale_is_calibrated"];
           weightResetInMinutes = station["weightResetInMinutes"];

           environmentTimeDeltaInMinutes = station["environmentTimeDeltaInMinutes"];
           checkForNotSentFilesInMinutes = station["checkForNotSentFilesInMinutes"];

           cameraRotation = station["cameraRotation"];
       }
       JsonVariant misc = json_doc["misc"];
       if (!misc.isNull())
       {
           loglevel = misc["loglevel"];
       }
       String datetimestr = json_doc["creationDate"].as<String>();
       LOG_INF("Got values: creationDate                    %s ", datetimestr.c_str());
       LOG_INF("Got values: server host                     %s ", oBirdCom.url.c_str());
       LOG_INF("Got values: boxid                           %s ", oBirdCom.boxID.c_str());
       LOG_INF("Got values: environmentTimeDeltaInMinutes   %d ", environmentTimeDeltaInMinutes);
       LOG_INF("Got values: minimumTimeBetweenBirds         %d ", minimumTimeBetweenBirds);
       LOG_INF("Got values: minimumBirdStayToKeepRecords    %d ", minimumBirdStayToKeepRecords);
       LOG_INF("Got values: maximumBirdStayForRecording     %d ", maximumBirdStayForRecording);
       LOG_INF("Got values: checkForNotSentFilesInMinutes   %d ", checkForNotSentFilesInMinutes);
       LOG_INF("Got values: weightThreshold                 %0.1f", weightThreshold);
       LOG_INF("Got values: calibration_weight (gramm)      %0.1f", oBirdScale.calibration_weight);
       LOG_INF("Got values: calibration_weight_sensor_value %d ", oBirdScale.calibration_weight_sensor_value);
       LOG_INF("Got values: terminal_weight_sensor_value    %d ", oBirdScale.terminal_weight_sensor_value);
       LOG_INF("Got values: scale_is_calibrated             %u ", oBirdScale.scale_is_calibrated);
       LOG_INF("Got values: weightResetInMinutes            %d ", weightResetInMinutes);
   }

//update assumes that the json file exist on SD-Card
/**
 * @brief Updates the JSON configuration file with the latest settings.
 * 
 * This function reads the existing JSON configuration file, updates it with the current
 * settings, and writes the updated JSON back to the file. It assumes that the file can be
 * created if it does not already exist.
 * 
 * 
 * If the file cannot be opened for reading or writing, appropriate error messages are logged.
 */
void Birdiary::updateJsonConfigFile() {

  JsonDocument json_doc;
  JsonObject json_obj; // json accessor


  // Allocate the JSON document
  //JsonDocument json_doc;
  char buf[1000];

  LOG_INF("Reading JSON Config File for update from:  %s\n", Config_Filename);
  
  fs::File file = fp.open(Config_Filename,FILE_READ);
  if (!file) {
    LOG_ERR("Can't open  %s, No update", Config_Filename);
    return;
  } else {
 
    int avail_len = file.available();
    if(avail_len > sizeof(buf)-1) avail_len = sizeof(buf)-1;
    int read_len = file.readBytes(buf, avail_len-1);  // read all to buffer 
    file.close();
    buf[read_len] = 0;
    // Update json on SD-Card. The possibility to create a file is assumed to be given at this point
    //LOG_INF(" deserializeYml(json_doc, %s",buf);
    deserializeJson(json_doc, buf);  // convert json to json

    char datetimestr[30];
    struct timeval timeRaw;
    gettimeofday(&timeRaw,NULL);
    dtStringFromEpoch(datetimestr,timeRaw );

    json_doc["creationDate"]=datetimestr;
    json_doc["station"]["boxId"]=oBirdCom.boxID.c_str();

    json_doc["station"]["environmentTimeDeltaInMinutes"]=environmentTimeDeltaInMinutes;
    json_doc["station"]["minimumTimeBetweenBirds"]= minimumTimeBetweenBirds;
    json_doc["station"]["minimumBirdStayToKeepRecords"] =   minimumBirdStayToKeepRecords ; 
    json_doc["station"]["maximumBirdStayForRecording"]  =   maximumBirdStayForRecording ; 
   
    json_doc["station"]["weightThreshold"]=weightThreshold;
    json_doc["station"]["calibration_weight"]=oBirdScale.calibration_weight;
    json_doc["station"]["calibration_weight_sensor_value"] = oBirdScale.calibration_weight_sensor_value;
    json_doc["station"]["terminal_weight_sensor_value"]=oBirdScale.terminal_weight_sensor_value;
    json_doc["station"]["scale_is_calibrated"]=oBirdScale.scale_is_calibrated;


    json_doc["station"]["cameraRotation"]=cameraRotation;
    json_doc["station"]["weightResetInMinutes"]=weightResetInMinutes;
    json_doc["station"]["checkForNotSentFilesInMinutes"]=checkForNotSentFilesInMinutes;

    serializeJson(json_doc,buf,sizeof(buf));
    LOG_INF("%s",buf);
    file = fp.open(Config_Filename, FILE_WRITE);
    if(!file)  {
      LOG_ERR("error write updated config %s", Config_Filename);
    } else {
      file.write((uint8_t*)buf,strlen(buf) );
      file.close();
    }
  }
}







