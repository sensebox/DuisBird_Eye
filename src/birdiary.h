/**
 * @file birdiary.h
 * @brief Header file for the Birdiary class, which provides data and utilities for the birdiary project.
 * 
 * This file defines the Birdiary class, its methods, and associated enums and structures. 
 * The Birdiary class is responsible for managing bird detection, recording, and environment data collection.
 * 
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 * 
 * @details
 * The Birdiary class includes methods for handling bird movement, environment data collection, 
 * and file management. It also provides utilities for managing station modes, states, and transitions.
 * The class interacts with external configurations and hardware components such as scales and cameras.
 * 
 * @note This file is part of the DuisBird project.
 * 
 * @author WB 2024
 */

#pragma once
#include "appGlobals.h"
#include <ArduinoJson.h>

//url:  https://wiediversistmeingarten.org         // is defined in config.json
#define Server_Host "wiediversistmeingarten.org"
#define Server_Port 443
#define Server_Environment_Endpoint "/api/environment/"
#define Server_Movement_Endpoint "/api/movement/"

#define  Config_Filename   DATA_DIR"/config.json"

#define MAXDTLEN 28

enum StationMode:   int { STATION_SETUP, STATION_TEST, STATION_NORMAL, STATION_ERROR};

enum StationStates: int  { INIT=0 , SETTINGS,MAINTENANCE, 
                           IDLE, RECORDING_VIDEO_AUDIO, BIRDPHASEOUT,  STORAGE_FINISH_UP, READING_ENVIRONMENT, FILE_CHECKING, SENDING_RECORDINGS, WAITING_FOR_BIRD_GONE, STREAMING , ERROR=666};

enum StationTransitions: int { NO_TRANSITION,
                          USER_REQ_SETTINGS_MODE, USER_REQ_TEST_MODE, USER_REQ_NORMAL_MODE,
                          SCALE_BIRD_POSSIBLY_DETECTED, SCALE_BIRD_DETECTED , SCALE_BIRD_DETECTION_ERROR, SCALE_BIRD_AWAY , 
                          SCALE_ERROR,  SCALE_NEEDS_CALIBRATION, SCALE_NEEDS_TARE , USER_REQ_CALIBRATING , USER_REQ_SCALE_SET_ZERO,  USER_REQ_SCALE_SET_WEIGHT,  SCALE_CALIBRATING_DONE , SCALE_CALIBRATING_ERROR, 
                          ENVREADING_DONE,ENVREADING_FAILED,
                          RECORDER_STARTED, RECORDER_STOPPED, RECORDER_EXCEED_FRAME_COUNT, RECORDER_MIN_SECONDS, 
                          TIMER_BIRDPHASEOUT_STARTED, TIMER_BIRDPHASEOUT_STOPPED, 
                          WEBSERVER_STREAMING_START, WEBSERVER_STREAMING_END, WEBSERVER_OTA_NEWCONFIG, WEBSERVER_OTA_UPDATE  , 
                          TIMER_READ_ENVIRONMENT, TIMER_CHECKFOR_FILES_TO_SEND,
                          FILECHECKER_DATA_TO_SEND,
                          WEBCLIENT_SENDING_BEGIN, WEBCLIENT_SENDING_DONE,
                          WIFI_CONNECTION_REESTABLISHED } ;        



class Birdiary {

public:

Birdiary();
~Birdiary();


  // public getter and setter functions
  
  const char *  GetResetReasonString ();
  void    SetResetReasonString (const char * reasonString, bool useLog);



  void setMovementWeight(float w);
  float getMovementWeight();

 
  void setBirdRealWeigth(float w);
  float getBirdRealWeight();

  void setCalibrationWeight(float w);
  void setCalibrationWeight();
  
  // public interface  functions

  void dtStringFromEpoch(char* timeString, struct timeval rawtime);
  void dtFilenameFromEpoch(char* timeString, struct timeval rawtime,const char* ext);
  bool begin();
  void setBoxID(String boxid);
  void readJsonConfigFile();
  void updateJsonConfigFile();
  void recalibrateScale();
 
 
  void startMovement();
  void stopMovement();

  bool startCollectEnvironment();
  bool checkForFilesToBeSent();
  bool startCollectEnvironmentForMovement();


  void sendStateTransition(StationTransitions sTr);
  

 // public interface inquiries
  bool isBoxIDNotBlankOrComment();
  bool isScaleAvailable();
  bool isEnvAvailable();
  bool isCalibrated();
  bool isTared();
  bool tare();
 

// public forwarding to containments

void scaleSetNewZeroValue();
void scaleSetNewCalibrationWeight(float w);
void scaleStartUserCalibrating();
void scaleEndUserCalibrating();

 // public interface instance variables

 // Used to determine the TOD for recording start and end. Will contain non localized time() data.
struct timeval movementStartTimeRaw;
struct timeval movementEndTimeRaw;

 // Used to calculate the minimum Time between birds to be accepted for a new recording
struct timeval movementRecordedTimeRaw;
// Used for metered weight and environment data during movement watching and  recording
float movementWeight;
// Used for sending the weight of the bird to the server after recording
float birdRealWeight;

struct timeval environmentCollectTimeRaw;

  // These file name variables are only valid during the recording 
  // sequence avi,waf and seconds later the environment data for movement.

struct MovementFileSet {
  char currentAviFileName[FILE_NAME_LEN];
  char currentWavFileName[FILE_NAME_LEN];
  char currentJsnFileName[FILE_NAME_LEN];
  
} CurrentMovementFiles;    // create one instance here

struct BirdStat {
  char todaysDate[11]; // /YYYYMMDD
  int birdCountTotal;
  int birdCountDetectionError;
  int birdCountNotRecordedSentError;
  int birdCountSent;
  int birdCountNotRecordedOverNight;
  int birdCountNotRecordedStayTooCloseToPrevious;
  int birdCountNotSentStayTooShort;
  int birdCountNotRecordedUnderWeight;
  int birdCountNotRecordedTooHeavy;
  
  float birdMeanWeight;
  float birdMeanStayTime;

} TodaysBirdStat;   // Bird Statistics for Today

struct BirdStat TotalBirdStat; // Bird Statistics since last SD card format
void resetInitBirdStat();


void setMovementFileNames(MovementFileSet *mfs, const char * fname);

char currentJsnEnvFileName[FILE_NAME_LEN];

  // count for the recordings since last reboot
  int  envFileCount;
  int  movementFileCount;

  StationMode stationMode;  // Station mode (setting, maintenance, normal)
  char lastStateText[30];   // Station state like IDLE,  RECORDING ....  as text

  // Configuration variables retrieved from the configs.json
  int environmentTimeDeltaInMinutes;
  float weightThreshold;
  int maxAcceptedWeight;
  int minimumTimeBetweenBirds; 
  int minimumBirdStayToKeepRecords;
  int maximumBirdStayForRecording;

  int weightResetInMinutes;
  int cameraRotation;        // This is not working for the ov2640 camera
  
  int checkForNotSentFilesInMinutes;
  int loglevel;
  bool dev_mode;
 //------------------------------------------------------

  


private:
// instance vaiables

const char*  resetReason = nullptr;

// helper methods


int createJsonForMovement(char* jsonString);
int simulateJsonForMovement(char* jsonString);
int createJsonForEnvTracking(char* jsonString);
int simulateJsonForEnvTracking(char* jsonString);






};

extern  Birdiary oBirdiary;
extern  QueueHandle_t xMainStatesQueueHandle;

extern  TaskHandle_t  fileCheckTaskHandle ; 
extern  void fileCheckTask(void *args);
             


