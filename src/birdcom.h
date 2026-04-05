/**
 * @file birdcom.cpp
 * @brief DEclaration of the BirdCom class with communication-related methods for the Birdiary project.
 * 
 * This file contains the implementation of the BirdCom class, which provides methods for communication
 * between the smart bird feeding house and the Birdiary.org server. The class includes functionalities for:
 * - Checking the validity of the box ID.
 * - Reading the station name from the server.
 * - Sending environment data to the server.
 * - Sending recorded movement data (video, audio, and metadata) to the server.
 * - Extracting HTTP status codes from server responses.

 * 
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once
#include "birdiary.h"



class BirdCom
{

  public:
    BirdCom();
    ~BirdCom();

// Public Instance Variables

 String stationName;
 String url;
 String boxID;


 // String nonAPIP;  use  WiFi.localIP().toString() instead

 bool uploadInProgress;

// public Methods

    bool  begin();
    bool  sendEnvironment(const char *environment);
    bool  sendMovement(const char *name);

    bool   stopSending();
    bool   readStationNameFromServer() ;

// public inquiries  

  bool isBoxIDNotBlankOrComment();
  
  private:
    int statusFromResponse(WiFiClientSecure &client) ;
};

extern BirdCom oBirdCom;
