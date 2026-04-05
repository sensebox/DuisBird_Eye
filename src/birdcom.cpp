/**
 * @file birdcom.cpp
 * @brief Implementation of the BirdCom class with communication-related methods for the Birdiary project.
 * 
 * This file contains the implementation of the BirdCom class, which provides methods for communication
 * between the smart bird feeding house and the Birdiary.org server. The class includes functionalities for:
 * - Checking the validity of the box ID.
 * - Reading the station name from the server.
 * - Sending environment data to the server.
 * - Sending recorded movement data (video, audio, and metadata) to the server.
 * - Extracting HTTP status codes from server responses.
 * 
 * The communication is primarily performed over WiFi using HTTP and HTTPS protocols. The class also
 * includes error handling and logging mechanisms to ensure robust communication.
 * 
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 */


#include "globals.h"
#include "appGlobals.h"
#include "birdcom.h"

BirdCom oBirdCom;

BirdCom::BirdCom() {
};

BirdCom::~BirdCom()
{
}

bool BirdCom::begin()
{
  return false;
};

/**
 * @brief Checks if the boxID is not blank and not a comment.
 *
 * This function verifies that the boxID is neither empty nor starts with a 
 * comment character ('#'). It returns true if both conditions are met, 
 * otherwise it returns false.
 *
 * @return true if boxID is not empty and does not start with '#', false otherwise.
 */
bool BirdCom::isBoxIDNotBlankOrComment()
{
  if (!boxID.isEmpty() && boxID[0] != '#')
    return true;
  else
    return false;
}

/**
 * @brief Reads the station name from the server.
 * 
 * This function checks the WiFi connection status and attempts to connect to the server
 * to retrieve the station name. It sends an HTTP GET request to the server and processes
 * the response to extract the station name.
 * 
 * @return true if the station name was successfully retrieved from the server, false otherwise.
 */
bool BirdCom::readStationNameFromServer()
{

  bool ret = false;
  // Check WiFi connection status

  if (WiFi.status() == WL_CONNECTED)
  {
    // check weather this is not an AP connection
    if (!WiFi.localIP().toString().isEmpty())
    {

      HTTPClient http;
      // HTTP Post application/json
      String connectString = String("https://") + url + String("/api/station/") + boxID;
      LOG_INF("read station name from (%s) ", connectString.c_str());
      http.begin(connectString);
      // http.addHeader("Content-Type", "application/json");
      // http.useHTTP10(true);

      int httpCode = http.GET();

      if (httpCode == HTTP_CODE_OK)
      {

        // get length of document (is -1 when Server sends no Content-Length header)
        int len = http.getSize();

        // create buffer for read
        char buff[256] = {0};

        // get tcp stream
        WiFiClient *stream = http.getStreamPtr();

        // read all data from server
        bool nameSearchDone = false;
        int loops = 0; // giving up after 100.000 milli seconds
        while (http.connected() && (len > 0 || len == -1) && loops++ < 10000)
        {
          // get available data size
          size_t size = stream->available();

          if (size)
          {
            LOG_DBG("Got size from Stream: %d", size);
            // read up to 128 byte

            int c = stream->readBytes(buff, ((size > sizeof(buff) - 1) ? sizeof(buff) - 1 : size));
            buff[c] = 0;
            if (!nameSearchDone)
            {
              nameSearchDone = true;
              String beginstr = String(buff);
              int iname = beginstr.indexOf("name");
              if (iname > 0)
              {
                int endName = beginstr.indexOf(",", iname);
                if (endName > 0)
                {
                  stationName = beginstr.substring(iname + 7, endName - 1);
                  stream->stop();
                  ret = true;
                }
              }
              LOG_INF("stationName = %s", stationName.c_str());
            }

            if (len > 0)
            {
              len -= c;
            }
          }
          delay(10);
        }
        if (loops >= 10000)
        {
          LOG_ERR("gave up due to timeout");
          stationName = "Stationsname unbekannt,timeout bei Serverabfrage";
        }
      }
      else {
        stationName = String("Stationsname unbekannt, Server Fehler: " + http.errorToString(httpCode)) ;
        LOG_ERR(" Request failed, error: %s", http.errorToString(httpCode).c_str());
      }

      http.end();
      return (httpCode == HTTP_CODE_OK);
    }
    else {
      stationName = "Stationsname unbekannt, fehlende Internetverbindung";
      LOG_DBG("no local ip");
    }
  }
  else {
    stationName = "Stationsname  unbekannt, Server nicht erreichbar";
    LOG_DBG("no connection");
  }

  return ret;
}

// Environment Endpoint
const String ENVIRONMENT_ENDPOINT = Server_Environment_Endpoint;

// Method to send an environment to the Server

/**
 * @brief Sends environment data to a specified endpoint.
 *
 * This function sends the provided environment data as a JSON payload to a predefined
 * endpoint using an HTTP POST request. It checks if the WiFi is connected before attempting
 * to send the data. If the data is successfully sent (HTTP response code 200), the function
 * returns true. Otherwise, it returns false.
 *
 * @param environment A JSON-formatted string containing the environment data to be sent.
 * @return true if the data was successfully sent, false otherwise.
 */
bool BirdCom::sendEnvironment(const char *environment)
{
  bool ret = false;
  // LOG_INF("sendEnvironment (%s)",environment);
  // Check WiFi connection status
  if (WiFi.status() == WL_CONNECTED)
  {

    // HTTP Post application/json
    String connectString = String("https://") + url + ENVIRONMENT_ENDPOINT + boxID;
    HTTPClient http;
    http.begin(connectString);
    http.addHeader("Content-Type", "application/json");

    int httpResponseCode = http.POST(environment);

    if (httpResponseCode == 200)
    {
      LOG_INF("ENV was send to: %s (HTTP Response Code (%d:)", connectString.c_str(), httpResponseCode);  
      ret = true;
    }
    else
    {
      LOG_INF("ENV data was NOT sent to : %s (HTTP Response Code (%d:)", connectString.c_str(), httpResponseCode);
    }
    // LOG_INF("%s",environment);
    http.end();
  }
  else
  {
    LOG_ERR("WiFi Disconnected");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    // setup();
  }
  return ret;
}

/*
Some further hints and explanations concerning the HTTP POST multipart/form-data function can be found in a forum discussion (https://forum.arduino.cc/t/sending-video-avi-and-audio-wav-files-with-arduino-script-from-esp32s3-via-http-post-multipart-form-data-to-server/1234706/8)
Thanks for your support J-M-L (https://forum.arduino.cc/u/J-M-L), kenb4 (https://forum.arduino.cc/u/kenb4)
*/
/**
 * @brief Sends beforehand recorded movement data to a server.
 * 
 * This function sends movement data, including video, audio, and JSON metadata, to a server using a secure WiFi connection.
 * 
 * @param name The name of the movement data set to be sent.
 * @return true if the movement data was successfully sent, false otherwise.
 * 
 * The function performs the following steps:
 * 1. Allocates memory for JSON and file buffers.
 * 2. Opens the video, audio, and JSON files associated with the movement data.
 * 3. Reads the JSON file into a buffer.
 * 4. Checks if the WiFi is connected.
 * 5. Establishes a secure connection to the server.
 * 6. Sends the movement data as a multipart/form-data POST request.
 * 7. Publishes the JSON data to an MQTT topic if the transfer is successful and MQTT is active.
 * 8. Frees allocated memory and closes files.
 * 
 * Error handling:
 * - Logs errors if memory allocation fails.
 * - Logs errors if files cannot be opened or if their sizes are invalid.
 * - Logs errors if the WiFi connection is not available or if the server connection fails.
 * - Returns true to allow the caller to delete the files if there is a problem with the files.
 */
bool BirdCom::sendMovement(const char *name)
{

  bool ret = true;
  static fs::FS fp = STORAGE;

  long videoLength = 0;
  long audioLength = 0;
  long jsonLength = 0;

#define JSNSTRINGLEN 1000
  uint8_t *jsonBuffer = (uint8_t *)ps_malloc(JSNSTRINGLEN);
  if (!jsonBuffer)
  {
    LOG_ERR("cannot allocate ps_ram for json");
    ret = false;
  }

#define FILEBUFFERLEN 8192
  uint8_t *fileBuffer = (uint8_t *)ps_malloc(FILEBUFFERLEN);
  if (!fileBuffer)
  {
    LOG_ERR("cannot allocate ps_ram for filebuffer");
    ret = false;
  }

  Birdiary::MovementFileSet mvs;

  if (ret) // OK so far with allocating memory?
  {
    ret = false; // assume something will fail
    oBirdiary.setMovementFileNames(&mvs, name);

    LOG_INF("aviFileNanme = %s", mvs.currentAviFileName);
    File videoFile = fp.open(mvs.currentAviFileName);
    if (videoFile)
      videoLength = videoFile.size();

    File audioFile = fp.open(mvs.currentWavFileName);
    if (audioFile)
      audioLength = audioFile.size();

    File jsnFile = fp.open(mvs.currentJsnFileName);
    if (jsnFile)
    {
      jsonLength = jsnFile.size();
      if (jsonLength > JSNSTRINGLEN - 1)
      {
        LOG_ERR("  json size too long ", jsonLength);
        jsonLength = 0;
      }
      else
      {
        jsnFile.read(jsonBuffer, JSNSTRINGLEN - 1);
        jsnFile.close();
        jsonBuffer[jsonLength] = 0;
      }
    }

    if (videoLength != 0 && audioLength != 0 && jsonLength != 0)
    {

      if (WiFi.status() == WL_CONNECTED)
      {

        WiFiClientSecure wiFiClientSecure;

        wiFiClientSecure.setInsecure();

        if (wiFiClientSecure.connect(url.c_str(), Server_Port))
        {

          
          LOG_DBG("Sending %s Movement with station id = %s !", name, boxID.c_str());

          wiFiClientSecure.println("POST " + String(Server_Movement_Endpoint) + boxID + " HTTP/1.1");

          wiFiClientSecure.print("Host: ");
          wiFiClientSecure.println(url);

          String boundary = "..--..--BirdBoundary" + String(random(0xEFFFFF) + 0x100000, HEX);
          wiFiClientSecure.println("Content-Type: multipart/form-data; boundary=" + boundary);
          wiFiClientSecure.println("Transfer-Encoding: chunked");
          wiFiClientSecure.println(); // end of request headers (will be more headers for each part)

          auto stringPart = [&](const String &name, const String &value)
          {
            // RFC 1342 §7.2.1 says CRLF before two hyphens is considered part of boundary
            String part = "\r\n--" + boundary + "\r\n";
            part += "Content-Disposition: form-data; name=\"";
            part += name;
            part += "\"\r\n\r\n"; // CRLF to end header, and CRLF before content
            part += value;

            // Serial.printf("part %s len %d\n%s\n", name, part.length(), part.c_str());
            wiFiClientSecure.println(part.length(), HEX);
            wiFiClientSecure.println(part);
          };

          auto filePart = [&](const String &name, File &file, const String &filename, const String &type)
          {
            String part = "\r\n--" + boundary + "\r\n";
            part += "Content-Disposition: form-data; name=\"";
            part += name;
            part += "\"; filename=\"";
            part += filename;
            part += "\"\r\nContent-Type: ";
            part += type;
            part += "\r\n\r\n"; // CRLF to end header, and CRLF before content

            wiFiClientSecure.println(part.length(), HEX);
            wiFiClientSecure.println(part);

            for (size_t r = file.read(fileBuffer, FILEBUFFERLEN); r > 0;)
            {
              wiFiClientSecure.println(r, HEX);
              wiFiClientSecure.write(fileBuffer, r);
              wiFiClientSecure.println();
              // Serial.printf("(Wrote %d of %s, now position %d)\n", r, file.name(), file.position());
              r = file.read(fileBuffer, FILEBUFFERLEN);
            }
          };

          auto endPart = [&]()
          {
            String part = "\r\n--" + boundary + "--\r\n"; // -- on both ends marks terminating boundary

            wiFiClientSecure.println(part.length(), HEX);
            wiFiClientSecure.println(part);
            wiFiClientSecure.println(0); // last chunk
            wiFiClientSecure.println();
          };

          stringPart("json", String((char *)jsonBuffer));
          filePart("videoKey", videoFile, mvs.currentAviFileName + 1, "video/avi"); // + 1 to skip leading slash
          filePart("audioKey", audioFile, mvs.currentWavFileName + 1, "audio/wav");
          endPart();
          int reponseStatus = statusFromResponse(wiFiClientSecure);
          LOG_INF("Movement of %s sent with status: %d\n",mvs.currentAviFileName, reponseStatus);

          videoFile.close();
          audioFile.close();

          wiFiClientSecure.stop();

          if (reponseStatus == 200)
          {
            //LOG_INF("Responsecode = 200 ");
            if (mqtt_active) {
              mqttPublishToTopic((char*)jsonBuffer,"birddata");
              currentStackUsage();
            }
            ret = true; // All transfer was successfully. return true to the caller
            oBirdiary.TodaysBirdStat.birdCountSent++;
          }         
        }
        else
        {
          LOG_ERR("The movement was not sent due to missing server connection.");
        }
      }
      else
      {
        LOG_ERR("The movement was not sent due to missing Wifi connection.");
      }
    }
    else
    {
      oBirdiary.TodaysBirdStat.birdCountNotRecordedSentError++;
      LOG_ERR("The movement was not sent due to a problem with the files.");
      LOG_ERR("videoLength: %d,  audioLength %d jsonLength %d", videoLength, audioLength, jsonLength);
      ret = true; // we return true to allow the caller to delete the files. Because resending would not work either.
    }
  }
  else
  {
      LOG_ERR("The movement was not sent due to a problem allocating memory.");
  }
  if (jsonBuffer)
    free(jsonBuffer);
  if (fileBuffer)
    free(fileBuffer);
  return ret;
}

/**
 * @brief Extracts the HTTP status code from the response received over a secure WiFi connection.
 *
 * This function waits for a response from the server and reads the available data to extract the HTTP status code.
 * It logs the received data for debugging purposes.
 *
 * @param client A reference to the WiFiClientSecure object representing the secure WiFi connection.
 * @return The HTTP status code extracted from the response, or 0 if the client is not connected.
 */
int BirdCom::statusFromResponse(WiFiClientSecure &client)
{
  size_t p = 0;
  size_t available = 0;
  // wait for first byte
  while (client.connected())
  {
    if (available = client.available())
    {
      break;
    }
    delay(1);
    p++;
  }
  if (!available)
  {
    LOG_ERR("not connected");
    return 0;
  }
  //LOG_INF("waited %d ms for %d available --->\n", p, available);

  int code = -1;
  size_t t = 0;
  char buf[100];

  while (client.connected() && available)
  {
    p = client.read((uint8_t *)buf, std::min(available, sizeof(buf) - 1));
    if (t == 0)
    {
      sscanf(buf, "HTTP/%*s %d", &code);
    }
    t += p;
    buf[p] = 0;
    LOG_DBG("%s", buf);
    available = client.available();
  }
  //LOG_INF("<---\n%d total\n", t);
  return code;
}
