
/**
 * @file birdfiles.h
 * @brief Declaration of the BirdFiles class for handling file-related operations in the Birdiary project.
 * 
 * This header file defines the BirdFiles class, which provides utilities for managing files 
 * and folders specific to the Birdiary project. It includes methods for reading, writing, 
 * and managing files, as well as utilities for purging old files and sending data to a server.
 * 
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 * 
 * @details
 * The BirdFiles class is designed to handle file operations such as:
 * - Writing JSON files.
 * - Retrieving the latest movement or environment file set names.
 * - Checking for files that need to be sent.
 * - Removing specific files or file sets.
 * - Sending environment files to a server.
 * - Purging older files based on age or size.
 * - Stopping file sending operations.
 * - Printing partition information.
 * - Reading core dumps.
 * 
 * The class also provides private helper methods for internal operations, such as finding 
 * the newest folder or file in a directory and iterating over partitions.
 * 
 * @author WB
 * @date 2024
 */

#pragma once
#include "birdiary.h"


class BirdFiles
{

  public:
    
    BirdFiles();
    ~BirdFiles();


    bool  begin();
    void  end();

    void writeJsonFile(char* jsonString, char* jsonFileName) ;

    const char * getLatestMovementOrEnvFilesetName();
    bool checkForFilesToBeSent();
    bool removeMovementFileset(const char *filennameForAVI);
    bool    removeEnvFile(const char * filennameForEnv);
    //char *  getLatestEnvironmentFileName();
    bool    sendEnvironmentFileToServer(const char*  name);

    bool    purgeOlderFileByDays();
    bool    purgeOlderFilesBySize();

    bool    stopSending();
    void    print_partition_info();
    void readCoreDump();

  private:

   char staticFolderNameString[FILE_NAME_LEN];    // used for return char Array by reference from functions
   char staticFileNameString[FILE_NAME_LEN];

   const char *  getNewestOlderFolder(const char* rootDir, char * saveBuffer, char * todaysFolder);
   const char *  getNewestFile(const char* rootDir, const char* filetype, char* saveBuffer) ;
   void partloop(esp_partition_type_t part_type);
};

extern BirdFiles oBirdFiles;
