
/* Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg. 
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * 
 * WB 2024
 *
 *  Implementation of the Arduino Main  with special data and utilities for the birdiary project
 *  This File handles setup and the main states. 
*/

// #define CAMERA_MODEL_ESP32S3_CAM_OV2640  defined in appGlobals.h
#undef CONFIG_ARDUINO_LOOP_STACK_SIZE
#define CONFIG_ARDUINO_LOOP_STACK_SIZE 8 * 1024
//SET_LOOP_TASK_STACK_SIZE(12 * 1024);

#include <time.h>
#include "appGlobals.h"
#include "birdcom.h"
#include "birdenv.h"
#include "birdfiles.h"


// #include <RunningMedian.h> //calculate median of measured weight values

// HX711 App Layer
#include "birdscale.h"

TaskHandle_t mainStatesHandle = nullptr;

// reverse counting timers used in checkTimebasedActions(). 
// The time is 1s * configValue
// the initial values are set in setup after reading the config.json file
// a negative value disables the feature.

int checkBirdPhaseoutDeltaCount = -1;
int environmentTimeDeltaCount = -1;
int weightResetCount = -1;
int checkForNotSentFilesCount = -1;
int stationNameTimeDeltaCount = -1;
int stationModeCheckTimeDeltaCount = -1;
int stationSanityCheckTimeDeltaCount = 1 * 60;  // check station sanity every 15 minutes


#ifdef DEV_ONLY
void devSetup() {};
#endif

/**
 * @brief Initializes the system and prepares all necessary components for operation.
 * 
 * This function performs the following steps:
 * 1. Initializes the LittleFS storage system.
 * 2. Sets up logging and logs the total number of tasks.
 * 3. Prepares the SD card storage and reads core dump data.
 * 4. Lists the contents of the "/logging" folder in LittleFS.
 * 5. Loads the station configuration from "config.txt" and a JSON configuration file.
 * 6. Initializes various timing counters for environment updates, weight resets, 
 *    unsent file checks, station name updates, mode checks, and sanity checks.
 * 7. Connects to WiFi or starts a configuration access point if router details are unavailable.
 * 8. Checks available memory and initializes the camera, prioritizing PSRAM if available.
 * 9. Executes developer-specific setup if the `DEV_ONLY` macro is defined.
 * 10. Starts the web server and other services, including tasks for uploading, peripherals, 
 *     microphone, and recording.
 * 11. Logs the camera model and frequency.
 * 
 * If any startup failures occur, they are logged as errors.
 */
void setup()
{  

  startLittleFSStorage();
  
  
  logSetup();

  LOG_DBG("setup ======== Total tasks: %u ====", uxTaskGetNumberOfTasks() - 1);
  //void startIdleMon(void);
  //startIdleMon();
  // prep SD card storage
  LOG_DBG("prep SD card storage");
  startStorage();

  oBirdFiles.print_partition_info();
  oBirdFiles.readCoreDump();

  listFolderLittleFS("/logging");

  if (strlen(startupFailure))
    LOG_ERR("start Storage in .ino: %s", startupFailure);

  LOG_DBG("load config.txt station configuration");
  loadConfig();
  // Load saved user configuration
  LOG_DBG("load JSON station configuration");
  oBirdiary.readJsonConfigFile();

  environmentTimeDeltaCount = oBirdiary.environmentTimeDeltaInMinutes * 60 ;  
  weightResetCount = oBirdiary.weightResetInMinutes; // * 60;
  checkForNotSentFilesCount = oBirdiary.checkForNotSentFilesInMinutes * 60;
  stationNameTimeDeltaCount = 30;
  stationModeCheckTimeDeltaCount = 10*60;       // set station to normal after 5 minutes of inactivity
  stationSanityCheckTimeDeltaCount = 1 * 60;  // check station sanity every 15 minutes
  

  // connect wifi or start config AP if router details not available
  LOG_DBG("Start Wifi");
  startWifi();

  checkMemory("Setup");
  // initialise camera
  if (psramFound())
  {
    LOG_INF("initialise camera for PSRAM");
    prepCam();
  }
  else {
    LOG_INF("initialise camera for DRAM");

    prepCam();
   // snprintf(startupFailure, SF_LEN, "Startup Failure: Need PSRAM to be enabled");
  }
 

#ifdef DEV_ONLY
  devSetup();
#endif

  startWebServer();

  if (strlen(startupFailure))
    LOG_ERR("%s", startupFailure);
  else
  {
    // start rest of services
    startSustainTasks();
    // prepSMTP();
    prepUpload();
    prepPeripherals();
    prepMic();
    // prepTelemetry();
    // prepTelegram();
    prepRecording();
    LOG_DBG("WB Camera model %s ready @ %uMHz", camModel, xclkMhz);
    
  }

  checkMemory();
}



void checkStationMode()
{
  if (stationModeCheckTimeDeltaCount-- == 0)
  {
    oBirdiary.sendStateTransition(StationTransitions::USER_REQ_NORMAL_MODE ); 
    stationModeCheckTimeDeltaCount = 10*60;
  }
}

void checkStationName()
{
  if(oBirdiary.isBoxIDNotBlankOrComment())
  {
    if(oBirdCom.stationName == "")  {
      stationModeCheckTimeDeltaCount = 10*60;
      if (stationNameTimeDeltaCount-- == 0)
      {
        stationNameTimeDeltaCount = 1 * 60;
        //LOG_DBG("try readStationNameFromServer()");
        oBirdCom.readStationNameFromServer();
      }
    }
  }
}

void checkEnvironment()
{
  if (environmentTimeDeltaCount-- == 0)
  {
    environmentTimeDeltaCount = oBirdiary.environmentTimeDeltaInMinutes * 60;  
    LOG_DBG("Read and send Environment to Server");
    oBirdiary.sendStateTransition(StationTransitions::TIMER_READ_ENVIRONMENT);
  }
}

void checkWeightReset()
{
  if (weightResetCount-- == 0)
  {
    weightResetCount = oBirdiary.weightResetInMinutes * 60;
    LOG_DBG("Force Scale to tare");
    oBirdiary.sendStateTransition(StationTransitions::SCALE_NEEDS_TARE);
  }
}

void checkNotSentFiles()
{
  if (checkForNotSentFilesCount-- == 0)
  {
    if(oBirdiary.isBoxIDNotBlankOrComment())   // Do not check if there ist no server to send to
    {
    if(oBirdCom.uploadInProgress) {
      checkForNotSentFilesCount = 30;
      LOG_DBG("postponing check for files not sent yet for 30s ");
      } else {
        checkForNotSentFilesCount = oBirdiary.checkForNotSentFilesInMinutes * 60;
        LOG_DBG("check for Not Sent yet ");
        oBirdiary.sendStateTransition(StationTransitions::TIMER_CHECKFOR_FILES_TO_SEND);
      }
    } else  checkForNotSentFilesCount = oBirdiary.checkForNotSentFilesInMinutes * 60;
  }
}

void checkStationSanity()
{
  if (stationSanityCheckTimeDeltaCount-- == 0)
  {
    // Check WiFi and Errors and reboot if neccessary 
    stationSanityCheckTimeDeltaCount = 1*60;
    // Reset bird statistics if date changes

    
    oBirdiary.resetInitBirdStat();
    LOG_DBG("========= Bird Statistics begin ============");
    LOG_DBG("Bird Statistics for : %s", oBirdiary.TodaysBirdStat.todaysDate);
    LOG_DBG("Bird Count Total: %d", oBirdiary.TodaysBirdStat.birdCountTotal);
    LOG_DBG("Bird Count Detection Error: %d", oBirdiary.TodaysBirdStat.birdCountDetectionError);
    LOG_DBG("Bird Count Sent: %d", oBirdiary.TodaysBirdStat.birdCountSent);
    LOG_DBG("Bird Count Not Recorded Sent Error: %d", oBirdiary.TodaysBirdStat.birdCountNotRecordedSentError);
    LOG_DBG("Bird Count Not Recorded Over Night: %d", oBirdiary.TodaysBirdStat.birdCountNotRecordedOverNight);
    LOG_DBG("Bird Count Not Recorded Stay Too Close To Previous: %d", oBirdiary.TodaysBirdStat.birdCountNotRecordedStayTooCloseToPrevious);
    LOG_DBG("Bird Count Not Sent Stay Too Short: %d", oBirdiary.TodaysBirdStat.birdCountNotSentStayTooShort);
    LOG_DBG("Bird Count Not Recorded Under Weight: %d", oBirdiary.TodaysBirdStat.birdCountNotRecordedUnderWeight);
    LOG_DBG("Bird Count Not Recorded Too Heavy: %d", oBirdiary.TodaysBirdStat.birdCountNotRecordedTooHeavy);
    LOG_DBG("Bird Mean Weight: %0.1fg", oBirdiary.TodaysBirdStat.birdMeanWeight);
    LOG_DBG("Bird Mean Stay Time: %0.1fs", oBirdiary.TodaysBirdStat.birdMeanStayTime);
    LOG_DBG("========= Bird Statistics end   ============");
  }
}

void checkBirdPhaseout()
{
  if (--checkBirdPhaseoutDeltaCount == 0)
  {
    oBirdiary.sendStateTransition(StationTransitions::TIMER_BIRDPHASEOUT_STOPPED);    
  }
}



// This function will be called every second from the main state handler.

void checkTimebasedActions()
{ 
  checkBirdPhaseout(); 
  checkStationMode();
  checkStationName();
  checkEnvironment();
  checkWeightReset();
  checkNotSentFiles();
  checkStationSanity();
  
}

//
// ====Main state handling.  States & Transition are defined in brirdiary.h ======
// The debug state and transition strings below must correspond to the definitions in birdiary.h
// This strings and there usage should be removed in production code

/**
 * @brief Main state machine function for the DuisBird system.
 * 
 * This function implements the core state machine logic for the DuisBird system. It handles
 * various states and transitions based on events and conditions. The state machine is responsible
 * for managing the system's behavior, including initialization, settings, maintenance, idle mode,
 * recording, and other operational states.
 * 
 * @param args Pointer to arguments passed to the function (not used in this implementation).
 * 
 * States:
 * - INIT: Initial state where the system checks for scale calibration and transitions to the appropriate mode.
 * - SETTINGS: State for configuring the system, including calibration and user settings.
 * - IDLE: Default state where the system waits for bird detection or other events.
 * - RECORDING_VIDEO_AUDIO: State where the system records video and audio when a bird is detected.
 * - BIRDPHASEOUT: State for handling the phase-out process when a bird leaves.
 * - WAITING_FOR_BIRD_GONE: State for waiting until the bird is completely gone.
 * - STORAGE_FINISH_UP: State for finalizing and storing recordings.
 * - READING_ENVIRONMENT: State for collecting environmental data.
 * - MAINTENANCE: State for performing maintenance tasks and testing.
 * 
 * Transitions:
 * - The state machine transitions between states based on events such as user requests, scale events,
 *   timers, and other system conditions. Each state has its own set of transitions and actions.
 * 
 * Key Features:
 * - Handles user requests for different modes (e.g., settings, test, normal).
 * - Manages scale calibration, tare, and error handling.
 * - Records video and audio when a bird is detected, with conditions for minimum time between recordings.
 * - Collects environmental data and checks for files to send.
 * - Logs state transitions and unhandled transitions for debugging purposes.
 * 
 * Note:
 * - The function runs in an infinite loop and processes events from a queue.
 * - The state machine uses FreeRTOS queues for event handling and timers for periodic actions.
 */
void mainStates(void *args)
{
#define TIMERBASE 1000
  bool firstRun = true; // Used to check for the scale to be really initialized and calibrated.
  StationStates currentState = INIT;
  
  StationStates nextState = INIT;
  StationTransitions queuedStationTransitions;
  const char *stateStrings[] = {"INIT", "SETTINGS", "MAINTENANCE",
                          "IDLE", "RECORDING_VIDEO_AUDIO", "BIRDPHASEOUT","STORAGE_FINISH_UP", "READING_ENVIRONMENT", "FILE_CHECKING", "SENDING_RECORDINGS", "WAITING_FOR_BIRD_GONE", "STREAMING", "ERROR"};
  const char *transStrings[] = {
      "NO_TRANSITION",
      "USER_REQ_SETTINGS_MODE", " USER_REQ_TEST_MODE", " USER_REQ_NORMAL_MODE",
      "SCALE_BIRD_POSSIBLY_DETECTED", " SCALE_BIRD_DETECTED ", " SCALE_BIRD_DETECTION_ERROR", " SCALE_BIRD_AWAY ",
      "SCALE_ERROR", "  SCALE_NEEDS_CALIBRATION", " SCALE_NEEDS_TARE ", " USER_REQ_CALIBRATING ", " USER_REQ_SCALE_SET_ZERO", "  USER_REQ_SCALE_SET_WEIGHT", "  SCALE_CALIBRATING_DONE ", " SCALE_CALIBRATING_ERROR",
      "ENVREADING_DONE", "ENVREADING_FAILED",
      "RECORDER_STARTED", "RECORDER_STOPPED", " RECORDER_EXCEED_FRAME_COUNT", " RECORDER_MIN_SECONDS",
      "BIRDPHASEOUT_STARTED", "BIRDPHASEOUT_STOPPED",
      "WEBSERVER_STREAMING_START", " WEBSERVER_STREAMING_END", " WEBSERVER_OTA_NEWCONFIG", " WEBSERVER_OTA_UPDATE  ",
      "TIMER_READ_ENVIRONMENT", " TIMER_CHECKFOR_FILES_TO_SEND",
      "FILECHECKER_DATA_TO_SEND",
      "WEBCLIENT_SENDING_BEGIN", " WEBCLIENT_SENDING_DONE",
      "WIFI_CONNECTION_REESTABLISHED"};

  strncpy(oBirdiary.lastStateText, stateStrings[currentState], sizeof(oBirdiary.lastStateText));      
  // We start the state engine with scaling needs tare. Maybe the first one ever.
  oBirdiary.sendStateTransition(StationTransitions::SCALE_NEEDS_TARE);
  while (1)
  {

    if (nextState != currentState)
    {
      LOG_DBG("Main State changing from: %s(%d) to : %s(%d)", stateStrings[currentState], currentState, stateStrings[nextState], nextState);
      currentState = nextState;
      strncpy(oBirdiary.lastStateText, stateStrings[currentState], sizeof(oBirdiary.lastStateText));
    }
    queuedStationTransitions = StationTransitions::NO_TRANSITION;
    if (xQueueReceive(xMainStatesQueueHandle, &(queuedStationTransitions), (TickType_t)TIMERBASE) == pdPASS)
    {

      LOG_DBG("Main State: %s(%d) new Transition: %s", stateStrings[currentState], currentState, transStrings[queuedStationTransitions]);
    }
    else
    {
      checkTimebasedActions();
      continue;
    }
    switch (currentState)
    {

    case INIT:
      // if the station scale is already calibrated, there is nothing to do. So we send ourself a "calibrating done" to come into IDLE staTE

      switch (queuedStationTransitions)
      {

        case USER_REQ_SETTINGS_MODE:
        oBirdiary.stationMode = StationMode::STATION_SETUP;
        nextState = SETTINGS;
        break;

      case USER_REQ_TEST_MODE:
        oBirdiary.stopMovement(); // set stop time  for birdiary
        oBirdiary.stationMode = StationMode::STATION_TEST;
        nextState = MAINTENANCE;
        break;


      case USER_REQ_CALIBRATING:
        oBirdiary.stopMovement(); // stop any recording
        nextState = SETTINGS;
        break;

      case SCALE_NEEDS_TARE:
        // In the case of a not  working scale, we put the system in setup mode.

        if (!oBirdiary.tare())
        {
          oBirdiary.stationMode = StationMode::STATION_SETUP;
        }
        else {
           oBirdiary.stationMode = StationMode::STATION_NORMAL;
        }
        
        if (oBirdiary.isCalibrated())
        {
          oBirdiary.sendStateTransition(StationTransitions::SCALE_CALIBRATING_DONE);
        }
        else
           oBirdiary.stationMode = StationMode::STATION_SETUP;

        break;

      case SCALE_CALIBRATING_DONE:
        if (oBirdiary.stationMode == StationMode::STATION_NORMAL)
          nextState = IDLE;
        if (oBirdiary.stationMode == StationMode::STATION_TEST)
          nextState = MAINTENANCE;
        break;

      default:
        LOG_DBG("INIT: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
      }
      break;

    case SETTINGS:

      switch (queuedStationTransitions)
      {

      case USER_REQ_NORMAL_MODE:
        oBirdiary.stationMode = StationMode::STATION_NORMAL;
        nextState = IDLE;
        break;

     case USER_REQ_TEST_MODE:
        oBirdiary.stationMode = StationMode::STATION_TEST;
        stationModeCheckTimeDeltaCount = 10*60;
        nextState = MAINTENANCE;
        break;     

     case USER_REQ_CALIBRATING: 
        oBirdiary.scaleStartUserCalibrating();
        break;

      case SCALE_CALIBRATING_DONE:
        oBirdiary.scaleEndUserCalibrating();
        //oBirdiary.stationMode = StationMode::STATION_NORMAL;
        //nextState = IDLE;
        break;

      case USER_REQ_SCALE_SET_ZERO:
        oBirdiary.scaleSetNewZeroValue();
        break;

      case USER_REQ_SCALE_SET_WEIGHT:
        oBirdiary.scaleSetNewCalibrationWeight(oBirdScale.calibration_weight);
        break;

      default:
        LOG_DBG("SETTINGS: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
      }
      break;
//------------------------------------------------------------------------------------------------
    case IDLE:

      switch (queuedStationTransitions)
      {
      case SCALE_BIRD_DETECTED:
      oBirdiary.TodaysBirdStat.birdCountTotal++;

      if(!nightTime) {

        struct timeval  currentTimeRaw;
        gettimeofday(&currentTimeRaw,NULL);
        int secondsBetweenBirds = currentTimeRaw.tv_sec -  oBirdiary.movementRecordedTimeRaw.tv_sec;
        LOG_DBG("IDLE   secondsBetweenBirds = %d ", secondsBetweenBirds);
         
        if (secondsBetweenBirds > oBirdiary.minimumTimeBetweenBirds  ) {
        // start  the recorder and init start time for birdiary
        // the scale will take care of the bird's real weight and leaving event.  
          oBirdiary.startMovement();              
          
          if(environmentTimeDeltaCount < 10) environmentTimeDeltaCount = 10;  // Postpone the next reading of ENV Data for 10 seconds, 
        }
        else {
          // We have a bird, but it is not long enough since the last one.
             oBirdiary.TodaysBirdStat.birdCountNotRecordedStayTooCloseToPrevious++;
             LOG_WRN("IDLE does not Record because last bird was %ds before. Minimum is %d", secondsBetweenBirds,  oBirdiary.minimumTimeBetweenBirds);
        }

      }
      else
      {
        oBirdiary.TodaysBirdStat.birdCountNotRecordedOverNight++;
        LOG_WRN("IDLE does not Record because of night time detection, lightlevel = %d%%", lightLevel);
      }
      break;

      case SCALE_BIRD_DETECTION_ERROR:
        oBirdiary.TodaysBirdStat.birdCountDetectionError++;
        oBirdiary.stopMovement(); // stop any recording
        nextState = IDLE;
        break;


      case RECORDER_STARTED: // This is set when the avi opens
       
        nextState = RECORDING_VIDEO_AUDIO;
        break;

      case TIMER_READ_ENVIRONMENT:
        if(oBirdiary.startCollectEnvironment() ) { // start collecting environmment data
          oBirdiary.sendStateTransition(StationTransitions::FILECHECKER_DATA_TO_SEND);  // schedule the filechecker          
        }
        break;

      case USER_REQ_SETTINGS_MODE:
    
        oBirdiary.stationMode = StationMode::STATION_SETUP;
        nextState = SETTINGS;
        break;
        
        case USER_REQ_NORMAL_MODE:
        oBirdiary.stationMode = StationMode::STATION_NORMAL;
        break;


      case USER_REQ_TEST_MODE:
        oBirdiary.stopMovement(); // set stop time  for birdiary
        oBirdiary.stationMode = StationMode::STATION_TEST;
        nextState = MAINTENANCE;
        break;

      case TIMER_CHECKFOR_FILES_TO_SEND:
        // start check for files         
        oBirdFiles.checkForFilesToBeSent();  
        break;

      case FILECHECKER_DATA_TO_SEND:      // This is send by the filechecker task if something was send and after recording
        // again check for files         
        oBirdFiles.checkForFilesToBeSent();  
        break;


      default:
        LOG_DBG("IDLE: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
      }
      break;

    case RECORDING_VIDEO_AUDIO:

      switch (queuedStationTransitions)
      {

      case SCALE_BIRD_AWAY:
        /*
        The following statement maintains a running average of the birds real weight. It avoids recalculating the mean value from all previous weights, 
        which would require storing and iterating over all past data.
        The formula ensures that the mean is updated proportionally based on the new weight and the total number of birds.
        */
        if (  oBirdiary.TodaysBirdStat.birdCountTotal > 0) {
            oBirdiary.TodaysBirdStat.birdMeanWeight += 
                ( oBirdiary.getBirdRealWeight() - oBirdiary.TodaysBirdStat.birdMeanWeight ) / oBirdiary.TodaysBirdStat.birdCountTotal;
        }        
        checkBirdPhaseoutDeltaCount = 2; // 2 seconds to phase out the bird
        nextState = BIRDPHASEOUT;
        break;

     
      case RECORDER_EXCEED_FRAME_COUNT:
        oBirdiary.stopMovement();  // Take the time of stop. Movement is already stopped in frame processing
        nextState = WAITING_FOR_BIRD_GONE;
        break;

      case RECORDER_STOPPED: 
         oBirdiary.stopMovement(); // stop any recording
         nextState = STORAGE_FINISH_UP;
        break;

      case RECORDER_MIN_SECONDS:
        oBirdiary.TodaysBirdStat.birdCountNotSentStayTooShort++;
        oBirdiary.stopMovement(); // stop any recording
        nextState = IDLE;
        break;

      case USER_REQ_SETTINGS_MODE:

        oBirdiary.stationMode = StationMode::STATION_SETUP;
        oBirdiary.stopMovement(); // stop any recording 
        nextState = SETTINGS;
        break;

        break;

      case USER_REQ_TEST_MODE:

        oBirdiary.stationMode = StationMode::STATION_TEST; 
        oBirdiary.stopMovement(); // stop any recording         
        nextState = MAINTENANCE;
        break;

      default:
        LOG_DBG("RECORDING_VIDEO_AUDIO: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
      }
      break;


    case StationStates::BIRDPHASEOUT:

      switch (queuedStationTransitions)
      {

      case TIMER_BIRDPHASEOUT_STOPPED:
        oBirdiary.stopMovement(); // stop any recording
        nextState = STORAGE_FINISH_UP;
        break;


      case RECORDER_EXCEED_FRAME_COUNT:
        oBirdiary.stopMovement();  // Take the time of stop. Movement is already stoppd in frame processing
        nextState = WAITING_FOR_BIRD_GONE;
        break;

      case RECORDER_STOPPED: 
         oBirdiary.stopMovement(); // stop any recording
         nextState = STORAGE_FINISH_UP;
        break;

      case RECORDER_MIN_SECONDS:
        oBirdiary.TodaysBirdStat.birdCountNotSentStayTooShort++;
        oBirdiary.stopMovement(); // stop any recording
        nextState = IDLE;
        break;




      default:
        LOG_DBG("BIRDPHASEOUT: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
        
      }
      break;


    case WAITING_FOR_BIRD_GONE:

      switch (queuedStationTransitions)
      {


     case USER_REQ_SETTINGS_MODE:

        oBirdiary.stationMode = StationMode::STATION_SETUP;
        oBirdiary.stopMovement(); // stop any recording 
        break;

      case USER_REQ_TEST_MODE:

        oBirdiary.stationMode = StationMode::STATION_TEST; 
        oBirdiary.stopMovement(); // stop any recording         
        nextState = MAINTENANCE;
        break;

      case SCALE_BIRD_AWAY:
         
         oBirdiary.startCollectEnvironmentForMovement();       
        nextState = READING_ENVIRONMENT;
        break;
      default:
        LOG_DBG("WAITING_FOR_BIRD_GONE: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
      }
      break;


    case STORAGE_FINISH_UP:

      switch (queuedStationTransitions)
      {

      case RECORDER_STOPPED:
        oBirdiary.startCollectEnvironmentForMovement();       
        nextState = READING_ENVIRONMENT;
        break;

      case RECORDER_MIN_SECONDS:
        // todo Possibly delete last recordings. We need to check out the existence of those.
        oBirdiary.TodaysBirdStat.birdCountNotSentStayTooShort++;
        nextState = IDLE;
        break;


     case USER_REQ_SETTINGS_MODE:

        oBirdiary.stationMode = StationMode::STATION_SETUP;
        oBirdiary.stopMovement(); // stop any recording 
        break;

      case USER_REQ_TEST_MODE:

        oBirdiary.stationMode = StationMode::STATION_TEST; 
        oBirdiary.stopMovement(); // stop any recording         
        nextState = MAINTENANCE;
        break;

      default:
        LOG_DBG("STORAGE_FINISH_UP: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
      }
      break;

    case READING_ENVIRONMENT:

      switch (queuedStationTransitions)
      {
      case ENVREADING_DONE:

       // Keep the this moment for calculation of the minimum time beetween birds to be accepted for recording 
        gettimeofday(&oBirdiary.movementRecordedTimeRaw,NULL);

              
        // Start check for files and sending
        LOG_DBG("in READING_ENVIRONMENT State Processing new Transition = %d, send file to server", queuedStationTransitions);
      
        // start check for files         
        oBirdiary.sendStateTransition(StationTransitions::FILECHECKER_DATA_TO_SEND);
        nextState = IDLE;
        break;
        
      case ENVREADING_FAILED:
          // TODO remove last files set. 
          nextState = IDLE;
      break;


      default:
        LOG_DBG("READING_ENVIRONMENT: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
      }

      break;

    case MAINTENANCE:

      switch (queuedStationTransitions)
      {
      case USER_REQ_NORMAL_MODE:
        LOG_DBG("entring USER_REQ_NORMAL_MODE in MAINTENANCE");
        oBirdiary.stationMode = StationMode::STATION_NORMAL;
        nextState = IDLE;
        break;

      case USER_REQ_SETTINGS_MODE:
        LOG_DBG("entring USER_REQ_SETTINGS_MODE in MAINTENANCE");
        oBirdiary.stationMode = StationMode::STATION_SETUP;
        stationModeCheckTimeDeltaCount = 10*60;
        nextState = SETTINGS;
        break;

      case SCALE_NEEDS_TARE:
        oBirdiary.tare();
        break;

      default:
        LOG_DBG("MAINTENANCE: Unhandled Transition: %s ", transStrings[queuedStationTransitions]);
        break;
      }
      break;
    }
  }
}



bool firstLoop = true;
bool sensorStatus = false;

/**
 * @brief Main loop function for the Arduino program.
 * 
 * This function is executed repeatedly after the `setup()` function has completed.
 * It performs the following tasks:
 * 
 * - Introduces a delay of 5000 milliseconds at the start of each loop iteration.
 * - On the first loop iteration:
 *   - Initializes the sensor system using `oBirdiary.begin()`.
 *   - Creates a FreeRTOS task `mainStates` with a specified stack size and priority.
 *   - Deletes the current task (`loop` task) to free up 8kB of RAM, as it is no longer needed.
 * - Checks the status of the sensors:
 *   - If sensors are available, logs sensor data such as weight, temperature, humidity, and pressure (currently commented out).
 *   - If sensors are unavailable, logs debug messages indicating which sensors are not available (currently commented out).
 * 
 * Note:
 * - The function contains commented-out code for logging, memory checks, and light sleep functionality.
 * - The `firstLoop` variable ensures that initialization tasks are performed only once.
 * - The `sensorStatus` variable determines whether sensor data is processed or error messages are logged.
 */
void loop()
{
  // confirm not blocked in setup

  delay(2000);
  if (firstLoop)
  {
    firstLoop = false;
    sensorStatus = oBirdiary.begin();
    LOG_DBG("MAIN: create task for mainstates\n");
    xTaskCreate(mainStates, "MainStates", MAINSTATES_STACK_SIZE, 0, 1, &mainStatesHandle);

    vTaskDelete(NULL);  // Save 8k RAM  because there is nothing to do anymore.  
  }
  //LOG_INF("\n");
  //LOG_INF("Stack of MainStates defined: %d, free=%d",MAINSTATES_STACK_SIZE, checkStackUse(mainStatesHandle,0));
  //currentStackUsage();
  //LOG_DBG("going to light sleep for %dms", TIME_TO_SLEEP);
  //esp_light_sleep_start();
  //LOG_DBG("back from sleep");
  // Spped up new station name reading
   //if(oBirdCom.stationName == "") stationNameTimeDeltaCount = 1    ;

  if (sensorStatus)
  {
    //LOG_DBG("From Sensors scale = %f , temperature = %0.1f°C ,  humidity = %0.1f rH , pressure = %0.1f hPa", 
    //oBirdiary.getWeight(), oBirdEnvironment.getTemperatur(), oBirdEnvironment.getrelHumidity(), oBirdEnvironment.getairPressure());
  }
  else
  {
    // if(!oBirdiary.isScaleAvailable())  LOG_DBG("Scale Sensor not avaliable");
    // if(!oBirdiary.isEnvAvailable())  LOG_DBG("Temp / Hum / Air Sensors not avaliable");
    //checkMemory();
  }
    
     // float aTemp = readTemperature(true);
     // if (aTemp > -127.0) LOG_DBG( "\"board temperatur with WIFI\":\"%0.1f°C\",", aTemp);
     // else  LOG_DBG( "\"atemp\":\"n/a\",");
  
}


