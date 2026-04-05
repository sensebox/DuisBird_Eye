#include "birdscale.h"
#include "globals.h"
#include "birdiary.h"
#include "birdenv.h"
#include "birdcom.h"

/*
  Management and storage of application configuration state.
  Configuration file stored on spiffs or SD, except passwords which are stored in NVS



  Workflow:
  loadConfig:
    file -> loadConfigVect+loadKeyVal -> vector -> getNextKeyVal+updatestatus+updateAppStatus -> vars
                                                   retrieveConfigVal (as required)
  statusHandler:
    vector -> buildJsonString+buildAppJsonString -> browser
  controlHandler:
    browser -> updateStatus+updateAppStatus -> updateConfigVect -> vector -> saveConfigVect -> file
                                            -> vars


  Configurations lines contain:  key ~ val ~ group ~ type ~ label
  Except the key and type , values are optional

  config field types:
  - T : Text
  - N : Number
  - S : Select options S:lab1:lab2:etc
  - C : Checkbox (as slider)
  - D : Display only
  - R : Range (as slider) R:min:max:step
  - B : Radio Buttons B:lab1:lab2:etc

  group is used to filter display on web page and update values from the page
  current groups are :
                      wifi:        0
                      motion:      1
                      other:       3
                      peripherals: 4
                      RCconfig:    4
                      Birdiary:    6



  s60sc 2022
*/

#include "appGlobals.h"

static fs::FS fp = STORAGE;
static std::vector<std::vector<std::string>> configs;
static Preferences prefs;
char *jsonBuff = NULL;
bool configLoaded = false;
static bool updatedVers = false;
static char appId[16];
static char variable[FILE_NAME_LEN] = {
    0,
};
static char value[FILE_NAME_LEN] = {
    0,
};
time_t currEpoch = 0;

/********************* generic Config functions ****************************/

static bool getNextKeyVal(char *keyName, char *keyVal)
{
  // return next key and value from configs on each call in key order
  static int row = 0;
  if (row++ < configs.size())
  {
    strcpy(keyName, configs[row - 1][0].c_str());
    strcpy(keyVal, configs[row - 1][1].c_str());
    return true;
  }
  // end of vector reached, reset
  row = 0;
  return false;
}

void reloadConfigs()
{
  while (getNextKeyVal(variable, value))
    updateStatus(variable, value);
}

static int getKeyPos(std::string thisKey)
{
  // get location of given key to retrieve other elements
  if (configs.empty())
    return -1;
  auto lower = std::lower_bound(configs.begin(), configs.end(), thisKey, [](const std::vector<std::string> &a, const std::string &b)
                                { return a[0] < b; });
  int keyPos = std::distance(configs.begin(), lower);
  if (keyPos < configs.size() && thisKey == configs[keyPos][0])
    return keyPos;
  //  else LOG_DBG("Key %s not found", thisKey.c_str());
  return -1; // not found
}

bool updateConfigVect(const char *variable, const char *value)
{
  std::string thisKey(variable);
  std::string thisVal(value);
  int keyPos = getKeyPos(thisKey);
  if (keyPos >= 0)
  {
    /* update value
    if (psramFound())
      heap_caps_malloc_extmem_enable(MIN_RAM);
    configs[keyPos][1] = thisVal;
    if (psramFound())
      heap_caps_malloc_extmem_enable(MAX_RAM);
    return true;    
    */
    configs[keyPos][1] = thisVal;
    return true;
  }
  return false;
}

bool retrieveConfigVal(const char *variable, char *value)
{
  std::string thisKey(variable);
  int keyPos = getKeyPos(thisKey);
  if (keyPos >= 0)
  {
    strcpy(value, configs[keyPos][1].c_str());
    return true;
  }
  else
  {
    value[0] = 0; // empty string
    LOG_WRN("Key %s not set", variable);
  }
  return false;
}

static void loadVectItem(const std::string keyValGrpLabel)
{
  // extract a config tokens from input and load into configs vector
  // comprises key : val : group : type : label
  const int tokens = 5;
  std::string token[tokens];
  int i = 0;
  if (keyValGrpLabel.length())
  {
    std::istringstream ss(keyValGrpLabel);
    while (std::getline(ss, token[i++], DELIM))
      ;
    if (i != tokens + 1)
      LOG_ERR("Unable to parse '%s', len %u", keyValGrpLabel.c_str(), keyValGrpLabel.length());
    else
    {
      if (!ALLOW_SPACES)
        token[1].erase(std::remove(token[1].begin(), token[1].end(), ' '), token[1].end());
      if (token[tokens - 1][token[tokens - 1].size() - 1] == '\r')
        token[tokens - 1].erase(token[tokens - 1].size() - 1);
      configs.push_back({token[0], token[1], token[2], token[3], token[4]});
    }
  }
  if (configs.size() > MAX_CONFIGS)
    LOG_ERR("Config file entries: %u exceed max: %u", configs.size(), MAX_CONFIGS);
}

void saveConfigVect()
{
  File file = fp.open(CONFIG_FILE_PATH, FILE_WRITE);
  char configLine[FILE_NAME_LEN + 101];
  if (!file)
    LOG_ERR("Failed to save to configs file");
  else
  {
    sort(configs.begin(), configs.end());
    configs.erase(unique(configs.begin(), configs.end()), configs.end()); // remove any dups
    for (const auto &row : configs)
    {
      // recreate config file with updated content
      if (!strcmp(row[0].c_str() + strlen(row[0].c_str()) - 5, "_Pass"))
        // replace passwords with asterisks
        snprintf(configLine, FILE_NAME_LEN + 100, "%s%c%.*s%c%s%c%s%c%s\n", row[0].c_str(), DELIM, strlen(row[1].c_str()), FILLSTAR, DELIM, row[2].c_str(), DELIM, row[3].c_str(), DELIM, row[4].c_str());
      else
        snprintf(configLine, FILE_NAME_LEN + 100, "%s%c%s%c%s%c%s%c%s\n", row[0].c_str(), DELIM, row[1].c_str(), DELIM, row[2].c_str(), DELIM, row[3].c_str(), DELIM, row[4].c_str());
      file.write((uint8_t *)configLine, strlen(configLine));
    }
    LOG_ALT("Config file saved");
  }
  file.close();
}

static bool loadConfigVect()
{
  File file = fp.open(CONFIG_FILE_PATH, FILE_READ);
  if (!file || !file.size())
  {
     file = fp.open(CONFIG_FILE_PATH, FILE_WRITE);
     if (file) {
       LOG_ERR("writing new  %s from internal data", CONFIG_FILE_PATH);
       file.write((uint8_t*)setupConfig_txt,strlen(setupConfig_txt));
       file.close();
    }
  }
  file = fp.open(CONFIG_FILE_PATH, FILE_READ);
  if (!file || !file.size())
  {
    LOG_ERR("Failed to load file %s", CONFIG_FILE_PATH);
    if (!file.size())
    {
      file.close();
      STORAGE.remove(CONFIG_FILE_PATH);
    }
    return false;
  }
  else
  {
    LOG_DBG("Loaded new file %s", CONFIG_FILE_PATH);
    // force vector into psram if available
    if (psramFound())
      heap_caps_malloc_extmem_enable(MIN_RAM);
    configs.reserve(MAX_CONFIGS);
    // extract each config line from file
    while (true)
    {
      String configLineStr = file.readStringUntil('\n');
      if (!configLineStr.length())
        break;
      loadVectItem(configLineStr.c_str());
    }
    // sort vector by key (element 0 in row)
    std::sort(configs.begin(), configs.end(), [](const std::vector<std::string> &a, const std::vector<std::string> &b)
              { return a[0] < b[0]; });
    // return malloc to default
    if (psramFound())
      heap_caps_malloc_extmem_enable(MAX_RAM);
  }
  file.close();
  return true;
}

static bool savePrefs(bool retain = true)
{
  // use preferences for passwords
  if (!prefs.begin(APP_NAME, false))
  {
    LOG_ERR("Failed to save preferences");
    return false;
  }
  if (!retain)
  {
    prefs.clear();
    LOG_DBG("Cleared preferences");
    return true;
  }
  //WB+ Todo Alternate SSID  and BoxId in NV RAM
  prefs.putString("ST_SSID", ST_SSID);
  prefs.putString("ST_Pass", ST_Pass);
  prefs.putString("AP_Pass", AP_Pass);
  prefs.putString("Auth_Pass", Auth_Pass);
#ifdef INCLUDE_FTP_HFS
  prefs.putString("FS_Pass", FS_Pass);
#endif
#ifdef INCLUDE_SMTP
  prefs.putString("SMTP_Pass", SMTP_Pass);
#endif
#ifdef INCLUDE_MQTT
  prefs.putString("mqtt_user_Pass", mqtt_user_Pass);
#endif


  prefs.end();
  LOG_DBG("Saved preferences");
  return true;
}

static bool loadPrefs()
{
  // use preferences for passwords
  if (!prefs.begin(APP_NAME, false))
  {
    savePrefs(); // if prefs do not yet exist
    return false;
  }
  if (!strlen(ST_SSID))
  {
    // first call only after instal
    prefs.getString("ST_SSID", ST_SSID, MAX_PWD_LEN); // max 15 chars
    updateConfigVect("ST_SSID", ST_SSID);
  }

  prefs.getString("ST_Pass", ST_Pass, MAX_PWD_LEN);
  updateConfigVect("ST_Pass", ST_Pass);
  prefs.getString("AP_Pass", AP_Pass, MAX_PWD_LEN);
  prefs.getString("Auth_Pass", Auth_Pass, MAX_PWD_LEN);
#ifdef INCLUDE_FTP_HFS
  prefs.getString("FS_Pass", FS_Pass, MAX_PWD_LEN);
#endif
#ifdef INCLUDE_SMTP
  prefs.getString("SMTP_Pass", SMTP_Pass, MAX_PWD_LEN);
#endif
#ifdef INCLUDE_MQTT
  prefs.getString("mqtt_user_Pass", mqtt_user_Pass, MAX_PWD_LEN);
#endif
  prefs.end();
  return true;
}

static void updateVer(const char *verType, int inVer)
{
  // check if data file needs to be updated
  int currVer = 0;
  if (!strcmp(verType, "htmVer"))
    currVer = HTM_VER;
  else if (!strcmp(verType, "jsVer"))
    currVer = JS_VER;
  else if (!strcmp(verType, "cfgVer"))
    currVer = CFG_VER;
  if (currVer > inVer)
  {
    // lower version, delete file to update
    LOG_WRN("Deleting file as out of date");
    if (!strcmp(verType, "htmVer"))
      deleteFolderOrFile(INDEX_PAGE_PATH);
    if (!strcmp(verType, "cfgVer"))
      deleteFolderOrFile(DATA_DIR);
    if (!strcmp(verType, "jsVer"))
      deleteFolderOrFile(COMMON_JS_PATH);
    char currVarStr[4];
    itoa(currVer, currVarStr, 10);
    updateConfigVect(verType, currVarStr);
    updatedVers = true;
  }
}

void updateStatus(const char *variable, const char *_value)
{
  // called from controlHandler() to update app status from changes made on browser
  // or from loadConfig() to update app status from stored preferences
  bool res = true;
  char value[FILE_NAME_LEN];
  strncpy(value, _value, sizeof(value));
#ifdef INCLUDE_MQTT
#if 0
  if (mqtt_active)
  {
    char buff[(FILE_NAME_LEN * 2)];
    snprintf(buff, FILE_NAME_LEN * 2, "%s=%s", variable, value);
    mqttPublish(buff);
  }
  #endif
#endif

  int intVal = atoi(value);
  if (!strcmp(variable, "hostName"))
    strncpy(hostName, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "ST_SSID"))
    strncpy(ST_SSID, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "ST_Pass") && strchr(value, '*') == NULL)
    strncpy(ST_Pass, value, MAX_PWD_LEN - 1);
  else if (!strcmp(variable, "ST_ip"))
    strncpy(ST_ip, value, MAX_IP_LEN - 1);
  else if (!strcmp(variable, "ST_gw"))
    strncpy(ST_gw, value, MAX_IP_LEN - 1);
  else if (!strcmp(variable, "ST_sn"))
    strncpy(ST_sn, value, MAX_IP_LEN - 1);
  else if (!strcmp(variable, "ST_ns1"))
    strncpy(ST_ns1, value, MAX_IP_LEN - 1);
  else if (!strcmp(variable, "ST_ns1"))
    strncpy(ST_ns2, value, MAX_IP_LEN - 1);
  else if (!strcmp(variable, "Auth_Name"))
    strncpy(Auth_Name, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "Auth_Pass") && strchr(value, '*') == NULL)
    strncpy(Auth_Pass, value, MAX_PWD_LEN - 1);
  else if (!strcmp(variable, "AP_ip"))
    strncpy(AP_ip, value, MAX_IP_LEN - 1);
  else if (!strcmp(variable, "AP_gw"))
    strncpy(AP_gw, value, MAX_IP_LEN - 1);
  else if (!strcmp(variable, "AP_sn"))
    strncpy(AP_sn, value, MAX_IP_LEN - 1);
  else if (!strcmp(variable, "AP_SSID"))
    strncpy(AP_SSID, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "AP_Pass") && strchr(value, '*') == NULL)
    strncpy(AP_Pass, value, MAX_PWD_LEN - 1);
  else if (!strcmp(variable, "allowAP"))
    allowAP = (bool)intVal;
  else if (!strcmp(variable, "useHttps"))
    useHttps = (bool)intVal;
  else if (!strcmp(variable, "useSecure"))
    useSecure = (bool)intVal;
  else if (!strcmp(variable, "doGetExtIP"))
    doGetExtIP = (bool)intVal;
  else if (!strcmp(variable, "extIP"))
    strncpy(extIP, value, MAX_IP_LEN - 1);
#ifdef INCLUDE_TGRAM
  else if (!strcmp(variable, "tgramUse"))
  {
    tgramUse = (bool)intVal;
    if (tgramUse)
    {
      smtpUse = false;
      updateConfigVect("smtpUse", "0");
    }
  }
  else if (!strcmp(variable, "tgramToken"))
    strncpy(tgramToken, value, MAX_PWD_LEN - 1);
  else if (!strcmp(variable, "tgramChatId"))
    strncpy(tgramChatId, value, MAX_IP_LEN - 1);
#endif
#ifdef INCLUDE_FTP_HFS
  else if (!strcmp(variable, "fsServer"))
    strncpy(fsServer, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "fsPort"))
    fsPort = intVal;
  else if (!strcmp(variable, "ftpUser"))
    strncpy(ftpUser, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "FS_Pass") && strchr(value, '*') == NULL)
    strncpy(FS_Pass, value, MAX_PWD_LEN - 1);
  else if (!strcmp(variable, "fsWd"))
    strncpy(fsWd, value, FILE_NAME_LEN - 1);
  else if (!strcmp(variable, "fsWd"))
    strncpy(fsWd, value, FILE_NAME_LEN - 1);
  else if (!strcmp(variable, "fsUse"))
    fsUse = (bool)intVal;
  else if (!strcmp(variable, "autoUpload"))
    autoUpload = (bool)intVal;
  else if (!strcmp(variable, "deleteAfter"))
    deleteAfter = (bool)intVal;
  else if (!strcmp(variable, "useFtps"))
    useFtps = (bool)intVal;
#endif
#ifdef INCLUDE_SMTP
  else if (!strcmp(variable, "smtpUse"))
  {
    smtpUse = (bool)intVal;
    if (smtpUse)
    {
      #ifdef INCLUDE_TGRAM 
      tgramUse = false;
      #endif
      updateConfigVect("tgramUse", "0");
    }
  }
  else if (!strcmp(variable, "smtp_login"))
    strncpy(smtp_login, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "smtp_server"))
    strncpy(smtp_server, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "smtp_email"))
    strncpy(smtp_email, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "SMTP_Pass") && strchr(value, '*') == NULL)
    strncpy(SMTP_Pass, value, MAX_PWD_LEN - 1);
  else if (!strcmp(variable, "smtp_port"))
    smtp_port = intVal;
  else if (!strcmp(variable, "smtpMaxEmails"))
    alertMax = intVal;
#endif
#ifdef INCLUDE_MQTT
  else if (!strcmp(variable, "mqtt_active"))
  {
    mqtt_active = (bool)intVal;
    if (mqtt_active)
      startMqttClient();
    else
      stopMqttClient();
  }
  else if (!strcmp(variable, "mqtt_broker"))
    strncpy(mqtt_broker, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "mqtt_port"))
    strncpy(mqtt_port, value, 4);
  else if (!strcmp(variable, "mqtt_user"))
    strncpy(mqtt_user, value, MAX_HOST_LEN - 1);
  else if (!strcmp(variable, "mqtt_user_Pass"))
    strncpy(mqtt_user_Pass, value, MAX_PWD_LEN - 1);
  else if (!strcmp(variable, "mqtt_topic_prefix"))
    strncpy(mqtt_topic_prefix, value, (FILE_NAME_LEN / 2) - 1);
#endif

  // Other settings
  else if (!strcmp(variable, "clockUTC"))
    syncToBrowser((uint32_t)intVal);
  else if (!strcmp(variable, "timezone"))
    strncpy(timezone, value, FILE_NAME_LEN - 1);
  else if (!strcmp(variable, "ntpServer"))
    strncpy(ntpServer, value, FILE_NAME_LEN - 1);
  else if (!strcmp(variable, "alarmHour"))
    alarmHour = (uint8_t)intVal;
  else if (!strcmp(variable, "sdMinCardFreeSpace"))
    sdMinCardFreeSpace = intVal;
  else if (!strcmp(variable, "sdFreeSpaceMode"))
    sdFreeSpaceMode = intVal;
  else if (!strcmp(variable, "responseTimeoutSecs"))
    responseTimeoutSecs = intVal;
  else if (!strcmp(variable, "wifiTimeoutSecs"))
    wifiTimeoutSecs = intVal;
  else if (!strcmp(variable, "usePing"))
    usePing = (bool)intVal;
  else if (!strcmp(variable, "dbgVerbose"))
  {
    dbgVerbose = (intVal) ? true : false;
    Serial.setDebugOutput(dbgVerbose);
  }
  else if (!strcmp(variable, "logType"))
  {
    logType = intVal;
    wsLog = (logType == 1) ? true : false;
  }
  else if (!strcmp(variable, "sdLog"))
  {
    sdLog = (bool)intVal;
    remote_log_init();
  }
  else if (!strcmp(variable, "ramLog"))
  {
    ramLog = (bool)intVal;
    remote_log_init();
  }
  else if (!strcmp(variable, "refreshVal"))
    refreshVal = intVal;
  else if (!strcmp(variable, "formatIfMountFailed"))
    formatIfMountFailed = (bool)intVal;
  else if (!strcmp(variable, "resetLog")) {
  #define TRYCRASHxxxxx
  #ifdef TRYCRASH
    LOG_INF("Try to crash");
    int *ptr=0;
    int x;
    for (int i=0;i < 9000000; i++) {  x += *ptr; ptr++;}             // Das ist zum CRASHEN  Todo remove it
    LOG_INF("oh no!,  x= %d , ptr = %lx", x, ptr);
   #endif
    reset_log();
  }
  else if (!strcmp(variable, "clear"))
    savePrefs(false); // /control?clear=1
  else if (!strcmp(variable, "deldata"))
  {
    if (intVal)
      deleteFolderOrFile(DATA_DIR); // entire folder
    else
    {
      // manually specified file, eg control?deldata=favicon.ico
      char delFile[FILE_NAME_LEN];
      int dlen = snprintf(delFile, FILE_NAME_LEN, "%s/%s", DATA_DIR, value);
      if (dlen > FILE_NAME_LEN)
        LOG_ERR("File name %s too long", value);
      else
        deleteFolderOrFile(delFile);
    }
    doRestart("user requested restart after data deletion");
  }
  else if (!strcmp(variable, "htmVer") || !strcmp(variable, "jsVer") || !strcmp(variable, "cfgVer"))
  {
    updateVer(variable, intVal);
    return;
  }
  else if (!strcmp(variable, "save"))
  {
    if (intVal)
      savePrefs();
    saveConfigVect();
  }
  else
  {
    res = updateAppStatus(variable, value);
    //    if (!res) LOG_DBG("Unrecognised config: %s", variable);
  }
  if (res)
    updateConfigVect(variable, value);
}

void 
buildJsonString(uint8_t filter)
{
  //LOG_DBG("filter = %d",filter);
  // called from statusHandler() to build json string with current status to return to browser
  char *p = jsonBuff;
  *p++ = '{';

  // This query is used by the WiFi setup page to get the list of known and reachable SSID's 
  if (filter == 2)   {
    
    String listOfKnownSSIDs = "[\"";
    listOfKnownSSIDs += String(ST_SSID);
     listOfKnownSSIDs += String(" (zur Zeit definiert)\"");
    int numNetworks = WiFi.scanNetworks();
    for (int i=0; i < numNetworks; i++) {
      char ssidInfo[150];
      sprintf(ssidInfo,", \"%s (Signalstärke: %d dBm; Verschlüsselung: %s; Kanal: %u)\"", WiFi.SSID(i).c_str() , WiFi.RSSI(i), getEncType(i), WiFi.channel(i));
      listOfKnownSSIDs += String(ssidInfo);
    }
    listOfKnownSSIDs+="]";
  
    p += sprintf(p, "\"SSIDs\": %s\"",listOfKnownSSIDs.c_str() );
    //LOG_DBG("q2 returns: %s ",jsonBuff);
  }
  // This query is used by the WiFi setup page to get the list of known and reachable SSID's 
  else if (filter == 3) {  
   p += sprintf(p, "\"nonAPIP\":\"%s\",", WiFi.localIP().toString().c_str());
   p += sprintf(p, "\"nonAPSSID\":\"%s\",", ST_SSID);
   uint8_t macbuf[8];
   WiFi.macAddress(macbuf);
   p += sprintf(p, "\"macFirst3\":\"http://esp32s3-%02X%02X%02X\"," ,macbuf[3], macbuf[4], macbuf[5] ) ;
   LOG_DBG("q23 (setup query) returns: %s ",jsonBuff);
  }
  else  if (filter < 2)
  {
    // build json string for main page refresh
    buildAppJsonString((bool)filter);
    p += strlen(jsonBuff) - 1;
    p += sprintf(p, "\"cfgGroup\":\"-1\",");
    p += sprintf(p, "\"alertMsg\":\"%s\",", alertMsg);
    alertMsg[0] = 0;
    // generic footer
    currEpoch = getEpoch();
    p += sprintf(p, "\"clockUTC\":\"%u\",", (uint32_t)currEpoch);
    char timeBuff[20];
    strftime(timeBuff, 20, "%Y-%m-%d %H:%M:%S", localtime(&currEpoch));
    p += sprintf(p, "\"clock\":\"%s\",", timeBuff);
    formatElapsedTime(timeBuff, millis());
    p += sprintf(p, "\"up_time\":\"%s\",", timeBuff);
    p += sprintf(p, "\"free_heap\":\"%s\",", fmtSize(ESP.getFreeHeap()));
    p += sprintf(p, "\"wifi_rssi\":\"%i dBm\",", WiFi.RSSI());
    p += sprintf(p, "\"fw_version\":\"%s\",", APP_VER);


#ifdef BIRDIARY
    if(oBirdiary.isBoxIDNotBlankOrComment())  p += sprintf(p, "\"stationName\":\"%s\",", oBirdCom.stationName.c_str());
    else   p += sprintf(p, "\"stationName\":\"%s\",", "StationsID nicht gesetzt oder auskommentiert");
    p += sprintf(p, "\"extIP\":\"%s\",", extIP);
    if(oBirdCom.uploadInProgress)
      p += sprintf(p, "\"lastStateText\":\"%s + Upload läuft\",", oBirdiary.lastStateText);
    else
      p += sprintf(p, "\"lastStateText\":\"%s\",", oBirdiary.lastStateText);
    
    p += sprintf(p, "\"nonAPIP\":\"%s\",", WiFi.localIP().toString().c_str());
    p += sprintf(p, "\"statMod\":\"%d\",", oBirdiary.stationMode);
    if(oBirdiary.isScaleAvailable())
       
       
      if(oBirdScale.isCalibrated()) 
          p += sprintf(p, "\"sensor_scale\":\"%.1fg\",", oBirdiary.getMovementWeight());
      else
          p += sprintf(p, "\"sensor_scale\":\"%.1fg (unkalibriert)\",", oBirdiary.getMovementWeight()); 

    else 
      { p += sprintf(p,"\"sensor_scale\": \"Waage nicht verfügbar\","); } ;

    if(oBirdiary.isEnvAvailable()) {
      p += sprintf(p, "\"sensor_temp\":\"%.1f°C\",", oBirdEnvironment.getTemperatur());
      p += sprintf(p, "\"sensor_hum\":\"%.2f%%\",", oBirdEnvironment.getrelHumidity());
      p += sprintf(p, "\"sensor_pressure\":\"%.1f hPa\",",  oBirdEnvironment.getairPressure());
    } else {
      p += sprintf(p, "\"sensor_temp\":\"Sensorfehler\",");
      p += sprintf(p, "\"sensor_hum\":\"Sensorfehler\",");
      p += sprintf(p, "\"sensor_pressure\":\"Sensorfehler\",");
    }
    if(useDayNightDetection || useMotion) {
      p += sprintf(p, "\"camera_daylight\":\"%u%% (%s)\" ,", lightLevel,  nightTime ? "Nacht" : "Tag");
     } else {
       p += sprintf(p, "\"camera_daylight\":\"Aus!\",");
    }    
  
    p += sprintf(p, "\"boxID\":\"<a target='_blank' href='https://%s/view/station/%s'>%s</a>\",",
        oBirdCom.url.c_str(), oBirdCom.boxID.c_str(),oBirdCom.boxID.c_str() );
    p += sprintf(p, "\"birdCountTotal\":\"%d\",", oBirdiary.TodaysBirdStat.birdCountTotal);
    p += sprintf(p, "\"birdCountSent\":\"%d\",", oBirdiary.TodaysBirdStat.birdCountSent);

#endif
    if (!filter)    // This is send only once when the website is loaded.  Call from browser "status" with no arguments
    {
      // populate first part of json string from config vect
      for (const auto &row : configs)
        p += sprintf(p, "\"%s\":\"%s\",", row[0].c_str(), row[1].c_str());
      p += sprintf(p, "\"logType\":\"%d\",", logType);
      p += sprintf(p, "\"dbgVerbose\":\"%d\",", dbgVerbose);  // WB+
      // passwords stored in prefs on NVS
      p += sprintf(p, "\"ST_Pass\":\"%.*s\",", strlen(ST_Pass), FILLSTAR);
      p += sprintf(p, "\"AP_Pass\":\"%.*s\",", strlen(AP_Pass), FILLSTAR);
      p += sprintf(p, "\"Auth_Pass\":\"%.*s\",", strlen(Auth_Pass), FILLSTAR);
#ifdef INCLUDE_FTP_HFS
      p += sprintf(p, "\"FS_Pass\":\"%.*s\",", strlen(FS_Pass), FILLSTAR);
#endif
#ifdef INCLUDE_SMTP
      p += sprintf(p, "\"SMTP_Pass\":\"%.*s\",", strlen(SMTP_Pass), FILLSTAR);
#endif
#ifdef INCLUDE_MQTT
      p += sprintf(p, "\"mqtt_user_Pass\":\"%.*s\",", strlen(mqtt_user_Pass), FILLSTAR);
#endif

#ifdef BIRDIARY
    p += sprintf(p, "\"scaleIsCalibrated\":\"%s\",", oBirdScale.isCalibrated()? "Ja" : "Nein");
    p += sprintf(p, "\"scale_calibration_weight\":\"%0.1f\",", oBirdScale.calibration_weight);
    p += sprintf(p, "\"weightThreshold\":\"%0.1f\",", oBirdiary.weightThreshold);
    p += sprintf(p, "\"minimumTimeBetweenBirds\":\"%d\",", oBirdiary.minimumTimeBetweenBirds);
    p += sprintf(p, "\"minimumBirdStayToKeepRecords\":\"%d\",", oBirdiary.minimumBirdStayToKeepRecords);
    p += sprintf(p, "\"maximumBirdStayForRecording\":\"%d\",", oBirdiary.maximumBirdStayForRecording);
    p += sprintf(p, "\"environmentTimeDeltaInMinutes\":\"%d\",", oBirdiary.environmentTimeDeltaInMinutes);


#endif
    }
  }
  else
  {
    // build json string for requested config group
    updateAppStatus("custom", "");
    uint8_t cfgGroup = filter - 10; // filter number is length of url query string, config group number is length of string - 10
    p += sprintf(p, "\"cfgGroup\":\"%u\",", cfgGroup);
    char pwdHide[MAX_PWD_LEN] = {
        0,
    }; // used to replace password value with asterisks
    for (const auto &row : configs)
    {
      if (atoi(row[2].c_str()) == cfgGroup)
      {
        int valSize = strlen(row[1].c_str());
        if (valSize < sizeof(pwdHide))
        {
          strncpy(pwdHide, FILLSTAR, valSize);
          pwdHide[valSize] = 0;
        }
        // for each config item, list - key:value, key:label text, key:type identifier
        p += sprintf(p, "\"%s\":\"%s\",\"lab%s\":\"%s\",\"typ%s\":\"%s\",", row[0].c_str(),
                     strstr(row[0].c_str(), "_Pass") == NULL ? row[1].c_str() : pwdHide, row[0].c_str(), row[4].c_str(), row[0].c_str(), row[3].c_str());
      }
    }
  }
  *p = 0;
  *(--p) = '}'; // overwrite final comma
  if (p - jsonBuff >= JSON_BUFF_LEN)
    LOG_ERR("jsonBuff overrun by: %u bytes", (p - jsonBuff) - JSON_BUFF_LEN);
}

void initStatus(int cfgGroup, int delayVal)
{
  // update app status for given config group
  for (const auto &row : configs)
  {
    if (atoi(row[2].c_str()) == cfgGroup)
      updateAppStatus(row[0].c_str(), row[1].c_str());
    delay(delayVal);
  }
}

static void setDefaults()
{
  // set default hostname and AP SSID if config is null
  retrieveConfigVal("hostName", hostName);
  if (!strlen(hostName))
  {
    sprintf(hostName, "%s_%012llX", APP_NAME, ESP.getEfuseMac());
    updateConfigVect("hostName", hostName);
  }
  retrieveConfigVal("AP_SSID", AP_SSID);
  if (!strlen(AP_SSID))
  {
    strcpy(AP_SSID, hostName);
    updateConfigVect("AP_SSID", AP_SSID);
  }
}

bool loadConfig()
{
  // called on startup
  LOG_DBG("Load config");
  if (jsonBuff == NULL)
  {
    jsonBuff = psramFound() ? (char *)ps_malloc(JSON_BUFF_LEN) : (char *)malloc(JSON_BUFF_LEN);
  }
  if (loadConfigVect())
  {
    retrieveConfigVal("appId", appId);
    if (strcmp(appId, APP_NAME))
    {
      // cleanup storage for different app
      snprintf(startupFailure, SF_LEN, "Wrong configs.txt file, expected %s, got %s", APP_NAME, appId);
      // WB~ das geht gar nicht. wir koennen das nur renamen und neue anlegen, aber nicht löschen.
      //  das würde eine versehentliche Verwendung eines Chips den zerstören.
      LOG_ERR("Remove DATA_DIR: " DATA_DIR);
      deleteFolderOrFile(DATA_DIR);
      savePrefs(false);
      return false;
    }
    loadPrefs(); // overwrites any corresponding entries in config
    setDefaults();
    // WB~  similar to this add all settings for Birdiary if they are not there.
    //      But check for each...
  }
#ifdef BIRDIARY

#define Terminal_Weight "542700"
#define Initial_Terminal_Tare "42700"
#define Calibration_Weight "500"

  if (getKeyPos("scale_is_calibrated") < 0)
  {
    loadVectItem("scale_is_calibrated~1~5~T~Waage ist Kalibiert (Datum)"); // boolean indication the calibration status: 1 = calibrated.
    loadVectItem("scale_zero_value~42700~5~T~Gemessener Rohwert ohne Gewicht"); // Initial Tare (Raw) on an empty scale (including the wooden strips)
    loadVectItem("scale_weight_value~542700~5~T~Gemessener Rohwert mit Gewicht"); // Initial Gemessener Rohwert mit Gewicht
    loadVectItem("scale_weight~500.0~5~T~Skalierungsgewicht"); // Initial value for calibration e.g 500g
    updatedVers = true;
    LOG_DBG("Add scale parameter to config and force update");
  }

#endif

  std::string htmVer("htmVer");
  if (getKeyPos(htmVer) < 0)
  {
    // add following to configs.txt if not present
    loadVectItem("htmVer~0~99~T~na");
    loadVectItem("cfgVer~0~99~T~na");
    loadVectItem("jsVer~0~99~T~na");
    // re-order vector by key (element 0 in row)
    std::sort(configs.begin(), configs.end(), [](const std::vector<std::string> &a, const std::vector<std::string> &b)
              { return a[0] < b[0]; });
    updatedVers = true;
  }
  // load variables from stored config vector
  reloadConfigs();
  if (updatedVers)
    saveConfigVect(); // save new *Ver properties
  configLoaded = true;
  debugMemory("loadConfig");
  return true;

  // no config file
  loadPrefs();
  setDefaults();
  reloadConfigs();
  return false;
}
