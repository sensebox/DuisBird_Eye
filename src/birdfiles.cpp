/**
 * @file birdfiles.cpp
 * @brief Implementation of the BirdFiles class with special data and utilities for the birdiary project.
 *
 * This file contains the implementation of the BirdFiles class, which provides
 * file-related methods for managing and processing files in the birdiary project.
 * It includes functionalities for initializing the file system, handling file updates,
 * managing movement and environment files, and interacting with the ESP32 core dump system.
 *
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <unistd.h>

 
#include "globals.h"

#include "appGlobals.h"
#include "birdfiles.h"
#include "birdcom.h"
#include <esp_core_dump.h>

BirdFiles oBirdFiles;

BirdFiles::BirdFiles() {

};

BirdFiles::~BirdFiles()
{
}
void BirdFiles::end()
{
  if (fileCheckTaskHandle)
    vTaskDelete(fileCheckTaskHandle); // Stop the file task
}

/**
 * @brief Initializes the BirdFiles system by checking and updating necessary files on the storage.
 * 
 * This function performs the following steps:
 * 1. Checks if the INDEX_PAGE_PATH file exists on the storage.
 *    - If it exists, reads the first two lines to get the version string.
 *    - If the version string matches WEBVER or contains "Custom", no update is needed.
 *    - Otherwise, it updates the file with the contents of mainPage_html.
 * 2. Checks if the COMMON_JS_PATH file exists on the storage.
 *    - If it exists, reads the first two lines to get the version string.
 *    - If the version string matches WEBVER or contains "Custom", no update is needed.
 *    - Otherwise, it updates the file with the contents of mainScript_js.
 * 3. Checks if the OTA_FILE_PATH file exists on the storage.
 *    - If it does not exist, creates the file with the contents of otaPage_html.
 * 4. Creates a task named "fileCheckTask" to periodically check the files.
 * 
 * @return false Always returns false.
 */
bool BirdFiles::begin()
{

  fs::FS fp = STORAGE;

  File df;

  #if 0
  uint8_t * testbuf = (uint8_t*)ps_malloc(1000000);
  if(testbuf == NULL) {
    LOG_ERR("No memory for testbuf");
  } else {
    df = fp.open("SpeedTest.dat", FILE_WRITE);
      int dmillis = millis();
      df.write(testbuf, 1000000);
      dmillis = millis() - dmillis;
      LOG_INF("SD Card write of %d Bytes  took %d ms",1000000 , dmillis);
    df.close();
    fp.remove("SpeedTest.dat");
    delete(testbuf);
  }
  #endif
  bool need_update = true;

  if (fp.exists(INDEX_PAGE_PATH)) {
    df = fp.open(INDEX_PAGE_PATH, FILE_READ);
    String begingOfPage = df.readStringUntil('\n');
    String VersionString = df.readStringUntil('\n');
    LOG_INF(INDEX_PAGE_PATH" VersionString = %s", VersionString.c_str());
    if(VersionString.indexOf(WEBVER) > 0 ||  VersionString.indexOf("Custom") > 0 ) need_update = false;
    df.close();
  }

  if (need_update)
  {
    LOG_ERR("Creating: %s on SD", INDEX_PAGE_PATH);
    df = fp.open(INDEX_PAGE_PATH, FILE_WRITE);
    df.write((uint8_t *)mainPage_html, strlen(mainPage_html));
    df.close();
  }

  need_update = true;

  if (fp.exists(COMMON_JS_PATH)) {
    df = fp.open(COMMON_JS_PATH, FILE_READ);
    String begingOfPage = df.readStringUntil('\n');
    String VersionString = df.readStringUntil('\n');
    LOG_INF(COMMON_JS_PATH" VersionString = %s", VersionString.c_str());
    if(VersionString.indexOf(WEBVER) > 0 ||  VersionString.indexOf("Custom") > 0 ) need_update = false;
    df.close();

  }
  if (need_update)
  {
    LOG_ERR("Creating: %s on SD", COMMON_JS_PATH);
    df = fp.open(COMMON_JS_PATH, FILE_WRITE);
    df.write((uint8_t *)mainScript_js, strlen(mainScript_js));
    df.close();
  }
  if (!fp.exists(OTA_FILE_PATH))
  {
    LOG_ERR("Creating: %s on SD", OTA_FILE_PATH);
    df = fp.open(OTA_FILE_PATH, FILE_WRITE);
    df.write((uint8_t *)otaPage_html, strlen(otaPage_html));
    df.close();
  }

  LOG_DBG(" xTaskCreate fileCheckTask Task"); // WB+
  xTaskCreate(&fileCheckTask, "fileCheckTask", FILECHECK_STACK_SIZE, NULL, 1, &fileCheckTaskHandle);
  debugMemory("fileCheckTask init");

  return false;
}

/**
 * @brief Writes a JSON string to a file.
 *
 * This function opens a file with the specified name in write mode,
 * writes the provided JSON string to the file, and then closes the file.
 *
 * @param jsonString A pointer to the JSON string to be written to the file.
 * @param jsonFileName A pointer to the name of the file where the JSON string will be written.
 */
void BirdFiles::writeJsonFile(char *jsonString, char *jsonFileName)
{
  LOG_DBG("writeJsonFile (%s)", jsonFileName);
  File jsonFile;
  jsonFile = STORAGE.open(jsonFileName, "w");
  jsonFile.write((uint8_t *)jsonString, strlen(jsonString));
  jsonFile.close();
}


/**
 * @brief Get the name of the latest movement or environment file set.
 *
 * This function searches for the latest file set with either an environment (ENV_EXT) 
 * or movement (AVI_EXT) extension. It first checks the current day's folder for the 
 * newest file. If no such file is found, it iterates through older folders to find 
 * the latest file set. If a folder does not contain any relevant files, it deletes 
 * all files in that folder and removes the folder itself.
 *
 * @return const char* The name of the latest movement or environment file set, or 
 *         nullptr if no such file set is found.
 */
const char *BirdFiles::getLatestMovementOrEnvFilesetName()
{
  static fs::FS fp = STORAGE;
  const char *fo;

  char todaysFolderName[FILE_NAME_LEN];
  folderNameFromDate(todaysFolderName, sizeof(todaysFolderName));

  const char *fi;
  fi = getNewestFile(todaysFolderName, ENV_EXT, staticFolderNameString);
  if (fi)
    return fi;
  fi = getNewestFile(todaysFolderName, AVI_EXT, staticFolderNameString);
  if (fi)
    return fi;

  while (true)
  {
    fo = getNewestOlderFolder("/", staticFolderNameString, todaysFolderName); // Missing test of empty result
                                                                              // LOG_DBG("newest folder = %s ",fo.c_str() );
    if (fo)
    {
      fi = getNewestFile(fo, ENV_EXT, staticFileNameString);
      if (fi)
      {
        LOG_DBG("newest older env file = %s ", fi);
        return fi;
      }
      fi = getNewestFile(fo, AVI_EXT, staticFileNameString);
      if (fi)
      {
        LOG_DBG("newest older avi file = %s ", fi);
        return fi;
      }
      // this folder  has no AVI or Env files, remove  it and continue search. The todays folder will not be erased
      LOG_DBG("remove all files in Dir   = %s ", fo);
      // rem other possibly laying around files first
      File root = fp.open(fo);
      File file = root.openNextFile();
      while (file)
      {
        LOG_DBG("Deleting file:  %s in %s", file.path(), fo);
        fp.remove(file.path());
        file.close();
        file = root.openNextFile();
      }
      root.close();
      // if (strcmp(todaysFolderName, fo.c_str()) != 0) {
      //   LOG_DBG("remove Dir:  %s because it is not the todays one:  %s ", fo.c_str(), todaysFolderName);
      fp.rmdir(fo);
      //}
    }
    else
    {
      // There are no more folders .
      return nullptr;
    }
  } // while
  return nullptr;
};

/**
 * @brief Checks if there are files to be sent and resume the filecheck task to do the work.
 *
 * This function checks if the WiFi is connected and if there is a file check task handle available.
 * If the WiFi is connected and a file check task handle exists, it resumes the file check task if
 * no upload is currently in progress. If the WiFi is not connected, it logs a warning and abandons
 * the file checking process.
 *
 * @return true if the file check task is resumed or already working, false otherwise.
 */

bool BirdFiles::checkForFilesToBeSent()
{

  if ((WiFi.status() == WL_CONNECTED))
  {
    if (fileCheckTaskHandle)
    {
      if (oBirdCom.uploadInProgress == true)
      {
        //LOG_ERR(" file task already working");
      }
      else  vTaskResume(fileCheckTaskHandle);
    }
    else
    {
      LOG_ERR("missing file task for file actions");
      return false;
    }
    return true;
  }
  else
  {
    LOG_WRN("WiFi not connected, abandon file checking");
  }
  return false;
}


TaskHandle_t fileCheckTaskHandle = nullptr;

/**
 * @brief Task to check for the latest movement or environment files and handle their upload and removal.
 *
 * This task is responsible for:
 * - Suspending itself until a recording request is received.
 * - Checking for the latest movement or environment files.
 * - Uploading the files to the server.
 * - Removing the files after successful upload.
 * - Sending state transitions if there are more files to process.
 *
 * The task runs in an infinite loop and suspends itself when no files are available for processing.
 *
 * @param args Pointer to task arguments (not used in this implementation).
 *
 * @note The task interacts with the following components:
 * - `oBirdCom`: Handles communication with the server and tracks upload progress.
 * - `oBirdFiles`: Provides file management utilities such as retrieving, sending, and removing files.
 * - `oBirdiary`: Sends state transitions for further processing.
 *
 * @warning Ensure proper synchronization when accessing shared resources to avoid race conditions.
 */
void fileCheckTask(void *args)
{
  bool filesFound = false;
  const char *latesFilePathForMovementOrEnvFiles;
  while (true)
  {
    // wait for recording request
    
    vTaskSuspend(fileCheckTaskHandle); // suspend myself
    
    oBirdCom.uploadInProgress = true;

    //LOG_INF("free Heap before  getLatestMovementOrEnvFilesetName: %d", ESP.getFreeHeap());
    latesFilePathForMovementOrEnvFiles = oBirdFiles.getLatestMovementOrEnvFilesetName();
    if (latesFilePathForMovementOrEnvFiles)
    {

      if (strstr(latesFilePathForMovementOrEnvFiles, ENV_EXT) != nullptr)
      { // is env file type ?

        if (oBirdFiles.sendEnvironmentFileToServer(latesFilePathForMovementOrEnvFiles))
        {

          oBirdFiles.removeEnvFile(latesFilePathForMovementOrEnvFiles);

          LOG_INF("Removed: %s ", latesFilePathForMovementOrEnvFiles);
          filesFound = true;
        }
      }
      else
      {
        if (strstr(latesFilePathForMovementOrEnvFiles, AVI_EXT) != nullptr)
        { // is avi file type ?
          if (oBirdCom.sendMovement(latesFilePathForMovementOrEnvFiles))
          {
            oBirdFiles.removeMovementFileset(latesFilePathForMovementOrEnvFiles);
            LOG_INF("Removed: %s ", latesFilePathForMovementOrEnvFiles);
            filesFound = true;
          }
        }
        else
        {
          LOG_ERR("unknown file type: %s ", latesFilePathForMovementOrEnvFiles);
        }
      }
    }
    else
    {
      //LOG_INF("No Files found to be send");
    }
    if (filesFound)
    {
      if (oBirdFiles.getLatestMovementOrEnvFilesetName()) {
        oBirdiary.sendStateTransition(StationTransitions::FILECHECKER_DATA_TO_SEND);
      }
    }

    oBirdCom.uploadInProgress = false;
  } // end while forever
  vTaskDelete(NULL); // will never be reached
}

/**
 * @brief Removes a set of movement files (AVI, WAV and JSN) associated with the given path.
 *
 * This function removes the AVI, WAV, and JSON files associated with the 
 * movement file set specified by the latest file path for movement files.
 *
 * @param latesFilePathForMovementFiles The path to the latest movement files.
 * @return true if all files were successfully removed, false otherwise.
 */
bool BirdFiles::removeMovementFileset(const char *latesFilePathForMovementFiles)
{
  bool ret = true;
  static fs::FS fp = STORAGE;
  Birdiary::MovementFileSet mvs;

  oBirdiary.setMovementFileNames(&mvs, latesFilePathForMovementFiles);

  ret &= fp.remove(mvs.currentAviFileName);
  ret &= fp.remove(mvs.currentWavFileName);
  ret &= fp.remove(mvs.currentJsnFileName);
  LOG_DBG("removed fileset %s ret= %u", mvs.currentAviFileName, ret);
  return ret;
}

bool BirdFiles::removeEnvFile(const char *latesFilePathForEnvFile)
{
  bool ret = true;
  static fs::FS fp = STORAGE;
  ret &= fp.remove(latesFilePathForEnvFile);
  LOG_DBG("remove file: %s ret= %u", latesFilePathForEnvFile, ret);
  return ret;
}

bool BirdFiles::sendEnvironmentFileToServer(const char *name)
{
  bool ret = false;
#define JSNSTRINGLEN 1000
  char *jsonString = (char *)ps_malloc(JSNSTRINGLEN);
  if (!jsonString)
  {
    LOG_ERR("cannot allocate ps_ram for json");
    return false;
  }
  LOG_DBG("sendEnvironmentFileToServer:  %s", name);

  static fs::FS fp = STORAGE;
  File f_json = fp.open(name);

  if (f_json)
  {
    if (f_json.size() > JSNSTRINGLEN - 1)
      LOG_ERR("  json size too long ");
    else
    {
      f_json.read((uint8_t *)jsonString, JSNSTRINGLEN - 1);
      jsonString[f_json.size()] = 0;
      f_json.close();
    }
  }
  // LOG_DBG("JSON data = [%s]", jsonString);
  if (oBirdCom.sendEnvironment(jsonString))
  {
    ret = true;
  }

  free(jsonString);
  return ret;
}

bool BirdFiles::purgeOlderFileByDays()
{
  return false;
}

/**
 * @brief Get the newest folder that is older than today's folder.
 *
 * This function searches through the directories in the specified root directory
 * and finds the newest folder that matches the criteria of being 8 characters long,
 * containing "20" in its name, and not being today's folder. The path of the found
 * folder is copied into the provided save buffer.
 *
 * @param rootDir The root directory to search in.
 * @param saveBuffer A buffer to save the path of the found folder.
 * @param todaysFolder The name of today's folder to exclude from the search.
 * @return const char* The path of the newest older folder, or nullptr if no matching folder is found.
 */
const char *BirdFiles::getNewestOlderFolder(const char *rootDir, char *saveBuffer, char *todaysFolder)
{
  const char *ret = nullptr;
  fs::FS fp = STORAGE;

  // list contents of folder
  // LOG_DBG("rootDir = %s",rootDir);
  File root = fp.open(rootDir);
  File file = root.openNextFile();

  while (file)
  {
    if (strlen(file.name()) == 8 && strstr(file.name(), "20") != NULL && strstr(file.path(), todaysFolder) == NULL)
    {
      strcpy(saveBuffer, file.path());
      ret = saveBuffer;
    }
    file.close();
    file = root.openNextFile();
  }
  if (!ret)
  {
    LOG_DBG("Not any matching folders found in %s", rootDir);
  }
  root.close();
  return ret;
}

/**
 * @brief Get the newest file of a specific type from a directory.
 *
 * This function searches through the specified directory for files that match
 * the given file type and returns the path of the newest file found.
 *
 * @param rootDir The directory to search in.
 * @param filetype The file type to search for. If an empty string is provided, all files are considered.
 * @param saveName A buffer to save the path of the newest file found.
 * @return const char* The path of the newest file found, or nullptr if no matching file is found.
 */
const char *BirdFiles::getNewestFile(const char *rootDir, const char *filetype, char *saveName)
{
  const char *ret = nullptr;
  fs::FS fp = STORAGE;
  // list contents of folder

  File root = fp.open(rootDir);
  // LOG_DBG("Opened rootDir = %s",rootDir);
  if (!root)
  {
    LOG_DBG("cannot open folder %s", rootDir);
    return ret; // go out here if there is not any file
  }
  // else LOG_DBG("Valid  rootDir = %s",rootDir);
  delay(10);
  File file = root.openNextFile();

  while (file)
  {
    // LOG_DBG("Found file:  %s in %s", file.path(), rootDir );
    if (strlen(filetype) == 0 || strstr(file.name(), filetype) != NULL)
    {
      strcpy(saveName, file.path()); // save the path of last found file the fit the search criteria
      ret = saveName;
    }
    file.close();
    file = root.openNextFile();
  }
  root.close();
  if (ret == nullptr)
  {
    LOG_DBG("Not any matching files of type %s found in %s", filetype, rootDir);
  }
  return ret;
}

/**
 * @brief Prints information about the partitions.
 * 
 * This function logs the list of partitions by calling the partloop function
 * for both application and data partition types.
 */
void BirdFiles::print_partition_info(){
    LOG_INF("Partition list:");
    partloop(ESP_PARTITION_TYPE_APP);
    partloop(ESP_PARTITION_TYPE_DATA);
}

/**
 * @brief Iterates through all partitions of a given type and logs their details.
 *
 * This function finds all partitions of the specified type and logs their
 * address, size, and label using the LOG_INF macro.
 *
 * @param part_type The type of partition to search for.
 */
void BirdFiles::partloop(esp_partition_type_t part_type) {
  esp_partition_iterator_t iterator = NULL;
  const esp_partition_t *next_partition = NULL;
  iterator = esp_partition_find(part_type, ESP_PARTITION_SUBTYPE_ANY, NULL);
  while (iterator) {
      next_partition = esp_partition_get(iterator);
      if (next_partition != NULL) {
        LOG_INF("partition addr: 0x%06x; size: 0x%06x; label: %s", next_partition->address, next_partition->size, next_partition->label);  
      iterator = esp_partition_next(iterator);
    }
  }
}


/**
 * @brief Reads the core dump from the ESP32 and writes it to a file.
 *
 * This function retrieves the core dump image from the ESP32's core dump partition,
 * writes it to a file on the LittleFS filesystem, and then erases the core dump image
 * from the partition. The core dump data is also printed to the serial console in
 * hexadecimal format.
 *
 * The function performs the following steps:
 * 1. Retrieves the core dump image address and size.
 * 2. Finds the core dump partition.
 * 3. Opens a file on the LittleFS filesystem to write the core dump data.
 * 4. Reads the core dump data in chunks and writes it to the file.
 * 5. Prints the core dump data to the serial console in hexadecimal format.
 * 6. Closes the file.
 * 7. Erases the core dump image from the partition.
 *
 * @note The function assumes that the LittleFS filesystem is already mounted.
 * @note The function uses a buffer size of 256 bytes for reading the core dump data.
 *
 * @warning If the core dump partition is not found or if there is an error reading
 *          the core dump data, the function will print an error message to the serial
 *          console and terminate the operation.
 */
void BirdFiles::readCoreDump() {
    size_t size = 0;
    size_t address = 0;
    char coreDump[640];

    
    if (esp_core_dump_image_get(&address, &size) == ESP_OK) {
        const esp_partition_t* pt = NULL;
        pt = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, "coredump");

        if (pt != NULL) {
          
            File fp = LittleFS.open(COREDUMP_FILE_PATH,"w");
            uint8_t bf[256];
            int16_t toRead;

            LOG_INF("coredump begin\n");
            for (int16_t i = 0; i < (size / 256) + 1; i++) {
                strcpy(coreDump, "");
                toRead = (size - i * 256) > 256 ? 256 : (size - i * 256);

                esp_err_t er = esp_partition_read(pt, i * 256, bf, toRead);
                if (er != ESP_OK) {
                    Serial.printf("FAIL [%x]\n", er);
                    break;
                }

                if(fp) fp.write(bf,toRead);
                #if 0
                for (int16_t j = 0; j < 256; j++) {
                    char str_tmp[3];

                    sprintf(str_tmp, "%02x", bf[j]);
                    strcat(coreDump, str_tmp);
                }

                printf("%s", coreDump);
                #endif
            }
            if(fp) fp.close();
            LOG_INF("\nwrote coredump to littleFS");
        } else {
            Serial.printf("[SYSTEM] - Coredump partition NULL\n");
        }
        LOG_INF("\ncoredump end");    
       
        esp_core_dump_image_erase();
    } else {
        Serial.printf("[SYSTEM] - esp_core_dump_image_get() FAIL\n");
    }
}


