
// Assist setup for new app installations
// original provided by gemi254
// 
// s60sc 2023

#include "appGlobals.h"

static fs::FS fp = STORAGE;

static bool wgetFile(const char* filePath) {
  // download required data file from github repository and store
  bool res = false;
  if (fp.exists(filePath)) {
    // if file exists but is empty, delete it to allow re-download
    File f = fp.open(filePath, FILE_READ);
    size_t fSize = f.size();
    f.close();
    if (!fSize) fp.remove(filePath);
  }
  if (!fp.exists(filePath)) {
    char downloadURL[150];
    snprintf(downloadURL, 150, "%s%s", GITHUB_PATH, filePath);
    File f = fp.open(filePath, FILE_WRITE);
    if (f) {
      WiFiClientSecure wclient;
      if (remoteServerConnect(wclient, GITHUB_HOST, HTTPS_PORT, git_rootCACertificate)) {
        HTTPClient https;
        if (https.begin(wclient, GITHUB_HOST, HTTPS_PORT, downloadURL, true)) {
          LOG_INF("Downloading %s from %s", filePath, downloadURL);    
          int httpCode = https.GET();
          int fileSize = 0;
          if (httpCode == HTTP_CODE_OK) {
            fileSize = https.writeToStream(&f);
            if (fileSize <= 0) {
              httpCode = 0;
              LOG_ERR("Download failed: writeToStream");
            } else LOG_INF("Downloaded %s, size %s", filePath, fmtSize(fileSize));       
          } else LOG_ERR("Download failed, error: %s", https.errorToString(httpCode).c_str());    
          https.end();
          f.close();
          if (httpCode == HTTP_CODE_OK) {
            if (!strcmp(filePath, CONFIG_FILE_PATH)) doRestart("config file downloaded");
            res = true;
          } else {
            LOG_ERR("HTTP Get failed with code: %u", httpCode);
            fp.remove(filePath);
          }
        }
      } else remoteServerClose(wclient);
    } else LOG_ERR("Open failed: %s", filePath);
  } else res = true;
  return res;
}

bool checkDataFiles() {
  return true;      // WB+ 
  #if 0
  // Download any missing data files
  if (!fp.exists(DATA_DIR)) fp.mkdir(DATA_DIR);
  bool res = false;
  if (strlen(GITHUB_PATH)) {
    res = wgetFile(CONFIG_FILE_PATH);
    if (res) res = wgetFile(COMMON_JS_PATH); 
    if (res) res = wgetFile(INDEX_PAGE_PATH); 
    if (res) res = appDataFiles(); 
  } else res = true; // no download needed
  return res;
  #endif
}

const char* setupPage_html = R"~(
<!doctype html>
<html>
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width,initial-scale=1">
    <title>Application setup</title> 
    <style>
      :root {
        /* colors used on web pages - see https://www.w3schools.com/colors/colors_names.asp */
        --buttonReady: grey;
        --buttonActive: ForestGreen;
        --buttonHover: green;
        --buttonText: white;
        --buttonLabel: black;
        --itemInactive: lightgray;
        --menuBackground: transparent;
        --inputText: navy;
        --pageText: WhiteSmoke;
        --inputBackground: WhiteSmoke;
        --alertMsg: orange;
        --itemBorder: rgb(165, 152, 152);
        --pageBackground:#415d30fd; /* nearly green */

        /* logcolors */
        --logBackground:darkgray;
        --warnColor: rgb(235, 190, 108);
        --errColor: red;
        --chkColor: green;
        --dbgColor: blue;

        /* element sizes */
        --bodySize:1rem; /* used as basis for element, padding, and font sizes */
        --buttonSize: var(--bodySize);
        --buttonHalf: calc(var(--buttonSize) / 2);
        --buttonQuart: calc(var(--buttonSize) / 4);
        --buttonDbl: calc(var(--buttonSize) * 2);
        --inputSize: calc(var(--bodySize) * 0.9);
        --headingSize: calc(var(--bodySize) * 1.25);
        --subheadingSize: var(--bodySize);
        --footerSize: calc(var(--bodySize) * 0.7);
        --smallThumbSize: 1rem; /* must be specific value, not calc */
        --bigThumbSize: 2rem; /* must be specific value, not calc */
        --markerSize: 1rem; /* must be specific value, not calc */
      }

      html body {height: 100%;}

      body {
        font-family: Helvetica  !important;
        background: var(--pageBackground);
        color: var(--pageText);
        font-size: var(--bodySize);
      }

      .hidden {
        display: none
      }

      progress {
        accent-color: var(--buttonActive);
        width: calc(var(--buttonSize) * 15);
      }

      .fixed {
        position: fixed;
        top: 0;
      }

      .alertMsg {
        left:10%;
        bottom: var(--buttonDbl);
        position:absolute;
        display:block;
        color:var(--alertMsg);
        z-index:20;
        height: var(--buttonDbl);
      }

      .header {
        font-size: var(--headingSize);
        padding-left: var(--buttonHalf);
        font-weight:bold;
      }

      .subheader {
        font-style: italic;
        font-size: var(--subheadingSize);
        padding-left: var(--buttonQuart);
      }

      .tab {
        display: flex;
        overflow: hidden;
        background: var(--menuBackground);
      }

      .tab button {
        background: var(--buttonReady);
        float: left;
        border: none;
        outline: none;
        cursor: pointer;
        padding: var(--buttonHalf);
        transition: 0.3s;
        font-size: calc(var(--buttonSize) * 1.1);
      }

      .tab button.active {
        box-shadow: 0 0 0 var(--buttonQuart) var(--buttonActive);
        background: var(--buttonActive);
      }

      .tab button.hover {
        background: var(--buttonHover);
      }

      .tab button.disabled {
        cursor: default;
        background: var(--itemInactive)
      }

      .tabcontent {
        display: none;
      }

      .grid-cols3 {
        grid-template-columns: calc(var(--buttonSize) * 14) calc(var(--buttonSize) * 12) calc(var(--buttonSize) * 12);
      }

      .grid-cols4 {
        grid-template-columns: calc(var(--buttonSize) * 10) calc(var(--buttonSize) * 10) calc(var(--buttonSize) * 10) calc(var(--buttonSize) * 10)
      }

      .grid-cols3, .grid-cols4 {
        display: grid;
        background: none;
        text-align: center;
        font-size: var(--inputSize);
        fill: var(--buttonLabel);
        border: 0px solid var(--itemBorder);
        dominant-baseline: middle;
        text-anchor: middle;
      }

      .cfgTitle {
        grid-column: 1/5;
        text-align: left;
      }

      svg {
        width: calc(var(--buttonSize) * 8);
        height: var(--buttonDbl);
      }

      rect {
        fill: var(--buttonReady);
        width: 100%;
        height: 100%;
        
        x: 0;
        y: 0;
        ry: 15%;
      }

      rect:active {
        fill: var(--buttonActive);
      }

      rect:hover{
        fill: var(--buttonHover);
      }

      text {
        font-size: var(--buttonSize);
        fill: var(--buttonText);
        transform: translate(50%, 50%);
        pointer-events: none;
      }

      .panel {
        padding: 0 var(--buttonSize);
        display: none;
        background-color: var(--pageBackground);
        overflow: hidden;
      }

      button {
        display: block;
        margin: var(--buttonQuart);
        padding: var(--buttonQuart);
        border: 0;
        line-height: var(--headingSize);
        cursor: pointer;
        color: var(--buttonText);
        background: var(--buttonReady);
        border-radius: var(--buttonQuart);
        font-size: var(--buttonSize);
        outline: 0
      }

      button:active {
       box-shadow: 0 0 0 var(--buttonQuart) var(--buttonActive);
       background: var(--buttonActive);
      }

      button:hover {
        background: var(--buttonHover);
      }

      button:disabled {
        cursor: default;
        background: var(--itemInactive)
      }

    </style>
</head>

<script>
'use strict'
             
const isSecure = window.location.protocol == 'https:' ? true : false;
const defaultPort = window.location.protocol == 'https:' ? 443 : 80;
const webPort = !window.location.port ? defaultPort : window.location.port;
const baseHost = document.location.hostname;
const webHost = window.location.protocol + "//" + baseHost;
const webServer = webHost + ":" + webPort;
let refreshInterval = 3000;
let checkInProgress = false;
let readSSIDsInProgress=false;
let hbTimer = null;

const $ = document.querySelector.bind(document);



// periodically check that connection is still up and get status
        function heartbeat() {
          if(!checkInProgress && ! readSSIDsInProgress) {
            checkInProgress=true;
            getLocalIP();
          }
          else {
            if(readSSIDsInProgress==true) {
               $('#currentSiteState').innerText='busy reading SSIDs';
            } else {
                $('#currentSiteState').innerText='** Stationsserver check Zeitüberschreitung. \nIst dieses Gerät im gleichen Netwerk wie die Station \nverbunden AP mit 192.168.4.1 oder Hausnetz? \nIst die Station betriebsbereit?';
            }
          }

          clearTimeout(hbTimer);
          hbTimer = setTimeout(heartbeat, refreshInterval);  
        }
        

function processResponse(json) {
    
      $('#SSIDCombo').length=0;   // Empty the box before refilling

      json.SSIDs.forEach( function (element) {
          $('#SSIDCombo').options.add(new Option(element));
      });

      unfoldCombo();
      readSSIDsInProgress=false;
      
}

async function unfoldCombo() {
    $('#SSIDCombo').size=$('#SSIDCombo').length // Try to Open the list of connections
}    

function handleFetchError(response) {
    checkInProgress = false;
    readSSIDsInProgress=false;
    $('#currentSiteState').innerText='** Seite ist offline **';
} 


async function fillSSIDCombo() {

   readSSIDsInProgress=true;


    fetch(webServer+'/status?q2')
    .then(response => response.ok
        ? response.json()
        : Promise.reject(response)) //throw if not 200-OK
    
        .then(json => processResponse(json)) //all good

    .catch(response => handleFetchError(response)) //handle errors
}


function processResponseIP(json) {
      checkInProgress = false;
       if(json.nonAPIP != "0.0.0.0") {
        $('#currentConnection').innerText = json.nonAPIP;   
        $('#currentSSID').innerText = json.nonAPSSID;
        } else {
           $('#currentConnection').innerText = "---------";   
           $('#currentSSID').innerText = "---------";
           $('#macFirst3BasedNetAdr').innerText='';
        }
       $('#currentSiteState').innerText='';
       $('#macFirst3BasedNetAdr').innerText= json.macFirst3;
       
}


async function getLocalIP() {

    //$('#currentConnection').innerText="das ist aus fillIDC";

    fetch(webServer+'/status?q23')
    .then(response => response.ok
        ? response.json()
        : Promise.reject(response)) //throw if not 200-OK
    
        .then(json => processResponseIP(json)) //all good

    .catch(response => handleFetchError(response)) //handle errors
}


function ConfigRestart(){
  if(document.getElementById('ST_SSID').value == ""  ) 
     if (!window.confirm('Das SSID Feld ist leer. Weitermachen wird die WLAN Verbindung permanent loeschen. Trotzdem weitermachen?'))  return false; 
 
  if (!window.confirm('Die Station wird nun neugestartet mit den angegbenen WLAN Daten.\nDie Verbindung zum AP wird dadurch unterbrochen\nund muss möglicherweise auf diesem Gerät wieder ausgewählt werden.'))  return false; 
  fetch('/control?ST_SSID=' + encodeURI(document.getElementById('ST_SSID').value))
  .then(r => { console.log(r); return fetch('/control?ST_Pass=' + encodeURI(document.getElementById('ST_Pass').value)) })
  .then(r => { console.log(r); return fetch('/control?save=1') })     
  .then(r => { console.log(r); return fetch('/control?reset=1') })
  .then(r => { console.log(r); }); 
  return false;
}
function ConfigWifi(){
    if(document.getElementById('ST_SSID').value == ""  ) 
     if (!window.confirm('Das SSID Feld ist leer. Weitermachen wird die WLAN Verbindung permanent loeschen. Trotzdem weitermachen?'))  return false; 
 
  if (!window.confirm('Das Wifi der Station wird nun gestartet mit den angegbenen WLAN Daten.'))  return false; 
  fetch('/control?ST_SSID=' + encodeURI(document.getElementById('ST_SSID').value))
  .then(r => { console.log(r); return fetch('/control?ST_Pass=' + encodeURI(document.getElementById('ST_Pass').value)) })
  .then(r => { console.log(r); return fetch('/control?save=1') })     
  .then(r => { console.log(r); return fetch('/control?resetWifi=1') })
  .then(r => { console.log(r); }); 
  return false;
}


function fillSSID () {
  $('#ST_SSID').value=  $('#SSIDCombo').value.split('(')[0].trimEnd();
  $('#SSIDCombo').size=1;
}
</script>

<body style="font-size:18px;"  onload="return heartbeat();">

 <div style="margin: 10px; border-color: gray;  max-width: max-content ;   border:solid; border   align-content: center;">
 <p style="margin: 10px;">Netzwerk (Wifi) einrichten...</p>
 </div>
 <div id="currentSiteState"  style="margin: 5px; color: WhiteSmoke; background: red;">**Diese Seite ist Offline**</div>  
<table>
  <tr><td>  SSID</td>   <td>&nbsp;</td>  <td><input id="ST_SSID"  style="font-size:medium;" name="ST_SSID" length=32 placeholder="Router SSID" class="input"></td>
  </tr> <tr>
    <td>Password</td>   <td>&nbsp;</td> <td><input id="ST_Pass"   style="font-size:medium;" name="ST_Pass" length=64 placeholder="Router password" class="input"></td>
  </tr>
  <tr></tr>
  <td>&nbsp;</td> <td>&nbsp;</td><td>
        <button type="button" style="color:  WhiteSmoke; font-size:medium;" onclick= "return ConfigRestart()">➤&nbsp;Verbinden mit Neustart</button>&nbsp;
        
        <!--button type="button" onclick="window.location.reload;">Cancel</button-->
    <td>&nbsp;</td> <td>&nbsp;</td><td>
       
         <button type="button" style="font-size:medium;" onclick= "return ConfigWifi()">➤&nbsp;Verbinden ohne Neustart</button>&nbsp;
        <!--button type="button" onclick="window.location.reload;">Cancel</button-->
    </td></tr>
    
  </table>
  <br/>
      WLAN:  <span id="currentSSID">**unbekannt**</span> <br />Aufruf mit IP-Adresse: <span id="currentConnection">**unbekannt**</span>  <br/>
              oder Netzwerkname:   <span id="macFirst3BasedNetAdr">**unbekannt** </span>  <br/> 

  <br/>
  <button type="button" style="font-size:medium;" onclick= "return fillSSIDCombo()">➤&nbsp;Suche erreichbare WLANs<br/>Das dauert ca. 10s</button>&nbsp;
  <br>
  <select id="SSIDCombo"  onchange="fillSSID()"></select>
  <br><br>
  <!--br/><br/><a href="/web?OTA.htm"><button>OTA Update</button></a-->
    <a href="javascript:history.back()" style="color: WhiteSmoke;">Zurück</a>
<br><br><br>
</body>
</html>

)~";

const char* otaPage_html = R"~(
<!doctype html>
<html>
  <head>
    <meta charset="utf-8">
    <title>OTA</title>
    <style>
      html body {height: 100%;}
      body {
        font-family: Helvetica  !important;
        background: #415d30fd;
        color: WhiteSmoke;
        font-size: 1.5rem;; 
      }
    </style>
  </head>
  <body>
    <br>
    <h3>Upload Daten oder Progamm zum ESP32</h3>
    <br>
    <a href="javascript:history.back()" style="color: WhiteSmoke;">Zurück zur vorherigen Seite</a>
    <br><br><br>
    <form id="upload_form" enctype="multipart/form-data" method="post">
      <input type="file" name="otafile" id="otafile" onchange="otaUploadFile()"><br>
      <br>
      <progress id="progressOta" value="0" max="100" style="width:200px;"></progress>%
      <h3 id="status"></h3>
      <p id="loaded_n_total"></p>
    </form>
    
    <script>
      const defaultPort = window.location.protocol == 'http:' ? 80 : 443; 
      const webPort = !window.location.port ? defaultPort : window.location.port; // in case alternative ports specified
      const webServer = window.location.protocol + '//' + document.location.hostname + ':' + webPort;
      const $ = document.querySelector.bind(document);
   
      async function otaUploadFile() {
        // notify server to start ota 
        let file = $("#otafile").files[0];
        const response = await fetch('/control?startOTA=' + file.name);
        if (response.ok) {
          // submit file for uploading
          let xhr = new XMLHttpRequest();
          xhr.upload.addEventListener("progress", progressHandler, false);
          xhr.addEventListener("load", completeHandler, false);
          xhr.addEventListener("error", errorHandler, false);
          xhr.addEventListener("abort", abortHandler, false);
          xhr.open("POST", webServer +  '/upload');
          xhr.send(file);
        } else alert(response.status + ": " + response.statusText); 
      }

      function progressHandler(event) {
        $("#loaded_n_total").innerHTML = "Uploaded " + event.loaded + " of " + event.total + " bytes";
        let percent = (event.loaded / event.total) * 100;
        $("#progressOta").value = Math.round(percent);
        $("#status").innerHTML = Math.round(percent) + "% transferred";
        if (event.loaded  == event.total) $("#status").innerHTML = 'Uploaded, wait for completion result';
      }

      function completeHandler(event) {
        $("#status").innerHTML = event.target.responseText;
        $("#progressOta").value = 0;
      }

      function errorHandler(event) {
        $("#status").innerHTML = "Upload Failed";
        $("#progressOta").value = 0;
      }

      function abortHandler(event) {
        $("#status").innerHTML = "Upload Aborted";
        $("#progressOta").value = 0;
      }
    </script>
  </body>
</html>
)~";

const char* mainPage_html = 
R"~(<!DOCTYPE html>
<!--version: 1.0--> 
<!--  
  wb 2024, 2025 changes to fit Birdidary needs
  s60sc 2022, 2023
  with ideas from @marekful
-->
<html>

<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>ESP32S3-CAM_for_Duisbird</title>
  <link rel="icon"
    href='data:image/svg+xml,<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><text y="80" font-size="80">📷</text></svg>'>

  <style>
    :root {
      /* colors used on web pages - see https://www.w3schools.com/colors/colors_names.asp */
      --buttonReady: grey;
      --buttonActive: ForestGreen;
      --buttonHover: green;
      --buttonText: white;
      --buttonLabel: black;
      --itemInactive: lightgray;
      --menuBackground: transparent;
      --inputText: navy;
      --pageText: WhiteSmoke;
      --inputBackground: WhiteSmoke;
      --alertMsg: orange;
      --itemBorder: rgb(165, 152, 152);
      --pageBackground: #415d30fd;
      /* nearly green */

      /* logcolors */
      --logBackground:darkgray;
      --warnColor: rgb(235, 190, 108);
      --errColor: red;
      --chkColor: green;
      --dbgColor: blue;

      /* element sizes */
      @media all and (max-width: 767px) {  /*** CSS Mobile bis zu 769 Pixel ***/
        --bodySize: 0.7rem;
      }
      @media not all  and (max-width: 767px) {  /*** CSS Mobile bis zu 769 Pixel ***/
        --bodySize: 1rem;
      }
      /* used as basis for element, padding, and font sizes */
      --buttonSize: var(--bodySize);
      --buttonHalf: calc(var(--buttonSize) / 2);
      --buttonQuart: calc(var(--buttonSize) / 4);
      --buttonDbl: calc(var(--buttonSize) * 2);
      --inputSize: calc(var(--bodySize) * 0.9);
      --headingSize: calc(var(--bodySize) * 1.25);
      --subheadingSize: var(--bodySize);
      --footerSize: calc(var(--bodySize) * 0.7);
      --smallThumbSize: 1rem;
      /* must be specific value, not calc */
      --bigThumbSize: 2rem;
      /* must be specific value, not calc */
      --markerSize: 1rem;
      /* must be specific value, not calc */
    }

    html body {
      height: 100%;
    }

    body {
      font-family: Helvetica !important;
      background: var(--pageBackground);
      color: var(--pageText);
      font-size: var(--bodySize);
    }

    .hidden {
      display: none
    }

    progress {
      accent-color: var(--buttonActive);
      width: calc(var(--buttonSize) * 15);
    }

    .fixed {
      position: fixed;
      top: 0;
    }

    .alertMsg {
      left: 10%;
      bottom: var(--buttonDbl);
      position: absolute;
      display: block;
      color: var(--alertMsg);
      z-index: 20;
      height: var(--buttonDbl);
    }

    .header {
      font-size: var(--headingSize);
      padding-left: var(--buttonHalf);
      font-weight: bold;
    }

    .subheader {
      font-style: italic;
      font-size: var(--subheadingSize);
      padding-left: var(--buttonQuart);
    }

    .tab {
      display: flex;
      overflow: hidden;
      background: var(--menuBackground);
    }

    .tab button {
      background: var(--buttonReady);
      float: left;
      border: none;
      outline: none;
      cursor: pointer;
      padding: var(--buttonHalf);
      transition: 0.3s;
      font-size: calc(var(--buttonSize) * 1.1);
    }

    .tab button.active {
      box-shadow: 0 0 0 var(--buttonQuart) var(--buttonActive);
      background: var(--buttonActive);
    }

    .tab button.hover {
      background: var(--buttonHover);
    }

    .tab button.disabled {
      cursor: default;
      background: var(--itemInactive)
    }

    .tabcontent {
      display: none;
    }

    .grid-cols3 {
      grid-template-columns: calc(var(--buttonSize) * 14) calc(var(--buttonSize) * 12) calc(var(--buttonSize) * 12);
    }

    .grid-cols4 {
      grid-template-columns: calc(var(--buttonSize) * 10) calc(var(--buttonSize) * 10) calc(var(--buttonSize) * 10) calc(var(--buttonSize) * 10)
    }

    .grid-cols5 {
      
      grid-template-columns: calc(var(--buttonSize) * 9) calc(var(--buttonSize) * 9) calc(var(--buttonSize) * 9) calc(var(--buttonSize) * 9)  calc(var(--buttonSize) * 11)
    }


    .grid-cols3,
    .grid-cols4,
    .grid-cols5{ 
      display: grid;
      background: none;
      text-align: center;
      font-size: var(--inputSize);
      fill: var(--buttonLabel);
      border: 0px solid var(--itemBorder);
      dominant-baseline: middle;
      text-anchor: middle;
    }

    .cfgTitle {
      grid-column: 1/5;
      text-align: left;
    }

    svg {
      width: calc(var(--buttonSize) * 8);
      height: var(--buttonDbl);
    }

    rect {
      fill: var(--buttonReady);
      width: 100%;
      height: 100%;

      x: 0;
      y: 0;
      ry: 15%;
    }

    rect:active {
      fill: var(--buttonActive);
    }

    rect:hover {
      fill: var(--buttonHover);
    }

    text {
      font-size: var(--buttonSize);
      fill: var(--buttonText);
      transform: translate(50%, 50%);
      pointer-events: none;
    }

    .panel {
      padding: 0 var(--buttonSize);
      display: none;
      background-color: var(--pageBackground);
      overflow: hidden;
    }

    button {
      display: block;
      margin: var(--buttonQuart);
      padding: var(--buttonQuart);
      border: 0;
      line-height: var(--headingSize);
      cursor: pointer;
      color: var(--buttonText);
      background: var(--buttonReady);
      border-radius: var(--buttonQuart);
      font-size: var(--buttonSize);
      outline: 0
    }

    button:active {
      box-shadow: 0 0 0 var(--buttonQuart) var(--buttonActive);
      background: var(--buttonActive);
    }

    button:hover {
      background: var(--buttonHover);
    }

    button:disabled {
      cursor: default;
      background: var(--itemInactive)
    }

    .input-group {
      position: relative;
      display: flex;
      flex-wrap: nowrap;
      line-height: var(--buttonDbl);
      margin-top: var(--buttonHalf);
    }

    .input-group>label {
      display: inline-block;
      padding-right: var(--buttonHalf);
      min-width: 40%;
    }

    .input-group>input {
      width: 100%;
    }

    .input-group input,
    .input-group select {
      flex-grow: 1
    }

    input {
      height: calc(var(--inputSize) * 1.5);
      border-radius: var(--buttonQuart);
    }

    input,
    #appLog {
      font: var(--inputSize) 'Courier New';
      font-weight: bold;
      font-size: small;
      color: var(--inputText);
      background: var(--logBackground);
      min-width: calc(var(--buttonSize) * 10);
    }

    input[type="radio"],
    input[type="checkbox"],
    progress {
      accent-color: var(--buttonActive);
    }

    input[type="text"] {
      font-size: var(--inputSize);
      width: calc(var(--buttonSize) * 6);
    }

    input[type="checkbox"] {
      width: calc(var(--inputSize) * 1.5);
      height: calc(var(--inputSize) * 1.5);
      margin-top: calc(var(--buttonQuart) * -1);
    }

    input[type="radio"] {
      width: var(--inputSize);
      height: var(--inputSize);
      min-width: var(--buttonSize);
    }

    /*     input[type="number"]:not(.configItem), input[type="time"] {
        font-size: var(--buttonDbl);
        border: 1px solid var(--itemBorder);
        margin-bottom: var(--buttonQuart);
        min-width: calc(var(--buttonSize) * 7);
        text-align: center;
      } */
    input[type="number"] {
      height: var(--buttonSize);
    }

    input[type=number]::-webkit-inner-spin-button {
      opacity: 1;
    }

    #appLog {
      height: 50vh;
      width: 90%;
      border: 2px solid var(--itemBorder);
      overflow: auto;
     
    }

    select {
      border: 1px solid var(--menuBackground);
      font-size: var(--inputSize);
      outline: 0;
      border-radius: var(--buttonQuart);
      margin-top: 2px;
    }

    .selectField {
      height: calc(var(--inputSize) * 1.5);
    }

    table {
      border-collapse: collapse;
      table-layout: fixed;
      background: var(--menuBackground);
      text-align: left;
    }

    th,
    td {
      font-weight: bold;
    }

    .config-group th,
    .config-group td {
      border: 0;
      padding: var(--buttonHalf) var(--buttonHalf) 0 var(--buttonHalf);
      padding-left: var(--buttonSize);
      line-height: var(--buttonDbl);
      font-size: var(--buttonSize);
    }

    .configGroup td input[type="number"] {
      font-size: var(--buttonSize);
    }

    input.configItem[type="radio"] {
      min-width: var(--buttonSize);
    }

    input.configItem[type="number"] {
      min-width: calc(var(--buttonSize) * 3);
      width: calc(var(--buttonSize) * 3);
    }

    .svgCols {
      width: calc(var(--buttonSize) * 9);
      height: calc(var(--buttonSize) * 2.5);
      fill: var(--buttonLabel);
      font-size: calc(var(--buttonSize) * 1.5);
    }

    .svgIcon {
      width: var(--buttonDbl);
      height: var(--buttonDbl);
    }

    rect.RCon {
      fill: var(--buttonActive);
    }

    rect.RCoff {
      fill: var(--buttonReady);
    }

    .upperText {
      transform: translate(50%, 30%);
    }

    .lowerText {
      transform: translate(50%, 70%);
    }

    .midText {
      transform: translate(50%, 50%);
    }


    /*** range slider ***/

    .input-group>input[type=range] {
      min-width: calc(var(--markerSize) * 8);
    }

    input[type=range] {
      -webkit-appearance: none;
      appearance: none;
      background: transparent;
    }

    input[type=range]::-webkit-slider-runnable-track {
      -webkit-appearance: none;
      width: 100%;
      height: 2px;
      background: var(--inputBackground);
      margin-top: 2px;
    }

    input[type=range]::-webkit-slider-thumb {
      /* location of thumb relative to track */
      height: var(--smallThumbSize);
      width: var(--smallThumbSize);
      border-radius: 50%;
      background: var(--buttonReady);
      -webkit-appearance: none;
      margin-top: calc(-0.5 * var(--smallThumbSize));
    }

    input[type=range].bigThumb::-webkit-slider-thumb {
      height: var(--bigThumbSize);
      width: var(--bigThumbSize);
      margin-top: calc(-0.5 * var(--bigThumbSize));
    }

    div[name="rangeVal"] {
      /* shape & location of marker relative to thumb */
      width: calc(var(--markerSize) * 2);
      height: var(--markerSize);
      margin-top: calc(-0.5 * var(--smallThumbSize));
      line-height: var(--markerSize);
      text-align: center;
      background: var(--buttonReady);
      color: var(--buttonText);
      font-size: var(--footerSize);
      display: inline;
      position: absolute;
      border-radius: 25%;
      pointer-events: none;
    }

    div[name="rangeVal"].rvThumb {
      margin-top: calc(-0.5 * var(--bigThumbSize) - var(--buttonQuart));
    }

    div[name="rangeMin"],
    div[name="rangeMax"] {
      display: inline-block;
      padding: 0 var(--buttonQuart);
      pointer-events: none;
    }


    /* checkbox slider */

    /* Hide the default checkbox */
    .switch input[type="checkbox"] {
      display: none;
    }

    /* static part */
    .switch .slider {
      width: calc(var(--buttonSize) * 3);
      height: var(--buttonSize);
      top: calc(var(--buttonQuart) / 2);
      background: var(--itemInactive);
      position: relative;
      display: inline-block;
      border-radius: var(--buttonSize);
    }

    .switch input[type="checkbox"]:checked+.slider {
      background-color: var(--buttonActive);
    }

    /* moving part */
    .switch .slider::before {
      content: "";
      height: var(--buttonSize);
      width: var(--buttonSize);
      background: var(--inputBackground);
      position: absolute;
      left: var(--buttonQuart);
      border-radius: var(--buttonSize);
      transition: transform 0.4s;
    }

    .switch input[type="checkbox"]:checked+.slider::before {
      transform: translateX(calc(var(--buttonSize)*1.5));
    }


    .navtop {
      list-style: none;
      border: 1px solid var(--itemBorder);
      border-radius: var(--buttonQuart);
      padding: var(--buttonQuart);
      margin-top: var(--buttonHalf);
    }

    .navtop li {
      float: left;
      position: relative;
    }

    nav.menu {
      display: grid;
      flex-direction: column;
      flex-wrap: nowrap;
      min-width: calc(var(--buttonSize) * 20);
      background: var(--menuBackground);
      padding: var(--buttonHalf);
      border-radius: 0 var(--buttonQuart) var(--buttonQuart) var(--buttonQuart);
      margin-bottom: var(--buttonQuart);
      border: 1px solid var(--itemBorder);
    }

    nav.menu.buttons {
      min-width: calc(var(--buttonSize) * 25);
    }

    nav.menu.panel {
      display: none;
      min-height: calc(var(--buttonSize) * 20);
    }

    nav.menu.panel.active {
      display: block;
    }

    nav.quick-nav {
      width: var(--buttonDbl);
      height: var(--buttonDbl);
      margin: var(--buttonHalf) var(--buttonHalf) var(--buttonHalf) var(--buttonHalf);
      border: 1px solid var(--itemBorder);
      border-radius: var(--buttonQuart);
      cursor: pointer;
      font-size: calc(var(--buttonSize) * 1.5);
      padding: var(--buttonQuart) var(--buttonQuart) var(--buttonQuart) var(--buttonQuart);
      background: var(--buttonReady);
    }

    nav.quick-nav:hover {
      background: var(--buttonHover);
    }

    nav.quick-nav.active {
      box-shadow: 0 0 0 var(--buttonQuart) var(--buttonActive);
      background: var(--buttonActive);
    }

    nav#maintoolbar {
      display: flex;
      flex-wrap: nowrap;
      justify-content: flex-end;
      overflow: auto;
    }

    .nav-toggle {
      margin: 0 0 var(--buttonQuart) var(--buttonQuart);
      font-size: var(--headingSize);
      display: block;
      margin-bottom: calc(var(--buttonSize) * 3/4);
      padding-bottom: var(--buttonHalf);
      border-bottom: 1px solid var(--itemBorder);
    }

    section#main {
      display: flex;
      flex-direction: column;
    }

    section#header {
      min-width: calc(var(--buttonSize) * 20);
      background: var(--menuBackground);
      margin-bottom: 2px;
      padding: 1px 1px;
      display: flex;
      flex-wrap: wrap;
      border-radius: 2px;
      justify-content: space-between;
    }

    section#title {
      display: flex;
    }

    section#footer {
      /*position: fixed; */
      bottom: 0;
      width: 97%;
      min-width: calc(var(--buttonSize) * 20);
      background: var(--menuBackground);
      margin-top: 20px;
      padding: var(--buttonQuart) var(--buttonHalf);
      display: flex;
      flex-wrap: wrap;
      border-radius: var(--buttonQuart) var(--buttonQuart) 0 0;
      justify-content: space-between;
      font-size: var(--footerSize);
      z-index: 4;
      border-top: 1px solid var(--itemBorder);
      border-left: 1px solid var(--itemBorder);
      border-right: 1px solid var(--itemBorder);
      border-bottom: 1px solid var(--itemBorder);;
      text-align: center;
    }

    section#scale-section {
      position: relative;
      bottom: 0;
      width: 90%;
      min-width: calc(var(--buttonSize) * 20);
      background: var(--menuBackground);
      margin-top: 0px;
      padding: var(--buttonQuart) var(--buttonHalf);
      display: flex;

      flex-wrap: wrap;
      border-radius: var(--buttonQuart) var(--buttonQuart) 0 0;
      justify-content: space-between;

      z-index: 4;
      border-top: 1px solid var(--itemBorder);
      border-left: 1px solid var(--itemBorder);
      border-right: 1px solid var(--itemBorder);
      border-bottom: 1px solid var(--itemBorder);
      ;
      text-align: center;
    }

    section#env-section {
      display: flex;
      flex-direction: row;
      position: relative;
      bottom: 0;
      width: 90%;
      min-width: calc(var(--buttonSize) * 20);
      background: var(--menuBackground);
      margin-top: 0px;
      padding: var(--buttonQuart) var(--buttonHalf);
      display: flex;

      flex-wrap: wrap;
      border-radius: var(--buttonQuart) var(--buttonQuart) 0 0;
      justify-content: space-between;

      z-index: 4;
      border-top: 1px solid var(--itemBorder);
      border-left: 1px solid var(--itemBorder);
      border-right: 1px solid var(--itemBorder);
      border-bottom: 1px solid var(--itemBorder);
      ;
      text-align: center;
    }

    section#buttons {
      display: flex;
      flex-wrap: nowrap;
      justify-content: center;
    }

    #foot-spacer {
      height: calc(var(--buttonSize) * 4);
    }

    .info-group {
      position: relative;
      margin: var(--buttonQuart) 0;
    }

    .info {
      margin-top: 2px;
    }

    .info-group label {
      color: var(--itemInactive);
    }

    .menu-action {
      display: none;
    }

    .menu-action+label+div {
      padding: var(--buttonHalf) 0 0 0;
      margin: var(--buttonQuart) 0 0 0;
      border-top: 1px solid var(--itemBorder);
    }

    .menu-action:not(:checked)+label+div {
      display: none;
    }

    .sep {
      border: 1px solid var(--itemBorder);
      height: var(--buttonDbl);
      margin: var(--buttonQuart) var(--buttonQuart) 0 var(--buttonQuart);
    }

    .vsep {
      border: 1px solid var(--itemBorder);
      margin: var(--buttonHalf) 2px;
    }

    #menu-top.menu-floating nav.menu.panel {
      border-radius: 0 var(--buttonQuart) var(--buttonQuart) var(--buttonQuart);
    }

    #menu-top.menu-pinned nav.menu.panel {
      border-radius: var(--buttonQuart) var(--buttonQuart) var(--buttonQuart);
      height: 110%;
      left: -1px;
      position: relative;
    }

    #menu-container {
      position: relative;
      min-width: calc(var(--buttonSize) * 4);
      min-height: calc(var(--buttonSize) * 20);
      border-radius: var(--buttonQuart);
      left: var(--buttonQuart);
      top: var(--buttonQuart);
    }

    #menu-container.menu-floating {
      display: table;
    }

    #menu-container.menu-pinned {
      display: flex;
    }

    #menu-top {
      display: inline-grid;
    }

    #menu-top.menu-floating {
      position: absolute;
      left: calc(var(--buttonSize) * 4);
      z-index: 2;
    }

    #menu-top.menu-pinned {
      position: initial;
      left: initial;
      float: left;
      z-index: 4;
      border-left: none;
    }

    #menu-selector {
      z-index: 4;
      background: var(--menuBackground);
      width: calc(var(--buttonSize) * 4);
    }

    #menu-selector.menu-floating {
      position: absolute;
    }

    #menu-selector.menu-pinned {
      position: relative;
      float: left;
      height: 100%;
      border-right: none;
      z-index: 5;
    }

    .menu-floating.menu-open {
      border-radius: var(--buttonQuart) 0 0 var(--buttonQuart);
      border: 1px solid var(--itemBorder);
      border-right: none;
    }

    .menu-floating.menu-closed {
      border-radius: var(--buttonQuart);
      border: 1px solid var(--itemBorder);
    }

    .menu-pinned.menu-open {
      border-radius: var(--buttonQuart) 0 0 var(--buttonQuart);
      border: 1px solid var(--itemBorder);
    }

    .menu-pinnded.menu-closed {
      border-radius: var(--buttonQuart);
      border: 1px solid var(--itemBorder);
    }

    .pin-menu {
      width: calc(var(--buttonSize) * 3/2);
      height: calc(var(--buttonSize) * 3/2);
      float: right;
      cursor: pointer;
    }

    .displayonly {
      pointer-events: none;
    }

    .blinking {
      animation: blinker 1.5s linear infinite;
    }

    @keyframes blinker {
      50% {
        opacity: .4;
      }
    }

    figure {
      padding: 0px;
      margin: 0;
      width: 100%;
      height: auto;
      margin-block-start: 0;
      margin-block-end: 0;
      margin-inline-start: 0;
      margin-inline-end: 0;
    }

    .image-container {
      position: relative;
    }

    figure img {
      display: block;
      width: 100%;
      height: 100%;
      border-radius: var(--buttonQuart);
    }

    #content {
      display: flex;
      flex-wrap: wrap;
      align-items: stretch
    }

    #sidebar {
      margin: 0px;
      padding: 0px;
      width: 100%;
    }

    @media (min-width: 50rem) and (orientation:landscape) {
      #content {
        display: flex;
        flex-wrap: nowrap;
        align-items: stretch
      }

      #sidebar {
        width: auto;
      }
    }

    #recording-indicator {
      display: inline-block;
      width: calc(var(--buttonSize) * 3/4);
      height: calc(var(--buttonSize) * 3/4);
      padding: var(--buttonQuart);
      margin: var(--buttonHalf);
      background: var(--buttonReady);
      border-radius: var(--buttonSize);
      border: 2px solid var(--itemBorder);
    }

    #stream-container {
      margin: var(--buttonQuart) var(--buttonHalf);
      border: 1px solid var(--itemBorder);
    }

    .streamSize {
      position: absolute;
      top: var(--buttonQuart);
      background: var(--buttonReady);
      width: var(--buttonSize);
      height: var(--buttonSize);
      border-radius: calc(var(--buttonSize) * 6);
      color: var(--buttonText);
      text-align: center;
      line-height: var(--buttonSize);
      cursor: pointer;
      text-decoration: none;
      z-Index: 1;
    }

    .RCcontrolFmt {
      position: absolute;
      background: var(--buttonReady);
      width: var(--buttonDbl);
      height: var(--buttonDbl);
      border-radius: calc(var(--buttonSize) * 6);
      color: var(--buttonText);
      text-align: center;
      line-height: var(--buttonSize);
      cursor: pointer;
      text-decoration: none;
      dominant-baseline: middle;
      text-anchor: middle;
      z-Index: 1;
    }

    .RCbuttonFmt {
      left: 1px;
      top: 1px;
    }

    .RCmotorFmt {
      background: transparent;
      left: -56px;
      bottom: 72px;
    }

    .RClightsFmt {
      left: 160px;
      bottom: 8px;
    }

    .RCsteerFmt {
      background: transparent;
      right: 140px;
      bottom: 4px;
    }

    fieldset {
      margin: 0px;
    }
  </style>
</head>

<body>
  <div style="float:inline">
    <h1>
      <div id="stationName" class="displayonly" style="display:inline;"></div>
    </h1>
  </div>
  <div style="float:inline">
    <h3 style="float:inline"> Smart Birdstation with XIAO_ESP32S3, FW: <div id="fw_version" class="info displayonly"
        style="display: inline">&nbsp;</div>
    </h3>
  </div>
  <div style="float:inline">
    <h4>StationsID: <div id="boxID" class="displayonly"
        style="display:inline; pointer-events:auto; background-color: #a1d881;"> </div>
        <br>
      <label title="'IP-ADR'" for="nonAPIP" style="margin-left: 26px"> IP-Adr: </label>
      <div id="nonAPIP" class="displayonly" style="display:inline;"></div>
      <div id="connectStateText" class="displayonly" style="display:inline;"></div>
    </h4>
  </div>
  <fieldset id="env-section" style="display: flex; flex-wrap: nowrap; justify-content: space-around;">
    <legend>Sensoren Werte</legend>
    <div class="info-group center">
      <label for="sensor_scale">Waage</label>
      <div id="sensor_scale" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="sensor_temp">Temperatur</label>
      <div id="sensor_temp" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="sensor_hum">Relative Feuchte</label>
      <div id="sensor_hum" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="sensor_pressure">Luftdruck</label>
      <div id="sensor_pressure" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="camera_daylight">Helligkeit</label>
      <div id="camera_daylight" class="info displayonly">&nbsp;</div>
    </div>
  </fieldset>
  <fieldset id="selectModus" style="margin: 1em 5em 0em 0em;">
    <legend>Wähle Stationsmodus</legend>
    <div>

      <input class="local" id="statmod_setup" type="radio" name="statMod" value="0" checked>
      <label title="Einrichtung" for="statmod_setup">Einrichtung</label>

      <input class="local" id="statmod_maintainance" type="radio" name="statMod" value="1">
      <label title="Wartungsmodus" for="statmod_maintainance">&nbsp;Wartung</label>

      <input class="local" id="statmod_normal" type="radio" name="statMod" value="2">
      <label title="Normalbetrieb" for="statmod_normal">&nbsp;Normalbetrieb mit Daten senden</label>

    </div>
  </fieldset>
  <fieldset id="settingsPage" class="hidden">
    <legend>Stationskonfiguration</legend>
    <div class="tab" id="settingsTABS">
      <ul class="navtop">
        <button id="editScaleBtn" name="editScale"  class="tablinks" >➤&nbsp;Waage<br>einrichten </button>
        <button class="local" id="forceStream">➤&nbsp;Test<br>Kamera Video</button>
        <a href="/web?SETUP.htm"><button class="tablinks">➤&nbsp;Netzwerk<br>(Wifi) einrichten</button></a>
        <button id="editStationIDBtn" name="editStationID" class="tablinks">➤&nbsp;Stations-<br>ID ändern</button>
        <button id="editStationTimingBtn" name="editStationTiming" class="tablinks">➤&nbsp;Stations-<br>Timing ändern</button>

      </ul>
    </div>
  
    <div id="editStationID" class="tabcontent">
      <div id="setboxidBox" style="background: #7d3636; border:solid; margin: 1em 5em; ">Stations ID Setzten
        <div class="info-group ">
          <label for="boxid-edit">Neue StationsID</label>
          <input type="text" id="boxid-edit" name="boxid-edit" maxlength="36"
            style="min-width: calc(var(--buttonSize) * 21);" placeholder="">
          <button id="boxid-edit-btn">➤&nbsp;StationsID ändern</button>
        </div>
      </div>
    </div>
    <div id="editScale" class="tabcontent">
      <div id="scale_setup" style="background: #7d3636; border:solid ; margin: 1em 5em;">
        <label title="Calibration Status" for="scaleIsCalibrated" style="font-weight: bold;">Waage ist kalibriert? :  </label>
        <div id="scaleIsCalibrated" class="displayonly" style="display:inline;"></div>
        <br>
        <br>
    
        <div class="info-group center">
          <button id="scale_command_calibrating_start">➤&nbsp;Start Kalibrierung (Stop der Vogelerkennung)</button>
        </div>
        <div class="info-group center">
          <button id="scale_command_set_zero">➤&nbsp;Setze Nullpunkt, (Der Balken muss leer sein)</button>
        </div>
        <div class="info-group center">
          <label for="scale_calibration_weight">Kalibriergewicht</label>
          <input type="text" id="scale_calibration_weight" name="scale_calibration_weight" maxlength="3"
            style="min-width: 0 !important; " placeholder="500">
        </div>
  
        <div class="info-group center">
          <button id="scale_command_set_weight">➤&nbsp; Kalibriere mit dem angehängten Gewicht</button>
        </div>
        <br>
        <div class="info-group center">
          <label for="weightThreshold">Mindestgewicht für Vogelerkennung (in Gramm)</label>
          <input type="text" id="weightThreshold" name="weightThreshold" maxlength="3" style="min-width: 0 !important; "
            placeholder="5">
        </div>
        <div class="info-group center">
          <button id="scale_command_calibrating_done">➤&nbsp;Werte speichern (Der Balken muss wieder leer sein) </button>
        </div>
      </div>
    </div>
    <div id="editStationTiming" class="tabcontent">
      <div id="editStationTimingBox" style="background: #7d3636; border:solid ; margin: 1em 5em;">
        <div class="info-group center">
          <label for="environmentTimeDeltaInMinutes">Umgebungdaten senden (in Minuten)</label>
          <input type="text" id="environmentTimeDeltaInMinutes" name="environmentTimeDeltaInMinutes" maxlength="3"
            style="min-width: 0 !important; " placeholder="15">
        </div>
        <div class="info-group center">
          <label for="minimumTimeBetweenBirds">Mindestzeit zwischen 2 Vögeln (in Sekunden)</label>
          <input type="text" id="minimumTimeBetweenBirds" name="minimumTimeBetweenBirds" maxlength="3"
            style="min-width: 0 !important; " placeholder="5">
        </div>
        <div class="info-group center">
          <label for="minimumBirdStayToKeepRecords">Mindestzeit die ein Vogel muss da sein muss (in Sekunden)</label>
          <input type="text" id="minimumBirdStayToKeepRecords" name="minimumBirdStayToKeepRecords" maxlength="2"
            style="min-width: 0 !important; " placeholder="6">
        </div>
        <div class="info-group center">
          <label for="maximumBirdStayForRecording">Maximal Dauer eines Videos (in Sekunden)</label>
          <input type="text" id="maximumBirdStayForRecording" name="maximumBirdStayForRecording" maxlength="30"
            style="min-width: 0 !important; " placeholder="30">
        </div>
        <div class="info-group center">
          <button id="station_timing_command_edit_done">➤&nbsp;Werte speichern</button>
        </div>
      </div>
    </div>
  </fieldset>
  <br />

  <figure>
    <div id="stream-container" class="image-container hidden">
      <div class="streamSize" id="closeStream" title="Close screen">×</div>
      <div class="streamSize" id="rotate" title="Rotate screen">@</div>
      <div class="streamSize" id="actualSize" title="Actual size">-</div>
      <div class="streamSize" id="maxFit" title="Fit to browser">#</div>
      <div class="streamSize" id="fullAspect" title="Full screen with aspect">&curren;</div>
      <div class="streamSize" id="fullSize" title="Full screen">&rect;</div>
      <div class="streamSize" id="saveImage" title="Download screenshot">v</div>

      <img id="stream" src="" crossorigin>
    </div>
  </figure>
  <div class="switch">
    <input id="expertMode" type="checkbox">Experten Modus
    <label title="Erweiterte Einstellungen" class="slider" for="expertMode"></label>
  </div>
  <div id="expertPage" style="display:none">
    <label title="Status:" for="lastStateText" style="margin-left: 60px"> Momentaner Zustand: </label>
    <div id="lastStateText" class="displayonly" style="display:inline;"></div>
    <div class="tab" id="mainTABS">
      <ul class="navtop">
        <button class="tablinks camTab active" name="mainPage">Camera</button>
        <!--button class="tablinks" name="sensorPage">Sensoren</button-->
        <button class="tablinks" name="ShowLog">Show Log</button>
        <button class="tablinks" name="EditConfig">Edit Config</button>
        <!-- a href="/web?OTA.htm"><button class="tablinks">OTA Upload</button></a -->
        <!--a href="/web?SETUP.htm"><button class="tablinks">SETUP WIFI</button></a -->
        <a href="/web?OTA.htm"><button class="tablinks">OTA Upload</button></a>
        <!--a href="/web?SETUP.htm"><button class="tablinks">SETUP WIFI</button></a-->
      </ul>
      <section id="main">
        <nav id="maintoolbar">
          <ul class="navtop">
            <li><span id="recording-indicator" style="float: right; display: none;"></span></li>
            <li><button id="forceRecord" style="float:right;">➤&nbsp;Simuliere Vogel</button></li>
            <li>
              <div class="sep"></div>
            </li>
            <li><button id="forceStreamExp" class="local" style="float:right;">➤&nbsp;Video</button></li>
            <li><button id="get-still" class="local" style="float:right;">Foto</button></li>
            <li>
              <div class="sep"></div>
            </li>
            <li><button id="forcePlayback" class="local" style="float:right;" disabled="disabled"
                title="Select a video in 'Playback & File Transfers' to activate playback.">➤&nbsp;Start
                Playback</button></li>
          </ul>
        </nav>
      </section>
    </div>

    <div id="mainPage" class="tabcontent" style="display:block">
      <div id="content">
        <div id="mainPageIcons">
          <div id="sidebar">
            <div id="menu-container" class="menu-pinned">
              <nav id="menu-selector" class="menu-pinned menu-closed">
                <nav class="quick-nav" id="camControl" name="camera-control">📷</nav>
                <nav class="quick-nav" id="motionRec" name="motion-record">👀</nav>
                <nav class="quick-nav" id="fileControl" name="playback-transfers">🎥</nav>
                <nav class="quick-nav" id="picSettings" name="picture-settings">📺</nav>
                <nav class="quick-nav" id="accSettings" name="access-settings">🔧</nav>
              </nav>
              <div id="menu-top" class="menu-pinned">
                <nav class="menu panel" id="camera-control">
                  <input type="checkbox" id="control-cb" class="menu-action" checked="checked">
                  <div class="pin-menu" title="Pin / unpin menu">📌</div>
                  <label for="control-cb" class="nav-toggle">📷&nbsp;&nbsp;Camera Control&nbsp;&nbsp;</label>
                  <div class='addButtons'></div>
                  <div>
                    <div class="input-group" id="framesize-group">
                      <label for="framesize">Resolution</label>
                      <select id="framesize" class="selectField">
                        <option class="OV5640 hidden" value="21">QSXGA(2560x1920)</option>
                        <option class="OV5640 hidden" value="20">P_FHD(1080x1920)</option>
                        <option class="OV5640 hidden" value="19">WQXGA(2560x1600)</option>
                        <option class="OV5640 hidden" value="18">QHD(2560x1440)</option>
                        <option class="OV3660 OV5640 hidden" value="17">QXGA(2048x1564)</option>
                        <option class="OV3660 hidden" value="16">P_3MP(864x1564)</option>
                        <option class="OV3660 OV5640 hidden" value="15">P_HD(720x1280)</option>
                        <option class="OV3660 OV5640 hidden" value="14">FHD(1920x1080)</option>
                        <option value="13">UXGA(1600x1200)</option>
                        <option value="12">SXGA(1280x1024)</option>
                        <option value="11">HD(1280x720)</option>
                        <option value="10">XGA(1024x768)</option>
                        <option value="9" selected="selected">SVGA(800x600)</option>
                        <option value="8">VGA(640x480)</option>
                        <option value="7">HVGA(480x320)</option>
                        <option value="6">CIF(400x296)</option>
                        <option value="5">QVGA(320x240)</option>
                        <option value="4">240x240</option>
                        <option value="3">HQVGA(240x176)</option>
                        <option value="2">QCIF(176x144)</option>
                        <option value="1">QQVGA(160x120)</option>
                        <option value="0">96x96</option>
                      </select>
                    </div>
                  </div>
                  <div class="input-group" id="fps-group">
                    <label for="fps">FPS</label>
                    <input title="Set camera required frames per second" type="range" id="fps" min="1" max="30"
                      value="10">
                  </div>
                  <div class="input-group" id="quality-group">
                    <label for="quality">Quality</label>
                    <input title="Set the recording quality" type="range" id="quality" min="4" max="63" value="10">
                  </div>
                  <div class="input-group" id="micGain-group">
                    <label for="micGain">Microphone Gain</label>
                    <input title="Set microphone gain" type="range" id="micGain" min="0" max="10" value="0">
                  </div>
                  <div class="input-group" id="CamTilt-group">
                    <label for="camTilt">Camera Tilt</label>
                    <input title="Set camera tilt angle" type="range" id="camTilt" min="0" max="180" value="90">
                  </div>
                  <div class="input-group" id="CamPan-group">
                    <label for="camPan">Camera Pan</label>
                    <input title="Set camera pan angle" type="range" id="camPan" min="0" max="180" value="90">
                  </div>
                  <div class="input-group" id="lamp-group">
                    <label for="lamp">Lamp</label>
                    <input title="Control onboard lamp led brightness" type="range" id="lampLevel" min="0" max="15"
                      value="0">
                  </div>
              </div>
              </nav>
              <nav class="menu panel" id="picture-settings">
                <input type="checkbox" id="settings-cb" class="menu-action">
                <div class="pin-menu" title="Pin / unpin menu">📌</div>
                <label for="settings-cb" class="nav-toggle">📺&nbsp;&nbsp;Bildeinstellungen &nbsp;&nbsp;</label>
                <div class='addButtons'></div>
                <div>
                  <div class="input-group" id="xclk-group">
                    <label for="set-xclk">Clock MHz</label>
                    <div class="text">
                      <input id="xclkMhz" title="Set camera clock speed in MHz" type="number" minlength="1"
                        maxlength="2" size="2" value="20">
                    </div>
                  </div>
                  <div class="input-group" id="brightness-group">
                    <label for="brightness">Helligkeit</label>
                    <input type="range" id="brightness" min="-2" max="2" value="0">
                  </div>
                  <div class="input-group" id="contrast-group">
                    <label for="contrast">Kontrast</label>
                    <input type="range" id="contrast" min="-2" max="2" value="0">
                  </div>
                  <div class="input-group" id="saturation-group">
                    <label for="saturation">Farbintensität</label>
                    <input type="range" id="saturation" min="-2" max="2" value="0">
                  </div>
                  <div class="OV3660 OV5640 hidden">
                    <div class="input-group" id="sharpness-group">
                      <label for="sharpness">Schärfe</label>
                      <input type="range" id="sharpness" min="-3" max="3" value="0">
                    </div>
                    <div class="input-group" id="denoise-group">
                      <label for="denoise">Entrauschen</label>
                      <div name="rangeMin">Auto</div>
                      <input type="range" id="denoise" min="0" max="8" value="0">
                    </div>
                  </div>
                  <div class="input-group hidden" id="special_effect-group">
                    <label for="special_effect">Special Effect</label>
                    <select id="special_effect" class="selectField">
                      <option value="0" selected="selected">No Effect</option>
                      <option value="1">Negative</option>
                      <option value="2">Grayscale</option>
                      <option value="3">Red Tint</option>
                      <option value="4">Green Tint</option>
                      <option value="5">Blue Tint</option>
                      <option value="6">Sepia</option>
                    </select>
                  </div>
                  <div class="input-group" id="awb-group">
                    <label for="awb">Automatischer Weißabgleich</label>
                    <div class="switch">
                      <input id="awb" type="checkbox" checked="checked">
                      <label class="slider" for="awb"></label>
                    </div>
                  </div>
                  <div class="input-group" id="awb_gain-group">
                    <label for="awb_gain" id="awbg_lab">Weißabgleich Umgebung</label>
                    <div class="switch">
                      <input id="awb_gain" type="checkbox" checked="checked">
                      <label class="slider" for="awb_gain"></label>
                    </div>
                  </div>
                  <div class="input-group" id="wb_mode-group">
                    <label for="wb_mode">Umgebungs Auswahl</label>
                    <select id="wb_mode" class="selectField">
                      <option value="0" selected="selected">Auto</option>
                      <option value="1">Sunny</option>
                      <option value="2">Cloudy</option>
                      <option value="3">Office</option>
                      <option value="4">Home</option>
                    </select>
                  </div>
                  <div class="input-group" id="aec-group">
                    <label for="aec">Automatische Belichtung</label>
                    <div class="switch">
                      <input id="aec" type="checkbox" checked="checked">
                      <label class="slider" for="aec"></label>
                    </div>
                  </div>
                  <div class="input-group" id="aec_value-group">
                    <label for="aec_value">Manuelle Belichtung</label>
                    <input type="range" id="aec_value" min="0" max="1200" value="204">
                  </div>
                  <div class="input-group" id="ae_level-group">
                    <label for="ae_level">Belichtungs Level</label>
                    <input type="range" id="ae_level" min="-2" max="2" value="0">
                  </div>
                  <div class="input-group" id="aec2-group">
                    <label for="aec2" id="aec2_lab">RGB Nachbearbeitung</label>
                    <div class="switch">
                      <input id="aec2" type="checkbox" checked="checked">
                      <label class="slider" for="aec2"></label>
                    </div>
                  </div>
                  <div class="input-group" id="dcw-group">
                    <label for="dcw" id="dcw_lab">Bildskalierung</label>
                    <div class="switch">
                      <input id="dcw" type="checkbox" checked="checked">
                      <label class="slider" for="dcw"></label>
                    </div>
                  </div>
                  <div class="input-group" id="agc-group">
                    <label for="agc">Automtische Helligkeit ein</label>
                    <div class="switch">
                      <input id="agc" type="checkbox" checked="checked">
                      <label class="slider" for="agc"></label>
                    </div>
                  </div>
                  <div class="input-group hidden" id="agc_gain-group">
                    <label for="agc_gain">Manueller Helligkeitswert</label>
                    <div name="rangeMin">1x</div>
                    <input type="range" id="agc_gain" min="0" max="30" value="5">
                    <div name="rangeMax">31x</div>
                  </div>
                  <div class="input-group" id="gainceiling-group">
                    <label for="gainceiling">Nachtaufnahme Wert</label>
                    <div name="rangeMin">2x</div>
                    <input type="range" id="gainceiling" min="0" max="6" value="0">
                    <div name="rangeMax">128x</div>
                  </div>
                  <div class="input-group" id="lenc-group">
                    <label for="lenc">Linsenkorrektur</label>
                    <div class="switch">
                      <input id="lenc" type="checkbox" checked="checked">
                      <label class="slider" for="lenc"></label>
                    </div>
                  </div>
                  <div class="input-group" id="hmirror-group">
                    <label for="hmirror">Horizontal Spiegeln</label>
                    <div class="switch">
                      <input id="hmirror" type="checkbox" checked="checked">
                      <label class="slider" for="hmirror"></label>
                    </div>
                  </div>
                  <div class="input-group" id="vflip-group">
                    <label for="vflip">Vertikal Spiegeln</label>
                    <div class="switch">
                      <input id="vflip" type="checkbox" checked="checked">
                      <label class="slider" for="vflip"></label>
                    </div>
                  </div>
                  <div class="input-group " id="colorbar-group">
                    <label for="colorbar">Nur Farbbalken</label>
                    <div class="switch">
                      <input id="colorbar" type="checkbox">
                      <label class="slider" for="colorbar"></label>
                    </div>
                  </div>
                  <div class="input-group" id="bpc-group">
                    <label for="bpc">Schwarzwert Korrektur</label>
                    <div class="switch">
                      <input id="bpc" type="checkbox" checked="checked">
                      <label class="slider" for="bpc"></label>
                    </div>
                  </div>
                  <div class="input-group" id="wpc-group">
                    <label for="wpc">Weißwert Korrektur</label>
                    <div class="switch">
                      <input id="wpc" type="checkbox" checked="checked">
                      <label class="slider" for="wpc"></label>
                    </div>
                  </div>
                  <div class="input-group" id="raw_gma-group">
                    <label for="raw_gma">Gamma Korrektur</label>
                    <div class="switch">
                      <input id="raw_gma" type="checkbox" checked="checked">
                      <label class="slider" for="raw_gma"></label>
                    </div>
                  </div>
                </div>
                <br><br>
              </nav>
              <nav class="menu panel" id="motion-record">
                <input type="checkbox" id="motion-cb" class="menu-action">
                <div class="pin-menu" title="Pin / unpin menu">📌</div>
                <label for="motion-cb" class="nav-toggle">👀&nbsp;&nbsp;Bewegungserkennung & Aufnahme&nbsp;&nbsp;</label>
                <div class='addButtons'></div>
                <div>
                  <div class="input-group" id="motion-group">
                    <label for="enableMotion">Motion Detect</label>
                    <div class="switch">
                      <input id="enableMotion" type="checkbox">
                      <label title="Enable/disable motion detection" class="slider" for="enableMotion"></label>
                    </div>
                  </div>
                  <div class="input-group" id="motion-group">
                    <label for="enableDayNightDetection">Tag / Nacht Erkennung</label>
                    <div class="switch">
                      <input id="enableDayNightDetection" type="checkbox">
                      <label title="Enable/disable Day / Night detection" class="slider"
                        for="enableDayNightDetection"></label>
                    </div>
                  </div>
                  <div class="input-group" id="motion-group">
                    <label for="motion">Empfindlichkeit</label>
                    <input title="Set motion detection sensitivity" type="range" id="motionVal" min="1" max="10"
                      value="7">
                  </div>
                  <div class="input-group" id="minf-group">
                    <label for="minf">Mindestzeit in s</label>
                    <input title="Minimum number of seconds to be captured or the file is deleted" type="range" id="minf"
                      min="0" max="20" value="5">
                  </div>
                  <div class="input-group" id="record-group">
                    <label for="record">Aufname bei Erkennung</label>
                    <div class="switch">
                      <input id="record" type="checkbox">
                      <label title="Enable recording on motion detection" class="slider" for="record"></label>
                    </div>
                  </div>
                  <div class="input-group" id="dbgMotion-group">
                    <label for="dbgMotion">Zeige Erkennung in Video</label>
                    <div class="switch">
                      <input id="dbgMotion" type="checkbox">
                      <label title="Display detected camera motion" class="slider" for="dbgMotion"></label>
                    </div>
                  </div>
                  <div class="input-group" id="lswitch-group">
                    <label for="lswitch">Helligkeitswert für Tag/Nacht Erk.</label>
                    <input title="Set night switch sensitivity" type="range" id="lswitch" min="0" max="100" value="10">
                  </div>
                  <div class="vsep"></div>
                  <div class="input-group" id="tlapse-group">
                    <label for="timeLapseOn">Time Lapse</label>
                    <div class="switch">
                      <input id="timeLapseOn" type="checkbox">
                      <label title="Enable time lapse recording" class="slider" for="timeLapseOn"></label>
                    </div>
                  </div>
                </div>
              </nav>
              <nav class="menu panel" id="playback-transfers">
                <input type="checkbox" id="files-cb" class="menu-action">
                <div class="pin-menu" title="Pin / unpin menu">📌</div>
                <label for="files-cb" class="nav-toggle">🎥&nbsp;&nbsp;Playback & File Transfers&nbsp;&nbsp;</label>
                <div class='addButtons'></div>
                <div>
                  <div class="input-group" id="sfiles-group" style="display: grid;">
                    <label for="sfiles">Select folder / file</label>
                    <select title="Select sd card file or folder" id="sfile" size="12">
                      <option value="/~reset" selected="selected">-- Wähle --</option>
                      <option value="/">Zeige Verzeichnisse</option>
                      <option value="/~current">Dateien von heute</option>
                      <option value="/~previous">Dateien von gestern</option>
                    </select>
                  </div>
                  <div>
                    <progress id="progressBar" value='0' max='100' class="info"></progress>%
                  </div>
                  <br>
                  <section id="buttons">
                    <button class="local" title="Download selected file from SD card" id="download" style="float:right"
                      value="1">Download</button>
                    <button class="local" title="Upload selected file/folder to Fileserver" id="upload"
                      style="float:left" value="1">File Upload</button>
                    <button class="local" title="Delete selected file/folder from SD card" id="delete"
                      style="float:right" value="1">Delete</button>
                  </section>
                  <!--
                  <div class="input-group" id="auth-group">
                    <label for="useFtps">Use FTPS</label>
                    <div class="switch">
                      <input id="useFtps" type="checkbox">
                      <label title="Use FTPS instead of FTP" class="slider" for="useFtps"></label>
                    </div>
                  </div>
  -->
                  <div class="input-group" id="autoUpload-group">
                    <label for="autoUpload">Auto upload</label>
                    <div class="switch">
                      <input id="autoUpload" type="checkbox">
                      <label title="Automatic upload to file server on file creation" class="slider"
                        for="autoUpload"></label>
                    </div>
                  </div>
                  <div class="input-group" id="deleteAfter-group">
                    <label for="deleteAfter">Auto SD Delete</label>
                    <div class="switch">
                      <input id="deleteAfter" type="checkbox">
                      <label title="Automatic deletion on SD after file server upload" class="slider"
                        for="deleteAfter"></label>
                    </div>
                  </div>
                </div>
                <br><br>
              </nav>
              <nav class="menu panel" id="access-settings">
                <input type="checkbox" id="other-cb" class="menu-action">
                <div class="pin-menu" title="Pin / unpin menu">📌</div>
                <label for="other-cb" class="nav-toggle">🔧&nbsp;&nbsp;Access Settings&nbsp;&nbsp;</label>
                <div class='addButtons'></div>
                <div>
                  <div class="subheader">Network settings</div>
                  <div class="input-group" id="wifi-group">
                    <label for="hostName">Host Name</label>
                    <input id="hostName" name="hostName" length=32 placeholder="Host name">
                  </div>
                  <div class="input-group" id="wifi-group">
                    <label for="ST_SSID">SSID</label>
                    <input id="ST_SSID" name="ST_SSID" length=32 placeholder="Router SSID">
                  </div>
                  <div class="input-group" id="wifi-group">
                    <label for="ST_Pass">Password</label>
                    <input id="ST_Pass" name="ST_Pass" length=64 placeholder="Router password">
                  </div>
                  <div class="input-group">
                    <label for="extIP">External&nbsp;IP</label>
                    <div id="extIP" class="displayonly">&nbsp;</div>
                  </div>
                  <br>
                  <div class="subheader">Clock settings</div>
                  <div class="input-group" id="time-group">
                    <label for="timezone">Zeitzone</label>
                    <input id="timezone" name="timezone" length=64 placeholder="Time zone string">
                  </div>
                  <div class="input-group" id="time-group">
                    <label for="timezoneSel">Time zone select</label>
                    <select id="timezoneSel" name="timezoneSel" class="selectField">
                      <option value="" selected>&nbsp;-- Select --</option>
                      <option value="EET-2EEST-3,M3.5.0/03:00:00,M10.5.0/04:00:00">Europe/Athens</option>
                      <option value="GMT0BST,M3.5.0/1,M10.5.0">Europe/Belfast</option>
                      <option value="CET-1CEST,M3.5.0,M10.5.0/3">Europe/Berlin</option>
                      <option value="GMT0BST,M3.5.0/1,M10.5.0">Europe/London</option>
                      <option value="CET-1CEST,M3.5.0,M10.5.0/3">Europe/Paris</option>
                      <option value="CET-1CEST,M3.5.0,M10.5.0/3">Europe/Rome</option>
                      <option value="CET-1CEST,M3.5.0,M10.5.0/3">Europe/Zurich</option>
                      <option value="<-12>12">GMT-12:00</option>
                      <option value="<-11>11">GMT-11:00</option>
                      <option value="<-10>10">GMT-10:00</option>
                      <option value="<-09>9">GMT-9:00</option>
                      <option value="<-08>8">GMT-8:00</option>
                      <option value="<-07>7">GMT-7:00</option>
                      <option value="<-06>6">GMT-6:00</option>
                      <option value="<-05>5">GMT-5:00</option>
                      <option value="<-04>4">GMT-4:00</option>
                      <option value="<-03>3">GMT-3:00</option>
                      <option value="<-02>2">GMT-2:00</option>
                      <option value="<-01>1">GMT-1:00</option>
                      <option value="GMT0">GMT+0:00</option>
                      <option value="<+01>-1">GMT+1:00</option>
                      <option value="<+02>-2">GMT+2:00</option>
                      <option value="<+03>-3">GMT+3:00</option>
                      <option value="<+04>-4">GMT+4:00</option>
                      <option value="<+05>-5">GMT+5:00</option>
                      <option value="<+06>-6">GMT+6:00</option>
                      <option value="<+07>-7">GMT+7:00</option>
                      <option value="<+08>-8">GMT+8:00</option>
                      <option value="<+09>-9">GMT+9:00</option>
                      <option value="<+10>-10">GMT+10:00</option>
                      <option value="<+11>-11">GMT+11:00</option>
                      <option value="<+12>-12">GMT+12:00</option>
                    </select>
                  </div>
                  <br>
                  <div class="subheader">FTP / HTTPS settings</div>
                  <div class="input-group" id="ftp-group">
                    <label for="fsServer">File Server</label>
                    <input id="fsServer" name="fsServer" length=32 placeholder="File server name">
                  </div>
                  <div class="input-group" id="ftp-group">
                    <label for="fsPort">FS port</label>
                    <input id="fsPort" name="fsPport" length=6 placeholder="File server port">
                  </div>
                  <div class="input-group" id="ftp-group">
                    <label for="ftpUser">FTP user name</label>
                    <input id="ftpUser" name="ftpUser" length=32 placeholder="FTP user name">
                  </div>
                  <div class="input-group" id="ftp-group">
                    <label for="FS_Pass">FS password</label>
                    <input id="FS_Pass" name="FS_Pass" length=32 placeholder="File server password">
                  </div>
                  <div class="input-group" id="ftp-group">
                    <label for="fsWd">FS root dir</label>
                    <input id="fsWd" name="fsWd" length=64 placeholder="Working directory path">
                  </div>

                  <!--div class="input-group" id="ftp-group" style="display: hidden;" style="display: none;" >
                    <label for="fsUse">Upload method:</label>FTP&nbsp;
                    <div class="switch">
                      <input id="fsUse" type="checkbox">
                      <label title="Upload file using FTP or HFS" class="slider" for="fsUse"></label>
                    </div>&nbsp;HFS
                  </div>
                  <br>
                  div class="subheader">SMTP settings</div>
                  <div class="input-group" id="smtp-group">
                    <label for="smtp_server">SMTP server</label>
                    <input id="smtp_server" name="smtp_server" length=32 placeholder="smtp server name">
                  </div>
                  <div class="input-group" id="smtp-group">
                    <label for="smtp_port">SMTP port</label>
                    <input id="smtp_port" name="smtp_port" length=6 placeholder="smtp port">
                  </div>
                  <div class="input-group" id="smtp-group">
                    <label for="smtp_login">SMTP login</label>
                    <input id="smtp_login" name="smtp_login" length=32 placeholder="smtp login email">
                  </div>
                  <div class="input-group" id="smtp-group">
                    <label for="SMTP_Pass">SMTP password</label>
                    <input id="SMTP_Pass" name="SMTP_Pass" length=32 placeholder="smtp password">
                  </div>
                  <div class="input-group" id="ftp-group">
                    <label for="smtp_email">SMTP email</label>
                    <input id="smtp_email" name="smtp_email" length=64 placeholder="smtp email to">
                  </div-->
                  <br>
                  <div class="subheader">Authentication settings</div>
                  <div class="input-group" id="auth-group">
                    <label for="Auth_Name">Web login</label>
                    <input id="Auth_Name" name="Auth_Name" length=32 placeholder="Authentication user name">
                  </div>
                  <div class="input-group" id="auth-group">
                    <label for="Auth_Pass">Web password</label>
                    <input id="Auth_Pass" name="Auth_Pass" length=32 placeholder="Authentication password">
                  </div>
                  <!--
                  <div class="input-group" id="auth-group">
                    <label for="useHttps">Use HTTPS</label>
                    <div class="switch">
                      <input id="useHttps" type="checkbox">
                      <label title="Use HTTPS to access app" class="slider" for="useHttps"></label>
                    </div>
                  </div>
-->
                  <div class="input-group" id="auth-group">
                    <label for="useSecure">Check Certs</label>
                    <div class="switch">
                      <input id="useSecure" type="checkbox">
                      <label title="Check remote servers certificate" class="slider" for="useSecure"></label>
                    </div>
                  </div>
                </div>
                <br><br>
              </nav>
              <div id="foot-spacer"></div>
            </div>
          </div>
 
        </div>
        <figure>
          <div id="stream-container" class="image-container hidden">
            <div class="streamSize" id="closeStream" title="Close screen">×</div>
            <div class="streamSize" id="rotate" title="Rotate screen">@</div>
            <div class="streamSize" id="actualSize" title="Actual size">-</div>
            <div class="streamSize" id="maxFit" title="Fit to browser">#</div>
            <div class="streamSize" id="fullAspect" title="Full screen with aspect">&curren;</div>
            <div class="streamSize" id="fullSize" title="Full screen">&rect;</div>
            <div class="streamSize" id="saveImage" title="Download screenshot">v</div>
            <div id="RCenable" class="hidden">
              <div class="RCcontrolFmt RCbuttonFmt" title="Switch RC controls on / off">
                <svg class="svgIcon">
                  <rect class="RCoff" />
                  <text class="RCbutton local" id="RCcontrols">🎮</text>
                </svg>
              </div>
            </div>
            <div id="RCdisplay" class="hidden">
              <div class="RCcontrolFmt RClightsFmt" title="Switch RC lights on / off">
                <svg class="svgIcon">
                  <rect class="RCoff" />
                  <text class="RCcontrol" id="RClights">💡</text>
                </svg>
              </div>
              <div class="RCcontrolFmt RCsteerFmt">
                <input title="Control RC steering" type="range" id="steerDirection"
                  class="RCcontrol immed bigThumb ignore" value=0>
                <div name="rangeVal" style="top: 2px" class="rvThumb">0</div>
              </div>
              <div class="RCcontrolFmt RCmotorFmt">
                <input title="Control RC speed" type="range" id="motorSpeed" class="RCcontrol immed bigThumb ignore"
                  value=0>
                <div name="rangeVal" class="rvThumb">0</div>
              </div>
            </div>
            <img id="stream" src="" crossorigin>
          </div>
        </figure>
      </div>
    </div>


    <div id="ShowLog" class="tabcontent">
      <br>
      <div class="grid-cols5">

 
       
        <div class="input-group" style="text-align: left; grid-column: span 2" >
          <label for="ramLog" class="slider" title="Enable logging to RTC RAM">Log to RTC RAM:</label>
          <div class="switch">
            <input id="ramLog" type="checkbox">
            <label title="Output log to RTC RAM" class="slider" for="ramLog"></label>
          </div>
        </div>
        <div class="input-group" style=" text-align: left; grid-column: span 2">
          <label for="sdLog" class="slider" title="Enable logging to sd card">Log to SD card:</label>
          <div class="switch">
            <input id="sdLog" type="checkbox">
            <label title="Output log to SD card" class="slider" for="sdLog"></label>
          </div>
        </div>
        <div class="input-group" id="dbg-group" style=" grid-column: span 2">
          <label for="dbgVerbose" class="slider" title="Set verbose logging">Debug Logging ein:</label>
          <div class="switch">
            <input id="dbgVerbose" type="checkbox">
            <label title="Outputs additional information to log" class="slider" for="dbgVerbose"></label>
          </div>
        </div>        
        <div style="grid-column: span 5"><br></div>
      
        <div>
          <svg>
            <rect />
            <text class="local" id="refreshLog">Log refresh</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text class="local" id="clearLog">Log loeschen</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text id="save" class="midText">Log Einst. sichern</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text id="reset" class="midText">Reboot ESP</text>
          </svg>
        </div>
        <div>
         
            <rect />        
            <button class="local" title="Download Coredump File" id="downloadCoredump" style="cursor: default; margin: 0px; height: inherit;" value="bootlog">Download Coredump</button>
        
        </div>
      </div>
      <div class="input-group" style="grid-column: span 4">
        <fieldset>
          <legend id="selectLog">Wähle anzuzeigenden Log</legend>
          <div>

            <input class="local" id="rtcram" type="radio" name="logType" value="0" checked>
            <label title="Display RTC RAM log" for="rtcram">RTC RAM</label>
            <input class="local" id="websock" type="radio" name="logType" value="1"  style="display: none;">
            <label title="Display Websocket log" for="websock"  style="display: none;">&nbsp;Websocket</label>
            <input class="local" id="sdcard" type="radio" name="logType" value="2"  >
            <label title="Display SD Card log" for="sdcard" >&nbsp;SD Card</label>
            <input class="local" id="bootlog" type="radio" name="logType" value="3">
            <label title="Display Bootlog" for="bootlog">&nbsp;Boot Log</label>
          </div>
        </fieldset>
      </div>
      <br>
      <div id="appLog"></div>
      <br>
    </div>

    <div id="EditConfig" class="tabcontent">
      <br>
      <div class="header">Control</div>
      <br>
      <div class="grid-cols4">

        <div>
          <svg>
            <rect />
           <text id="save" class="midText" >Einst. sichern</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text id="reset" class="midText">Reboot</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text id="deldata" class="midText" >Einst. löschen</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text id="clear" class="midText">Clear NVS</text>
          </svg>
        </div>
        <div class="cfgTitle">
          <br>
          <div class="header">Einstellungen</div>
          <div class="subheader">Press a button to view or modify settings (changed values are not validated)</div>
          <div class="subheader">Press Save button to make changes permanent</div>
          <br>
        </div>
        <div>
          <svg>
            <rect />
            <text class="local midText" id="wifi">Wifi</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text class="local midText" id="motion">Motion</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text class="local midText" id="peripherals">Peripherals</text>
          </svg>
        </div>
        <div>
          <svg>
            <rect />
            <text class="local midText" id="other">Other</text>
          </svg>
        </div>
 
        <div id="RCconfigBtn" class="hidden">
          <svg>
            <rect />
            <text class="local midText" id="RCconfig">RC Config</text>
          </svg>
        </div>
      </div>
      <div>
        <p class='config-group' id='Cfg'></p>
      </div>
    </div>

  </div>
  <div class="alertMsg">
    <span id="alertText"></span>
  </div>

  <section id="footer">
    <!-- div class="info-group center">
        <label for="fw_version">Version</label>
        <div id="fw_version" class="info displayonly">&nbsp;</div>
    </div -->
    <div class="info-group center"  >
      <label for="birdCountTotal">Vögel heute</label>
      <div id="birdCountTotal" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center"  >
      <label for="birdCountSent">Videos gesendet</label>
      <div id="birdCountSent" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center" style="display: none;" >
      <label for="llevel">Ambient&nbsp;Light</label>
      <div id="llevel" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center" style="display: none;" >
      <label for="night">Night&nbsp;Time</label>
      <div id="night" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="atemp">Board&nbsp;Temp. &#x1F321;</label>
      <div id="atemp" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center" style="display: none;" >
      <label for="battv">Battery&nbsp;Spannung</label>
      <div id="battv" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="clock">&nbsp;ESP32 Zeit</label>
      <div id="clock" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="up_time">Betr. Stunden</label>
      <div id="up_time" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="wifi_rssi">WiFi</label>
      <div id="wifi_rssi" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="free_heap">freier Heap</label>
      <div id="free_heap" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="free_psram">freier PSRAM</label>
      <div id="free_psram" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="total_bytes">SD Größe</label>
      <div id="total_bytes" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center" style="display: none;" >
      <label for="used_bytes">SD Karte benutzt </label>
      <div id="used_bytes" class="info displayonly">&nbsp;</div>
    </div>
    <div class="info-group center">
      <label for="free_bytes">SD Karte frei</label>
      <div id="free_bytes" class="info displayonly">&nbsp;</div>
    </div>
  </section>

  <script>
    'use strict'

    let refreshInterval = 5000;
    let savedRefreshInterval = refreshInterval;
    let imgSize = { width: 0, height: 0 };
    let fitSize = { width: 0, height: 0 };
    let cameraModel = "OV2640";
    let firstCall = true;
    let appClock = Math.ceil(Date.now() / 1000);
    let sustainId = "1";
    let value_scale = "";
    let view;
    let viewContainer;
    let recordButton;
    let recordingIndicator;
    let streamButton;
    let streamButtonExp;
    let playbackButton;
    let rotateAngle = 0;
    let RCmode = false;
    let showRC = false;

    // slider orientation is one of:
    //   horizontal : left -> right (default)
    //   vertical   : vertical up for forward
    //   vertInv    : vertical up for reverse / stop
    const steerOrientation = "horizontal";
    const motorOrientation = "vertical";
    // following set from app
    let maxSteerAngle = 45;   // max steering angle in degrees from straightahead
    let maxDutyCycle = 100;   // maximum motor duty cycle % (speed)
    let minDutyCycle = 10;    // minimum motor duty cycle % needed to operate motor
    let allowReverse = true;  // set false if reverse motion not required
    let autoControl = true;   // stop motor or center the steering if control not active
    let servoCenter = 90;     // angle in degrees where servo is centered (SG90 style)

    // shorter the waitTime, more responsive RC but more load on ESP32
    let waitTime = 20;        // minimum wait in ms between controller updates

    // Button Text depending on active 
     const editScaleBtn = "➤&nbsp;Waage<br>einrichten";
     const editScaleBtnActive = "➤&nbsp;Waage<br>schliessen";

     const editStationIDBtn = "➤&nbsp;Stations-<br>ID ändern";
     const editStationIDBtnActive = "➤&nbsp;Stations-<br>ID schliessen";

     const editStationTimingBtn = "➤&nbsp;Stations-<br>Timing ändern";
     const editStationTimingBtnActive = "➤&nbsp;Stations-<br>Timing schliessen";

    

    function appInit() {
      view = $('#stream');
      viewContainer = $('#stream-container');
      recordButton = $('#forceRecord');
      recordingIndicator = $('#recording-indicator');
      streamButton = $('#forceStream');
      streamButtonExp = $('#forceStreamExp');
      playbackButton = $('#forcePlayback');
      $('#steerDirection').min = 0 - maxSteerAngle;
      $('#steerDirection').max = maxSteerAngle;
      $('#steerDirection').classList.add(steerOrientation);
      $('#motorSpeed').max = maxDutyCycle;
      $('#motorSpeed').min = allowReverse ? 0 - maxDutyCycle : 0;
      $('#motorSpeed').classList.add(motorOrientation);
      const RCcfgObserver = new IntersectionObserver((entries) => {
        entries.forEach((entry) => {
          if (!entry.isIntersecting && isHidden($('#RCdisplay'))) doLoadStatus = true;
        });
      });
      //RCcfgObserver.observe($('#RCconfigBtn'));
      $('#scale_calibration_weight').value = 500;
      $('#expertMode').checked = false;
      hide($('#expertPage'));
      //hide($('#mainPage'));
      //hide($('#scale_setup'));
    }

    async function processStatus(dest, key, value, fromUser = true) {
      // process change to status value
      if (dest == ID) {
        // operation based on ID
        if (RCsliders(key, value)) return;
        if (key == "wifi") getConfig("0");
        else if (key == "hostName") {
          document.title = value;
          if (fromUser) sendControl(key, value);
        }

        else if (key == "alertMsg") showAlert(value);
        else if (key == "expertMode") {
          value ? show($('#expertPage')) : hide($('#expertPage'));
          //value ? show($('#mainPage')) : hide($('#mainPage'));
          //value ? hide($('#sensorPage')) : show($('#sensorPage'));
        }
        else if (key == "statMod") {
          if (fromUser) sendControl('station_mode', value);
          if (value > 0) {
            if (value == 1) $('body').style.backgroundColor = '#333333';
            if (value == 2) $('body').style.backgroundColor = '#314823fd';
            refreshInterval=savedRefreshInterval;
            hide($('#settingsPage'));
          }
          else {
            $('body').style.backgroundColor = '#223d4ffd';
            if(fromUser) $('#expertMode').checked = false;
            if(fromUser) hide($('#expertPage'));
            if(fromUser) loadStatus("");
            refreshInterval = 1000;
            show($('#settingsPage'));
                            
          }
        }
        else if (key == "scale_command_set_weight") {
          let sw = $('#scale_calibration_weight').value;
          if (fromUser) sendControl('scale_command_set_weight', sw);

        }
        else if (key == "sensor_scale") {
          value_scale = value;          
        }

        else if (key == "scale_command_calibrating_done") {
          if (fromUser) {
            if((value_scale.length > 0 && value_scale.charAt(0) == '0' )) {
              let wT = $('#weightThreshold').value;
              sendControl('scale_command_weight_threshold', wT);
              sendControl('scale_command_calibrating_done', '');
              loadStatus("")
              hide($('#editScale'));            
            $("#editScaleBtn").classList.remove('active');
            }
            else {
              alert("Der Waagebalken ist nicht leer oder der Nullpunkt stimmt nicht.\n(Speichern ist nicht so nicht möglich) ");
            }
          }
        }
        else if (key == "boxid-edit-btn") {
          let sw = $('#boxid-edit').value;
          if (fromUser) {
            sendControl('boxid-edit-btn', sw);
            hide($('#editStationID'));
            $("#editStationIDBtn").classList.remove('active');
          }
        }
        else if  (key == "station_timing_command_edit_done") {
          let delta = $('#environmentTimeDeltaInMinutes').value;
          let minBetween = $('#minimumTimeBetweenBirds').value;
          let minStay = $('#minimumBirdStayToKeepRecords').value;
          let maxStay = $('#maximumBirdStayForRecording').value;
          sendControl('environmentTimeDeltaInMinutes', delta);
          sendControl('minimumTimeBetweenBirds', minBetween);
          sendControl('minimumBirdStayToKeepRecords', minStay);
          sendControl('maximumBirdStayForRecording', maxStay);
          sendControl('station_timing_command_edit_done', '');
          hide($('#editStationTiming'));
          $("#editStationTimingBtn").classList.remove('active');
        }
        else if (key == "deldata") {
          if(window.confirm('Weitermachen wird ALLE EINSTELLUNGEN und\n mögliche eigene Änderungen an dieser Webseite zurücksetzten\nsowie die Station neustarten.\nWifi Zugangsdaten bleiben erhalten. \nDie Waage muss anschließend neu kalibriert werden!\nDie Stations-ID wird auf 999=Test gesetzt.\n\nMöchten Sie fortfahren?')) {
            sendControl('deldata', '1');
            setTimeout(() => {
              location.reload();
            }, 5000);
          }
          return false;
        }
        else if (key == "clearLog") clearLog();
        else if (key == "refreshLog") getLog();
        else if (key == "logType") { logType = value; getLog(); sendControl(key, value); return; }
        else if (key == "refreshVal")  savedRefreshInterval=  refreshInterval = value * 1000;
        else if (key == "clockUTC") { appClock = value; checkTime(value); }
        else if (key == "motion") getConfig("01");
        else if (key == "other") getConfig("012");
        else if (key == "peripherals") getConfig("0123");
        else if (key == "sustainId") { if (value >= sustainId) stopAll("sustainId", false); }
        else if (key == "RCconfig") { doLoadStatus = false; getConfig("01234"); }
        else if (key == "camModel") customButtons(key, value);
        else if (key == "delete" || key == "uploadMove" || key == "upload") sdFile(key, value);
        else if (key == 'timezoneSel') fromUser = setTz(value);
        else if (key == "framesize") fromUser = setFrameSize(key, value, fromUser);
        else if (key == "get-still") getStill();
        else if (key == "downloadCoredump") doDownloadCoredump();
        else if (key == "download" && $("#download").value.includes('.')) doDownload();
        else if (key == "sfile") fromUser = selectFileOrFolder(value, fromUser);
        else if (key == "aec") value ? hide($('#aec_value-group')) : showAec();
        else if (key == "awb_gain") value ? show($('#wb_mode-group')) : hide($('#wb_mode-group'));
        else if (key == "agc") setAgc(key, value);
        else if (key == "forceRecord") value = recordAction(key);
        else if (key == "showRecord") setRecIndicator(value);
        else if (key == "forcePlayback") fromUser ? playbackAction(key) : deactivatePlaybackButton();
        else if (key == "forceStream") streamAction(key);
        else if (key == "forceStreamExp") streamAction(key);
        else if (key == "RCactive") RCstatus(Number(value));
        else if (key == "RClights") value = RCbuttons(key, value);
        else if (key == "RCcontrols") showRCcontrols(RCbuttons(key, value));
        else if (key == "maxSteerAngle") updateMaxSteerAngle(value);
        else if (key == "maxDutyCycle") updateMaxDutyCycle(value);
        else if (key == "minDutyCycle") minDutyCycle = value;
        else if (key == "servoCenter") servoCenter = value;
        else if (key == "allowReverse") { allowReverse = value > 0 ? true : false; updateMaxDutyCycle(maxDutyCycle); }
        else if (key == "autoControl") autoControl = value > 0 ? true : false;
        else if (key == "waitTime") waitTime = value;
        else if (key == 'save') await sleep(600); // allow last input to debounce
        try {
          if (fromUser && !$('#' + key).classList.contains("local")) {
            if (key != "scale_command_set_weight" && key != "boxid-edit-btn") debounceSendControl(key, value);
          }
        } catch { }
      }
      else if (dest == CLASS) {
        // operations based on class
        if (key.substring(0, 9) == "quick-nav") navigation(value);
        else if (key == "streamSize") {
          if (value == "saveImage") saveImage();
          else sizeView(value);
        }
        else if (key == "pin-menu") pinMenu();
      }
    }

    /************** menu functions ****************/

    function customButtons(key, value) {
      // update camera button text
      if (firstCall) {
        cameraModel = value;
        $('.camTab').innerHTML = 'Kamera (' + cameraModel + ')';
        // customise camera parameters according to camera model
        if (cameraModel == "OV2640") {
          // change button labels
          $('#aec2_lab').innerHTML = "AEC DSP";
          $('#awbg_lab').innerHTML = "AWB Gain";
          $('#dcw_lab').innerHTML = "DCW (Downsize)";
          // change range slider parameters
          changeRange('brightness', "-2", "2", "0");
          changeRange('contrast', "-2", "2", "0");
          changeRange('saturation', "-2", "2", "0");
          changeRange('ae_level', "-2", "2", "0");
          changeRange('gainceiling', "0", "6", "0");
          changeRange('aec_value', "0", "1200", "204");
          changeRange('agc_gain', "0", "30", "5", true);
          $('#gainceiling').parentElement.children.rangeMin.innerHTML = '2x';
          $('#gainceiling').parentElement.children.rangeMax.innerHTML = '128x';

        } else if (cameraModel == "OV3660" || cameraModel == "OV5640") {
          // change button labels
          $('#aec2_lab').innerHTML = "Night Mode";
          $('#awbg_lab').innerHTML = "Manual AWB";
          $('#dcw_lab').innerHTML = "Advanced AWB";
          // change range slider parameters
          changeRange('brightness', "-3", "3", "0");
          changeRange('contrast', "-3", "3", "0");
          changeRange('saturation', "-4", "4", "0");
          changeRange('sharpness', "-3", "3", "0");
          changeRange('ae_level', "-5", "5", "0");
          changeRange('gainceiling', "0", "511", "0");
          changeRange('agc_gain', "0", "63", "5", true);
          // show additional options
          $$('div.OV3660, div.OV5640').forEach(el => { show(el) });
          $$('#framesize option').forEach(el => {
            if (el.classList.contains(cameraModel)) show(el);
          });
          let avMax = (cameraModel == "OV3660") ? "1536" : "1920";
          changeRange('aec_value', "0", avMax, "320");
        } else alert("Unhandled camera model: " + cameraModel);
      }
      firstCall = false;
    }

    function changeRange(id, min, max, val, isX = false) {
      // set parameters for range slider
      const range = $('#' + id);
      range.min = min;
      range.max = max;
      range.value = val;
      range.parentElement.children.rangeMin.innerHTML = isX ? (parseInt(min) + 1) + 'x' : min;
      range.parentElement.children.rangeMax.innerHTML = isX ? (parseInt(max) + 1) + 'x' : max;
    }

    function navigation(key) {
      const i = $('#' + key); // the clicked icon
      const m = $('#' + i.getAttribute('name')); // the associated menu

      // toggle selected icon as active, others inactive
      i.classList.toggle('active');
      $$('nav.quick-nav:not(#' + i.id + ')').forEach(el => { el.classList.remove('active') });

      // toggle menu attached to icon as active, others inactive
      m.classList.toggle('active');
      $$('nav.panel:not(#' + m.id + ')').forEach(el => { el.classList.remove('active') });
      m.querySelector('.menu-action').checked = isActive(i); // open if icon toggled active, close if not

      if (isActive(i)) {
        $('#menu-selector').classList.remove('menu-closed');
        $('#menu-selector').classList.add('menu-open');
      } else {
        $('#menu-selector').classList.add('menu-closed');
        $('#menu-selector').classList.remove('menu-open');
      }
    }

    function pinMenu() {
      // toggle menu pinned status
      if ($('#menu-container').classList.contains('menu-pinned')) {
        $$('.menu-pinned').forEach(el => {
          el.classList.remove('menu-pinned');
          el.classList.add('menu-floating');
        });
      } else {
        $$('.menu-floating').forEach(el => {
          el.classList.remove('menu-floating');
          el.classList.add('menu-pinned');
        });
      }
    }

    /************** stream functions ****************/

    async function checkTask(viewURL) {
      // required to get response code as not available from <img> tag
      const response = await fetchRetry(webServer + viewURL, { method: 'HEAD', mode: 'cors' }, 100, 500);
      if (response.ok) {
        sustainId = +appClock + Math.ceil(refreshInterval / 1000);
        return true;
      } else alert(response.status + ": " + response.statusText);
      return false;
    }

    async function doDownload() {
      stopAll("doDownload");
      try {
        if (await checkTask('/sustain?download=1')) window.location.href = webServer + '/sustain?download=1';
      } catch (error) { alert(error); }
    }

    async function doDownloadCoredump() {
      stopAll("doDownloadCoredump");
      try {
        if (await checkTask('/sustain?download=coredump')) window.location.href = webServer + '/sustain?download=coredump';
      } catch (error) { alert(error); }
    }


    function getStill() {
      hide($('#RCenable'));
      stopAll("getStill");
      view.src = webServer + "/control?still=" + Date.now();
      sustainId = +appClock + Math.ceil(refreshInterval / 1000);
      showView(false);
    }

    function recordAction(key) {
      isActive($('#' + key)) ? deactivateRecordButton() : activateRecordButton();
      return isActive($('#' + key)) ? 1 : 0;
    }

    function playbackAction(key) {
      isActive($('#' + key)) ? deactivatePlaybackButton() : activatePlaybackButton();
    }

    function streamAction(key) {
      isActive($('#' + key)) ? deactivateStreamButton() : activateStreamButton();
    }

    async function checkStream() {
      // check when playback stream ends to close it
      await sleep(2000); // initial delay
      let running = true;
      while (running) {
        try { await view.decode(); }
        catch { running = false; }
      }
      if (!isHidden(viewContainer)) stopAll("checkStream");
    }

    async function activatePlaybackButton() {
      if (isHidden(recordingIndicator)) {
        if (isActive(streamButton)) alert("Stop streaming first");
        else {
          sendAll("stopPlaying", 1);
          stopAll("activatePlaybackButton");
          playbackButton.classList.add("active");
          playbackButton.innerHTML = "▢&nbsp;Stop Playback";
          playbackButton.classList.add("blinking");
          if (await checkTask('/sustain?playback=1')) {
            view.src = webServer + '/sustain?playback=1';
            checkStream();
            hide($('#RCenable'));
            showView(true);
          } else deactivatePlaybackButton();
        }
      } else alert('Recording in progress');
    }

    function deactivatePlaybackButton(sendStop = true) {
      playbackButton.classList.remove("active");
      playbackButton.innerHTML = "➤&nbsp;Start Playback";
      playbackButton.classList.remove("blinking");
      disable(playbackButton);
      stopAll("deactivatePlaybackButton");
      if (sendStop) sendAll("stopPlaying", 1);
    }

    function activateRecordButton() {
      if (!recordButton.classList.contains("active")) {
        recordButton.classList.add("active");
        recordButton.innerHTML = "▢&nbsp;Bird away";
      }
      if (isHidden(recordingIndicator)) {
        show(recordingIndicator);
        recordingIndicator.classList.add("blinking");
      }
    }

    function deactivateRecordButton() {
      recordButton.classList.remove("active");
      recordButton.innerHTML = "➤&nbsp;Simulate Bird";
      recordingIndicator.classList.remove("blinking");
      hide(recordingIndicator);
    }

    function setRecIndicator(value) {
      // indicate if motion capture is being recorded
      if (value && isHidden(recordingIndicator)) activateRecordButton();
      // remove recording indicator and deactivate record button if active
      else if (!value && !isHidden(recordingIndicator)) deactivateRecordButton();
    }

    async function activateStreamButton() {
      stopAll("activateStreamButton");
      streamButton.classList.add("active");
      streamButton.innerHTML = "▢&nbsp;Stop<br>Kamera Video";
      streamButton.classList.add('blinking');

      streamButtonExp.classList.add("active");
      streamButtonExp.innerHTML = "▢&nbsp;Stop<br>Kamera Video";
      streamButtonExp.classList.add('blinking');

      showRC ? show($('#RCenable')) : hide($('#RCenable'));
      if (await checkTask('/sustain?stream=0')) {
        view.src = webServer + '/sustain?stream=0';
        showView(false);
      } else deactivateStreamButton();
    }

    function deactivateStreamButton(sendStop = true) {
      streamButton.classList.remove("active");
      streamButton.innerHTML = "➤&nbsp;Test<br>Kamera Video";
      streamButton.classList.remove('blinking');

      streamButtonExp.classList.remove("active");
      streamButtonExp.innerHTML = "➤&nbsp;Test<br>Kamera Video";
      streamButtonExp.classList.remove('blinking');

      stopAll("deactivateStreamButton");
      if (sendStop) sendAll("stopStream", "0");
    }

    function stopAll(caller, sendStop = true) {
      if (!isHidden(viewContainer)) {
        stopRC();
        window.stop();
      }
      if (isActive(playbackButton)) deactivatePlaybackButton(sendStop);
      if (isActive(streamButton)) deactivateStreamButton(sendStop);
      hide(viewContainer);
    }

    function showView(isFile) {
      // set size values for given framesize
      let sizeStr = '800x600';
      if (isFile) {
        // get framesize from filename
        sizeStr = $('#sfile').value.split('_')[2]; // the frame type eg SVGA
        $$('#framesize option').forEach(el => {
          if (el.innerHTML.substr(0, sizeStr.length) == sizeStr) sizeStr = el.innerHTML; // now contains eg SVGA(800x600)
        });
      } else sizeStr = $('#framesize option:checked').innerHTML; // get framesize from selected framesize

      // determine actual image size using framesize pixels
      const fwidth = parseInt(sizeStr.split('x')[0].match(/\d+/));
      const fheight = parseInt(sizeStr.split('x')[1].match(/\d+/));
      imgSize = { width: fwidth, height: fheight };
      sizeView('maxFit'); // initial view size
    }

    function calculateAspectRatioFit(srcWidth, srcHeight, maxWidth, maxHeight) {
      const ratio = Math.min(maxWidth / srcWidth, maxHeight / srcHeight);
      return { width: Math.round(srcWidth * ratio), height: Math.round(srcHeight * ratio) };
    }

    function sizeView(selectedSize) {
      // stream icons to set size of screen
      // - max size to fit browser window for aspect ratio
      // # actual frame size
      // ¤ fullscreen with correct aspect ratio (lose some)
      // ▭ fullscreen (aspect ratio changed)
      // x close screen
      // v download still image

      if (selectedSize == 'closeStream') {
        stopAll("closeStream");
        sendAll("stopStream", "0");
      }
      else {
        if (selectedSize == 'maxFit') {
          fitSize = calculateAspectRatioFit(imgSize.width, imgSize.height,
            window.screen.availWidth - $('#menu-container').offsetWidth - 25,
            window.innerHeight - $('.tab').offsetHeight - $('#footer').offsetHeight - 25);
          viewContainer.style.cssText = 'width:' + fitSize.width + 'px; height:' + fitSize.height + 'px';
        }
        else if (selectedSize == 'actualSize') {
          viewContainer.style.cssText = 'width:' + imgSize.width + 'px; height:' + imgSize.height + 'px';
        }
        else if (selectedSize == 'fullAspect') {
          if (viewContainer.requestFullscreen) viewContainer.requestFullscreen();
          else viewContainer.webkitRequestFullscreen();
          const r = calculateAspectRatioFit(imgSize.width, imgSize.height, window.screen.availWidth, window.screen.availHeight)
          viewContainer.style.cssText = 'width:' + r.width + 'px; height:' + r.height + 'px';
          view.style.cssText = "width: 100%; height:auto";
        }
        else if (selectedSize == 'fullSize') {
          if (viewContainer.requestFullscreen) viewContainer.requestFullscreen();
          else viewContainer.webkitRequestFullscreen();
          viewContainer.style.cssText = 'width:' + window.screen.availWidth + 'px; height:' + window.screen.availHeight + 'px';
          view.style.cssText = "width: 100%; height: 100%";
        }
        else if (selectedSize == 'rotate') {
          rotateAngle = rotateAngle == 270 ? 0 : rotateAngle + 90;
          const scale = (rotateAngle == 90 || rotateAngle == 270) ? imgSize.height / imgSize.width : 1.0;
          view.style.transform = 'rotate(' + rotateAngle + 'deg) scale(' + scale + ')';
        }
        if ((selectedSize == 'actualSize' || selectedSize == 'maxFit') && document.fullscreenElement !== null) {
          if (document.exitFullscreen) document.exitFullscreen();
          else document.webkitExitFullscreen(); /* Safari */
        }

        // locate size buttons on screen
        let buttonPos = baseFontSize / 4;
        $$('.streamSize').forEach(el => {
          if (el.id != selectedSize || el.id == "rotate") {
            el.style.right = buttonPos + 'px';
            buttonPos += baseFontSize * 1.25;
            show(el);
          } else hide(el);
        });
        show(viewContainer);
      }
    }

    function saveImage() {
      const canvas = document.createElement("canvas");
      canvas.width = imgSize.width;
      canvas.height = imgSize.height;
      document.body.appendChild(canvas);
      canvas.getContext('2d').drawImage(view, 0, 0);
      let anchor = document.createElement("a");
      anchor.download = $('#clock').innerHTML + ".jpg";
      anchor.href = canvas.toDataURL("image/jpeg");
      anchor.click();
      anchor.remove();
      canvas.parentNode.removeChild(canvas);
    }


    /************* user selection functions ************/

    function selectFileOrFolder(filePath, fromUser) {
      // build folder / file option list from json
      let pathDir = "";
      if (filePath != '/~reset') {
        $('#download').value = filePath; //Store file path for download
        $('#delete').value = filePath; //Store file path for delete
        $('#upload').value = filePath; //Store file path for file server upload
        pathDir = filePath.substring(0, filePath.lastIndexOf("/"));
      }
      if (pathDir == "") $$('#sfile option:not(:first-child)').forEach(el => { el.remove() });
      if (filePath.substr(-4) === '.avi' && !isActive(playbackButton)) enable(playbackButton);
      if (fromUser) getFiles(filePath);
      return false;
    }

    async function getFiles(filePath) {
      // get list of files / folders
      $$('*').forEach(el => { el.style.cursor = ("wait") });
      const response = await fetch(encodeURI(webServer + '/control?sfile=' + filePath));
      if (response.ok) {
        const fileData = await response.json();
        Object.entries(fileData).forEach(([key, value]) => {
          if (!value.includes("System") && !value.includes("FOUND")) {
            let option = document.createElement("option");
            option.text = value;
            option.value = key;
            $('#sfile').add(option);
          }
        });
      } else alert(response.status + ": " + response.statusText);
      await sleep(500);
      $$('*').forEach(el => { el.style.cursor = ("default") });
    }

    function setFrameSize(key, value, fromUser) {
      if (fromUser) {
        sendControl(key, value);
        sendControlResp("updateFPS", value); // needs to be after above
      }
      return false;
    }

    function setAgc(key, value) {
      if (value) {
        show($('#gainceiling-group'));
        hide($('#agc_gain-group'));
        rangeSlider($('#gainceiling'));
      } else {
        hide($('#gainceiling-group'));
        show($('#agc_gain-group'));
        rangeSlider($('#agc_gain'));
      }
    }

    function showAec() {
      show($('#aec_value-group'));
      rangeSlider($('#aec_value'));
    }

    function sdFile(key, value) {
      if (key == "delete") {
        if (!confirm("Are you sure you want to delete " + value + " from the SD card?")) return false;
      }
      sendControl(key, value);
      if (key == "delete" || key == "uploadMove") selectFileOrFolder("/~reset", true);
    }

    function sendAll(key, val) {
      sendControl(key, val);
      if (ws != null) ws.send('C' + key + '=' + val);
    }

    function configStatus(refresh) { }

    function closedTab(isClosed) {
      if (isClosed) stopAll("closedTab");
    }

    /************** RC ****************/

    function RCstatus(doShow) {
      if (doShow) {
        showRC = true;
        show($('#RCconfigBtn'));
      } else {
        showRC = false;
        hide($('#RCconfigBtn'));
      }
    }

    async function showRCcontrols(showControls) {
      if (showControls) {
        // start rc control
        show($('#RCdisplay'))
        RCmode = true;
        loggingOn = false;
        while (ws.readyState != WebSocket.OPEN) await sleep(50); // allow websocket to start
        doLoadStatus = false;
      } else stopRC();
    }

    function stopRC() {
      resetButton('RClights');
      resetButton('RCcontrols');

      // stop rc control
      hide($('#RCdisplay'));
      doLoadStatus = true;
      // close off RC activity
      if (RCmode) {
        ws.send('D' + servoCenter);
        ws.send("M0");
        debounceSendControl('RClights', '0');
      }
      RCmode = false;
      if (logType == 1) loggingOn = true;
    }

    function resetButton(buttonId) {
      const rect = $('#' + buttonId).previousElementSibling;
      if (rect.classList.contains('RCon')) {
        rect.classList.remove('RCon');
        rect.classList.add('RCoff');
      }
    }

    // minimum period of RC changes sent to esp32
    let lastSend = 0;
    function readyToSend() {
      // prevent input overload on esp32
      const now = (new Date).getTime();
      if (now - lastSend > waitTime) {
        lastSend = now;
        return true;
      } else return false;
    }

    function RCsliders(key, value) {
      // RC control
      let checkedRC = false;
      if (ws != null) {
        let doSend = false;
        let val = parseInt(value);
        if (key == "steerDirection" || key == "motorSpeed") {
          if (readyToSend()) doSend = true;
          checkedRC = true;
          if (autoControl && !isImmed) {
            // auto centre steering or stop motor if focus lost
            val = 0;
            const e = $('#' + key);
            e.parentElement.children.rangeVal.innerHTML = '0';
            rangeSlider(e, false);
            doSend = true;
          }
        }
        if (doSend) {
          if (key == "steerDirection") {
            val += 1 * servoCenter;
            ws.send("D" + val);
          }
          else if (key == "motorSpeed") {
            if (Math.abs(val) < minDutyCycle) val = 0;
            ws.send("M" + val);
          }
        }
      }
      isImmed = false;
      return checkedRC;
    }

    function RCbuttons(key, value) {
      // RC buttons processing
      const rect = $('#' + key).previousElementSibling;
      if (rect.classList.contains('RCon')) {
        rect.classList.remove('RCon');
        rect.classList.add('RCoff');
      } else {
        rect.classList.remove('RCoff');
        rect.classList.add('RCon');
      }
      const val = rect.classList.contains('RCon') ? 1 : 0;
      return val;
    }

    function updateMaxSteerAngle(val) {
      maxSteerAngle = val;
      $('#steerDirection').min = 0 - maxSteerAngle;
      $('#steerDirection').max = maxSteerAngle;
    }

    function updateMaxDutyCycle(val) {
      maxDutyCycle = val;
      $('#motorSpeed').max = maxDutyCycle;
      $('#motorSpeed').min = allowReverse ? 0 - maxDutyCycle : 0;
    }


    /***************************************************************************/

    // config for common script - leave as is
    const doCustomInit = false;
    const doInitWebSocket = true;
    let doLoadStatus = true;
    const doRefreshTimer = true;
    const doCustomSync = false;
    const doHeartbeat = true;

    const scriptFiles = ['/web?common.js'];
    //const scriptFiles = ['common.js'];
    for (let i = 0; i < scriptFiles.length; i++) {
      const scriptElement = document.createElement('script');
      scriptElement.src = scriptFiles[i];
      document.body.appendChild(scriptElement);
    }

    window.addEventListener('load', function () {
      initialise();
      appInit();
    });

  </script>
</body>

</html>
)~";

const char  * mainScript_js = 
R"~(//Common Java Script definitions and functions for use in Duisbird.html
//Version: 1.0
       // wb (makerspace duisburg) 2025
       // s60sc 2023

        /*********** initialisation  ***********/

        'use strict'
             
        const isSecure = window.location.protocol == 'https:' ? true : false;
        const defaultPort = window.location.protocol == 'https:' ? 443 : 80;
        const webPort = !window.location.port ? defaultPort : window.location.port;
        const baseHost = document.location.hostname;
        const webHost = window.location.protocol + "//" + baseHost;
        const webServer = webHost + ":" + webPort;
        const wsServer = (isSecure ? "wss" : "ws") + "://" + baseHost + ":" + webPort + "/ws";

        let ws = null;
        let hbTimer = null;
        let updateData = {}; // receives json for status data as key val pairs
        let statusData = {}; // stores all status data as key val pairs
        let cfgGroupNow = -1;
        let loggingOn = false;
        const CLASS = 0;
        const ID = 1;
        const $ = document.querySelector.bind(document);
        const $$ = document.querySelectorAll.bind(document);
        const baseFontSize = parseInt(getComputedStyle(document.documentElement).fontSize);
        const root = getComputedStyle($(':root'));
        const bigThumbSize = parseFloat(root.getPropertyValue('--bigThumbSize')) * baseFontSize;
        const smallThumbSize = parseFloat(root.getPropertyValue('--smallThumbSize')) * baseFontSize;
        let isImmed = false;
        let logType = 0;
        
        async function initialise() {
          try {
            await sleep(500);
            addButtons();
            addRangeData();
            if (doCustomInit) customInit();
            setListeners();
            doLoadStatus ? loadStatus("") : configStatus(false); 
            if (doRefreshTimer && hbTimer == null) setTimeout(refreshStatus, refreshInterval);
            if (doInitWebSocket) initWebSocket();
          } catch (error) {
            showLog("Error: " + error.message);
            alert("Error: " + error.message);
          } 
        }
        
        /*********** websocket functions ***********/
              
        // define websocket handling
        function initWebSocket() {
          if (ws == null) {
            ws = new WebSocket(wsServer);
            ws.onopen = onOpen;
            ws.onclose = onClose;
            ws.onmessage = onMessage; 
            ws.onerror = onError;
          }
          showLog("Connect to: " + wsServer);
        }
          
        // periodically check that connection is still up and get status
        function heartbeat() {
          if (!ws) return;
          if (ws.readyState !== 1) return;
          sendCmd("H");
          clearTimeout(hbTimer);
          hbTimer = setTimeout(heartbeat, refreshInterval);  
        }
        
        // connect to websocket server
        function onOpen(event) {
          showLog("Connected");
          if (doCustomSync) customSync();
          if (doHeartbeat) heartbeat();
        }
        
        // process received WS message
        function onMessage(messageEvent) {
          if (messageEvent.data.startsWith("{")) {
            // json data
            updateData = JSON.parse(messageEvent.data);
            let filter = updateData.cfgGroup;
            delete updateData.cfgGroup;
            if (filter == "-1") updateStatus(); // status update
            else buildTable(updateData, filter); // format received config json into html table
          } else showLog(messageEvent.data, false);
        }
        
        function onError(event) {
          showLog("WS Error: " + event.code);
        }
        
        function onClose(event) {
          showLog("Disconnected: " + event.code + ' - ' + event.reason);
          loggingOn = false;
          ws = null;
          // event.codes:
          //   1006 if server not available, or another web page is already open
          //   1005 if closed from app
          if (event.code == 1006) $('#wsMode').checked = false;
          else if (event.code != 1005) initWebSocket(); // retry if any other reason
        }
        
        async function closeWS() {
          ws.send('K');
          await sleep(500);
          if (ws != null) ws.close();
        }
        
        /*********** page layout functions ***********/
      
        function openTab(e) {
          // control tab viewing
          //alert('open ' + e.id + ' ' +  e.name);
          $$('.tabcontent').forEach(el => { el.style.display = "none"; });
          try {
            $('#' + e.name).style.display = "inherit";  
            $$('.tablinks').forEach(el => {el.classList.remove("active");});
            e.classList.add("active");
            if (e.name == 'mainPage') { 
              show($('#main'));
            }
            else hide($('#main'));
          } catch {}
        }

        function closeTab(e) {
          // control tab viewing
          //$$('.tabcontent').forEach(el => { el.style.display = "none"; });
          //alert('close ' + e.id + ' ' +  e.name);
          try {
            $('#' + e.name).style.display = "none";  
            $$('.tablinks').forEach(el => {el.classList.remove("active");});
          } catch {}
        }


        function accordian(accId) {
          // accordian buttons to show / hide elements
          let panel = $('#' + accId);
          if (panel.style.display === "inherit") panel.style.display = "none";
          else panel.style.display = "inherit";
        }
       
         function rangeSlider(el, isPos = true, statusVal = null) {
          // update range slider marker position and value 
          const rangeVal = el.parentElement.children.rangeVal;
          if (statusVal != null) rangeVal.innerHTML = statusVal;
          const currVal = isPos ? parseFloat(el.value) : parseFloat(rangeVal.innerHTML);
          const minval = parseFloat(el.min);
          const maxval = parseFloat(el.max);
          const decPlaces = (el.step > 0 && el.step < 1) || el.step == 'any' ? 1 : 0;
          if (el.classList.contains('logslider')) {
            // range value is logarithmic
            const minlog = Math.log(minval);
            const maxlog = Math.log(maxval) ;
            const scale = (maxlog - minlog) / (maxval - minval);
            // if isPos then get value from slider positional change by user, else set slider position from initial value.
            if (isPos) rangeVal.innerHTML = Math.exp((currVal - minval) * scale + minlog).toFixed(decPlaces);
            else el.value = minval + ((currVal == 0 ? 0 : Math.log(currVal)) - minlog) / scale; 
          } else {
            el.value = parseFloat(currVal).toFixed(decPlaces);
            rangeVal.innerHTML = el.value;
          }
          el.setAttribute('value', rangeVal.innerHTML);

          // position of range marker relative to slider thumb
          const rangeThumbSize = el.classList.contains('bigThumb') ? bigThumbSize : smallThumbSize;
          let markerRange = el.offsetWidth - rangeThumbSize;
          let position = markerRange * (el.value - minval) / (maxval - minval); 

          // calculate absolute marker position for orientation of slider
          if (el.classList.contains('vertical')) {
            rangeVal.style.top = el.offsetTop + markerRange/2 - position + 'px';
            rangeVal.style.left = el.offsetLeft + markerRange/2 - (rangeVal.offsetWidth - rangeThumbSize)/2 + 'px'; // 
          } else if (el.classList.contains('vertInv')) {
            rangeVal.style.top = el.offsetTop + position - markerRange/2 + 'px';
            rangeVal.style.left = el.offsetLeft + markerRange/2 - (rangeVal.offsetWidth - rangeThumbSize)/2 + 'px';
          } else rangeVal.style.left = el.offsetLeft + position - (rangeVal.offsetWidth - rangeThumbSize)/2 + 'px'; // default horizontal

        }
        
        let rangeObserver = new IntersectionObserver ( function(entries) {
          // recalc each range slider that becomes visible
            entries.forEach(el => { if (el.isIntersecting === true) rangeSlider(el['target']); });
          }, { threshold: [0] }
        );
        $$('input[type=range]').forEach(el => { rangeObserver.observe(el); });
        
        let logObserver = new IntersectionObserver (entries => {
          // refresh log when becomes visible
          entries.forEach(entry => { if (entry.isIntersecting === true) getLog(); });
        }); 
        logObserver.observe($('#appLog'));
        
        function addButtons() {
          // add commmon buttons to relevant sections
          $$('.addButtons').forEach(el => {
            el.innerHTML = '<section id="buttons">'
              +'<button id="save" style="float:right;" value="1">Save Settings</button>'
              +'<button id="reset" style="float:right;" value="1">Reboot ESP</button>'
            +'</section><br>'
          });
        }
        
         function addRangeData() {
          // add labelling for rangle sliders
          $$('input[type="range"]').forEach(el => {
            if (el.classList.contains('vertical')) el.style.transform = 'rotate(270deg)'; 
            else if (el.classList.contains('vertInv')) el.style.transform = 'rotate(90deg)';
            if (!el.classList.contains('ignore')) {
              if (!isDefined(el.parentElement.children.rangeMin)) el.insertAdjacentHTML("beforebegin", '<div name="rangeMin"/>'+el.min+'</div>'); 
              el.insertAdjacentHTML("afterend", '<div name="rangeVal">'+el.value+'</div>');
              if (!isDefined(el.parentElement.children.rangeMax)) el.insertAdjacentHTML("afterend", '<div name="rangeMax"/>'+el.max+'</div>');
            }
            rangeSlider(el, false);
          });
        } 

        /*********** data processing functions ***********/
        let refreshNumber=0;

        function processStatusResponse(json) {
           if(refreshNumber > 0) refreshNumber--;
           updateData = json;
           updateData.connectStateText='(online)'
           updateStatus();
           sleep(1000);
        }

        function handleFetchError(response) {
          if(response === null) {
            if (refreshNumber < 3) {
              updateData = {connectStateText: ' (Beschäftigt: '+refreshNumber+')'};             
            }
            else {
              updateData = {connectStateText: '(Antwortet nicht'};
              refreshNumber = 0;
            }            
          } else {
            updateData = {connectStateText: '(offline!!!!!)'};
            updateStatus();                    
            sleep(1000);
        }
        } 

        async function loadStatus(specifier) {
            refreshNumber++;
            if(refreshNumber > 1) {
              handleFetchError(null);
            } else {
            fetch(webServer+'/status'+specifier)
            .then(response => response.ok
                ? response.json()
                : Promise.reject(response)) //throw if not 200-OK
            
                .then(json => processStatusResponse(json)) //all good

            .catch(response => handleFetchError(response)) //handle errors
            }
        }
 
        function refreshStatus() {
          // refresh status at required interval
          clearTimeout(hbTimer);

          doLoadStatus ? loadStatus("?q") : configStatus(true); 
          hbTimer = setTimeout(refreshStatus, refreshInterval);
        }
        
        function updateStatus() {
          // replace each existing value with new received value, using key name to match html tag id
          Object.entries(updateData).forEach(([key, value]) => {
            let elt = $('text#'+key); // svg button
            let eld = $('div#'+key); // display text
            let eli = $('#'+key); // input field
            if (elt) elt.textContent = value; 
            else if (eld) {if (eld.classList.contains('displayonly')) eld.innerHTML = value;} // display text 
            else if (eli != null) { // input fields
              if (eli.type === 'checkbox') eli.checked = !!Number(value);
              else if (eli.type === 'range') eli.setAttribute('value', value);
              else if (eli.type === 'option') eli.selected = true;
              else eli.value = value; 
            }
            let elth = $('td#'+key); 
            if (elth != null) elth.innerHTML = value; // table data
            $$('input[name="' + key + '"]').forEach(el => {if (el.value == value) el.checked = true;}); // radio button group
            statusData[key] = value;
            processStatus(ID, key, value, false);
          });
          $$('input[type=range]').forEach(el => {rangeSlider(el, false, el.getAttribute('value'));});  // initialise range sliders
        }
        
        async function sendUpdates(doAction) {    
          // send bulk updates to app as json 
          statusData['action'] = doAction;
          const response = await fetch(webServer + '/update', {
            method: 'POST', 
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify(statusData),
          });
          if (!response.ok) alert(response.status + ": " + response.statusText); 
        } 
        
        /*********** utility functions ***********/
        
        function debounce(func, timeout = 500){
          // debounce rapid clicks to prevent unnecessary fetches
          let timer;
          return (...args) => {
            clearTimeout(timer);
            timer = setTimeout(() => { func.apply(this, args); }, timeout);
          };
        }
        
        const debounceSendControl = debounce((key, value) => sendControl(key, value));
        
        function sleep(ms) {
          return new Promise(resolve => setTimeout(resolve, ms));
        }
        
        async function fetchRetry(url, options, interval, timeout) {
          let response;
          let retries = Math.ceil(timeout / interval);
          while (retries--) {
            try {
              response = await fetch(url, options);
              if (response.ok) {
                sleep(interval);
                return response;
              }
            } catch {}
            await new Promise((resolve) => setTimeout(resolve, interval));
          }
          return response;
        }
              
        function hide(el) {
          el.classList.add('hidden')
          el.style.display = "none";
        }
        
        function show(el) {
          el.classList.remove('hidden')
          el.style.display = "";
        }

        function disable(el) {
          el.classList.add('disabled');
          el.disabled = true;
        }

        function enable(el) {
          el.classList.remove('disabled');
          el.disabled = false;
        }
        
        function isActive(el) {
          return el.classList.contains('active') ? true : false;
        }
        
        function isHidden(el) {
           return el.classList.contains("hidden") ? true : false;
        }
        
        function isDefined(variable) {
          return (typeof variable === 'undefined' || variable === null ) ? false : true;
        }
        
        async function showAlert(value) {
          $('#alertText').innerHTML = value;
          await sleep(5000);
          $('#alertText').innerHTML = "";
        }
        
        async function saveChanges() {
          // save change and reboot
          sendControl('save', 1);
          await sleep(1000);
          sendControl('reset', 1);
        }
        
        function dbg(msg) {
          console.log('***** '+msg);
        }
        
        function dbgTrail(msg) {
          // get trail of function calls
          dbg(msg);
          const stackTrace = new Error().stack;
          console.log("Function call trail: " + stackTrace);
        }

        function clearLog() {
          if (window.confirm('This will delete all log entries. Are you sure ?')) { 
            $('#appLog').innerHTML = "";
            if (logType != 1) sendControl("resetLog", "1");
          }
        }
        function downloadCoredump() {
          if (window.confirm('This will download the most recent <br>coredump<version>.bin file. Are you sure ?')) {             
            if (logType != 1) sendControl("coredump", "1");
          }
        }


        
        async function getLog() {
          // request display of stored log file
          const log = $('#appLog');
          log.innerHTML = "";
          loggingOn = (logType == 1) ? true : false; 
          if (logType != 1) {
            let requestURL="";
            if(logType == 0 ) requestURL = '/control?displayLog=1' ;
            if(logType == 2 ) requestURL = '/web?log.txt' ;
            if(logType == 3 ) requestURL = '/web?bootlog.txt' ;
            
            const response = await fetch(encodeURI(requestURL));
            if (response.ok) {
              const logData = await response.text();
              let start = 0;
              const loadNextLine = () => {
                const index = logData.indexOf("\n", start);
                if (index !== -1) {
                  log.innerHTML += colorise(logData.substring(start, index)) + '<br>';
                  start = index + 1;
                  // auto scroll log as loaded
                  const bottom = 2 * baseFontSize;// 2 lines
                  const pos = Math.abs(log.scrollHeight - log.clientHeight - log.scrollTop);
                  if (pos < bottom) log.scrollTop = log.scrollHeight;
                  // stop browser hanging while log is loaded
                  setTimeout(loadNextLine, 1); 
                } 
              };
              loadNextLine(); 
            } else showAlert(response.status + ": " + response.statusText); 
          }
        }
        
        function checkTime(value) {
          // sync browser time with app
          let now = new Date();
          let nowUTC = Math.floor(now.getTime() / 1000);
          let timeDiff = Math.abs(nowUTC - value);  
          if (timeDiff > 5) sendControl("clockUTC", nowUTC); // 5 secs 
        }
        
        function setTz(value) {
          $('#timezone').value = value;
          sendControl('timezone', value);
          return false;
        }
        
        /*********** command processing ***********/
        
        function setListeners() {
        
          // click events
          document.addEventListener("click", function (event) {
            const e = event.target;
            // svg rect elements, use id of its following text node
            if (e.nodeName == 'rect') 
                processStatus(ID, e.nextElementSibling.id, 1);
            // tab buttons, use name as target id 
            else 
              if (e.classList.contains('tablinks')) {
                if(e.classList.contains('active')) 
                  closeTab(e);
                else
                  openTab(e);
              } 
          
             
            
            // other buttons
            else if (e.tagName == 'BUTTON') processStatus(ID, e.id, e.value);
            // navigation and presentation icons
            else if (e.tagName == 'NAV' || e.tagName == 'DIV') processStatus(CLASS, e.classList.value, e.id);
            else if (e.nodeName == 'INPUT' || e.nodeName == 'SELECT') {/*ignore*/}
          });
          
          // change events
          document.addEventListener("change", function (event) {
            const e = event.target;
            const value = e.value.trim();
            const et = event.target.type;
            // input fields of given class 
            if (e.nodeName == 'INPUT') {
              if (e.type === 'checkbox') processStatus(ID, e.id, e.checked ? 1 : 0);
              else if (et === 'button' || et === 'file') processStatus(ID, e.id, 1);
              else if (et === 'radio') { if (e.checked) processStatus(ID, e.name, value); } 
              else if (et === 'range') processStatus(ID, e.id, e.parentElement.children.rangeVal.innerHTML); 
              else if (e.hasAttribute('id')) processStatus(ID, e.id, value);
            }
            else if (e.tagName == 'SELECT') processStatus(ID, e.id, value);
          });
          
          // input events
          document.addEventListener("input", function (event) {
            const e = event.target;
            if (e.type === 'range') {
              rangeSlider(e);
              // for element with class='immed' send data for processing immediately
              if (e.classList.contains('immed')) {
                isImmed = true;
                processStatus(ID, e.id, e.parentElement.children.rangeVal.innerHTML);
              }
            }
          });
          
          // user command entered on Log tab
          document.addEventListener("keydown", function (event) {
            if (event.target.id == 'txtCmd') {
              let keyPress = event.keyCode || event.which;
              if (keyPress == 13) sendWsCmd();
            }
          });
          
          // move away from browser tab
          document.addEventListener('visibilitychange', () => {
            if (document.hidden) closedTab(false); // app specific
          });
          
          // recalc range marker positions 
          window.addEventListener('resize', function (event) {
            $$('input[type=range]').forEach(el => { rangeSlider(el); });
          });
          
          // close web socket on closing browser tab
          window.addEventListener('beforeunload', function (event) {
            if (ws) closeWS();
            closedTab(true); // app specific 
          });   
          
        }
        
        function sendWsCmd() {
          // send user command to websocket server
          let txt = $('#txtCmd');
          let line = txt.value;
          if (line != "" && ws !== undefined) {
            sendCmd(line);
            txt.value = "";
            txt.focus();
          } else showLog("No command or no connection");
        }
        
        function sendCmd(reqStr) {
          ws.send(reqStr);
          showLog("Cmd: " + reqStr);
        }
        
        function showLog(reqStr, fromUser = true) {
          if (loggingOn) {
            let date = new Date();
            // add timestamp to received text if generated by browser
            let logText = fromUser ? "[" + date.toLocaleTimeString() + " Web] " : "";
            logText += reqStr;
            // append to log display 
            let log = $('#appLog');
            log.innerHTML += colorise(logText) + '<br>';
            // auto scroll new entry unless scroll bar is not at bottom
            const bottom = 2 * baseFontSize;// 2 lines
            const pos = Math.abs(log.scrollHeight - log.clientHeight - log.scrollTop);
            if (pos < bottom) log.scrollTop = log.scrollHeight;
          }
        }

        function colorise(line) {
          // color message according to its type
          let colorVar = "";
          if (line.includes("WARN")) colorVar = "warnColor";
          if (line.includes("ERROR")) colorVar = "errColor";
          if (line.includes("DEBUG")) colorVar = "dbgColor";
          if (line.includes("CHECK")) colorVar = "chkColor";
          if (colorVar.length > 0) {
            const color = root.getPropertyValue('--' + colorVar);
            return "<b><font color=" + color + ">" + line + "</font></b>";
          } else return line;
        }
        
        function sendWsUpdates(doAction) {    
          // get each required update element and obtain id/name and value into array to send as json 
          let jarray = {};
          jarray["action"] = doAction;
          $$('.update-action').forEach(el => {
            if (el.nodeName == "INPUT") jarray[el.getAttribute('id')] = el.value.trim();
          });
          sendCmd('U' + JSON.stringify(jarray));
        }
        
        async function sendControl(key, value) {
          // send only  
          if (value != null) {
            const response = await fetch(encodeURI("/control?" + key + "=" + value));
            if (!response.ok) alert(response.status + ": " + response.statusText);
          }
        }
        
        async function sendControlResp(key, value) {
          // send and apply response
          const response = await fetch(encodeURI("/control?" + key + "=" + value));
          if (response.ok) {
            updateData = await response.json();
            updateStatus();
          } else alert(response.status + ": " + response.statusText);  
        }
        
        /*********** config functions ***********/
        
        async function getConfig(cfgGroup) {
          // request config json for selected group
          const response = await fetch('/status?123456789' + cfgGroup);
          if (response.ok) {
            const configData = await response.json();
            // format received json into html table
            buildTable(configData, cfgGroup);
          } else alert(response.status + ": " + response.statusText); 
        }
        
        function buildTable(configData, cfgGroup) {
          // dynamically build table of editable settings
          let divShowData = isDefined($('.config-group#Main'+cfgGroup)) ? $('.config-group#Main'+cfgGroup) : $('.config-group#Cfg');
          const retain = divShowData.id == 'Main'+cfgGroup ? true : false; // retain main page
          divShowData.innerHTML = "";
          if (cfgGroupNow != cfgGroup || retain) { // setup different config grouop
            cfgGroupNow = cfgGroup;
            const table = document.createElement("table"); 
            // Create table header row from heading names
            const colHeaders = ['Setting Name', 'Setting Value']; 
            let tr = table.insertRow(-1); 
            for (let i = 0; i < colHeaders.length; i++) {
              let th = document.createElement("th");    
              th.innerHTML = colHeaders[i];
              tr.appendChild(th);
            }

            // add each setting as a row containing setting label and setting value
            let nextPair = 3;
            let saveKey, saveVal;
            Object.entries(configData).forEach(([key, value]) => {
              if (key != "cfgGroup") { // skip over this entry 
                if (nextPair == 3) {
                  // new row
                  tr = table.insertRow(-1);
                  nextPair = 0;
                }
                if (nextPair == 0) {
                  // save key and value
                  saveKey = key;
                  saveVal = value;
                  nextPair = 1;
                } else if (nextPair == 1) {
                  // insert label for setting
                  tr.insertCell(-1).innerHTML = value; 
                  nextPair = 2;
                } else {
                  // get input field type and build html
                  let inputHtml;
                  let valCntr = 0;
                  switch (value.charAt(0)) {
                    case 'T': // text input
                      inputHtml = '<input type="text" class="configItem" id="' + saveKey + '" value="'+ saveVal +'" >';
                    break;
                    case 'N': // number input
                      inputHtml = '<input type="number" class="configItem" id="' + saveKey + '" value="'+ saveVal +'" >';
                    break;
                    case 'S': 
                      // drop down select
                      valCntr = 0;
                      inputHtml = '<select id="' + saveKey + '" class="selectField">';
                      value.substring(2).split(":").forEach(opt => {
                        inputHtml += '<option value="' + valCntr + '" ' + (saveVal == valCntr ? 'selected="selected"' : '') + '>' + opt + '</option>';
                        valCntr++;
                      });
                      inputHtml += '</select>';
                    break;
                    case 'C':
                      // format checkbox as slider
                      inputHtml = '<div class="switch"><input type="checkbox" class="configItem" id="' + saveKey;
                      inputHtml += '" value="'+ saveVal +'"' + (saveVal == 1 ? ' checked' : '') + '>';
                      inputHtml += '<label class="slider" for="' + saveKey + '"></label></div>';
                    break;
                    case 'D': // display only
                      inputHtml = '<input type="text" class="configItem" id="' + saveKey + '" value="'+ saveVal +'" readonly>';
                    break;
                    case 'R': // R:min:max:step
                      // format number as range slider 
                      const range = value.substring(2).split(":");
                      inputHtml = '<div class="input-group">';
                      inputHtml += '<input type="range" class="configItem" id="' + saveKey + '" min="' + range[0] + '" max="' + range[1];
                      inputHtml += '" step="' + range[2] + '" value="' + saveVal + '"><div name="rangeVal">' + saveVal + '</div></div>';
                    break;
                    case 'B': // B:lab1:lab2:etc
                      // radio button group
                      valCntr = 0;
                      inputHtml = '';
                      value.substring(2).split(":").forEach(opt => {
                        inputHtml += opt + '<input type="radio" class="configItem" name="' + saveKey + '" value="' + valCntr +
                          (saveVal == valCntr ? '" checked>' : '">');
                        valCntr++;
                      });
                    break;
                    default:
                      alert("Unhandled config input type " + value);
                    break;
                  }
                  tr.insertCell(-1).innerHTML = inputHtml;
                  nextPair = 3;
                }
              }
            })
            // add the newly created table at placeholder
            divShowData.appendChild(table);
          } else cfgGroupNow = -1;
        }
           
)~";
const char* setupConfig_json = 
R"~({
  "server": {
    "url": "wiediversistmeingarten.org"
  },
  "station": {
    "boxId": "999",
    "environmentTimeDeltaInMinutes": 10,
    "weightResetInMinutes": 241,
    "checkForNotSentFilesInMinutes": 60,
    "weightThreshold": 8,
    "maxAcceptedWeight": 500,
    "minimumTimeBetweenBirds": 30, 
    "minimumBirdStayToKeepRecords": 6,
    "maximumBirdStayForRecording": 30,
    "calibration_weight": 100,
    "calibration_weight_sensor_value": 561753,
    "terminal_weight_sensor_value": 342867,
    "scale_is_calibrated": false,
    "cameraRotation": 180
  },
  "misc": {
    "loglevel": 10,
    "dev_mode": "no"
  },
  "creationDate": "2025-01-10 15:06:13"
})~";

const char* failPageS_html = R"~(
  <!DOCTYPE html>
  <html>
    <head>
      <title>Startup Failure</title>
      <script>
        function getLog() {
          fetch('/control?displayLog=1')
          .then(response => response.text())
          .then(logdata => { document.getElementById('appLog').innerText = logdata;})
          .catch(error => alert('Error fetching log:', error));
        }
      </script>
    </head>
    <body>
      <h2>
  )~";
  
  const char* failPageE_html = R"~(
      </h2>
      <h3><a href="#" onclick="getLog(); return false;">Check log</a></h3>
      <h3><a href='/control?reset=1' class='button'>Neustart ESP nach Problemloesung</a></h3>
      <h3><a href='/control?resetToDefault=1' class='button'>Neustart ESP mit Werkseinstellungen. ALLE Aenderungen gehen verloren!!</a></h3>
      <div id="appLog"></div>
    </body>
  </html>
  )~";
  

const char* setupConfig_txt = 
R"~(AP_Pass~~0~T~AP Password
AP_SSID~~0~T~AP SSID name
AP_gw~~0~T~AP gateway
AP_ip~~0~T~AP IP Address if not 192.168.4.1
AP_sn~~0~T~AP subnet
Auth_Name~~99~~na
RCactive~0~3~C~Enable remote control
ST_SSID~~99~~na
ST_gw~~0~T~Router IP address
ST_ip~~0~T~Static IP address
ST_ns1~~0~T~DNS server
ST_ns2~~0~T~Alt DNS server
ST_sn~255.255.255.0~0~T~Router subnet
ae_level~0~98~~na
aec~1~98~~na
aec2~1~98~~na
aec_value~600~98~~na
agc~1~98~~na
agc_gain~0~98~~na
alarmHour~1~2~N~Hour of day for daily actions
allowAP~1~0~C~Allow simultaneous AP
allowReverse~1~4~C~Reverse motion required
appId~Duisbird~99~~na
autoControl~1~4~C~Stop motor or center steering if control inactive
autoUpload~0~98~~na
awb~1~98~~na
awb_gain~1~98~~na
bpc~1~98~~na
brightness~0~98~~na
cfgVer~7~99~T~na
colorbar~0~98~~na
contrast~1~98~~na
dcw~1~98~~na
deleteAfter~0~98~~na
denoise~4~98~~na
depthColor~0~1~C~Color depth for motion detection: Gray <> RGB
detectChangeThreshold~15~1~N~Pixel difference to indicate change
detectEndBand~8~1~N~Bottom band where motion is checked
detectMotionFrames~5~1~N~Num changed frames to start motion
detectNightFrames~10~1~N~Min dark frames to indicate night
detectNumBands~10~1~N~Total num of detection bands
detectStartBand~3~1~N~Top band where motion is checked
doGetExtIP~1~0~C~Enable get external IP
ds18b20Pin~~3~N~Pin used for DS18B20 temperature sensor
enableMotion~0~98~~na
enableDayNightDetection~1~98~~na
extIP~~99~~na
formatIfMountFailed~0~2~C~Format file system on failure
fps~20~98~~na
framesize~9~98~~na
fsPort~21~99~~na
fsServer~~99~~na
fsUse~~99~~na
fsWd~~99~~na
ftpUser~~99~~na
gainceiling~2~98~~na
hmirror~1~98~~na
hostName~~99~~na
htmVer~9~99~T~na
jsVer~4~99~T~na
lampLevel~0~98~~na
lampPin~4~3~N~Pin used for Lamp
lampType~0~3~S:Manual:PIR~How lamp activated
lampUse~0~3~C~Use lamp
lenc~1~98~~na
lightsRCpin~~4~N~Pin used for RC lights output
lswitch~13~98~~na
maxDutyCycle~100~4~N~Max motor duty cycle % (speed)
maxFrames~600~1~N~Max frames in recording (ca. 30s)
maxSteerAngle~45~4~N~Max steering angle from straightahead
micGain~8~98~~na
micSWsPin~37~3~N~Microphone I2S WS / PDM CLK pin
micSckPin~36~3~N~Microphone I2S SCK pin
micSdPin~35~3~N~Microphone I2S SD / PDM DAT pin
micUse~1~3~C~Use microphone
minDutyCycle~10~4~N~Min motor duty cycle % (stop)
minf~3~98~~na
mlProbability~0.8~1~N~ML minimum positive probability 0.0 - 1.0
mlUse~0~1~C~Use Machine Learning
motionVal~4~98~~na
motorFwdPin~~4~N~Pin used for motor forward
motorRevPin~~4~N~Pin used for motor reverse
moveStartChecks~1~1~N~Checks per second for start motion
moveStopSecs~2~1~N~Non movement to stop recording (secs)
mqtt_active~0~2~C~Mqtt enabled
mqtt_broker~~2~T~Mqtt server ip to connect
mqtt_port~1883~2~N~Mqtt server port
mqtt_topic_prefix~homeassistant/sensor/~2~T~Mqtt topic path prefix
mqtt_user~~2~T~Mqtt user name
mqtt_user_Pass~~2~T~Mqtt user password
ntpServer~pool.ntp.org~0~T~NTP Server address
nvrStream~0~1~C~Enable NVR on /sustain?stream=1
pirPin~~3~N~Pin used for PIR
pirUse~0~3~C~Use PIR for detection
pwmFreq~50~4~N~RC Motor PWM frequency
quality~12~98~~na
ramLog~1~99~~na
raw_gma~1~98~~na
record~1~98~~na
refreshVal~5~2~N~Web page refresh rate (secs)
responseTimeoutSecs~10~2~N~Server response timeout (secs)
restart~~99~~na
saturation~1~98~~na
sdFreeSpaceMode~1~2~S:No Check:Delete oldest:Ftp then delete~Action mode on SD min free
sdLog~0~99~~na
sdMinCardFreeSpace~100~2~N~Min free MBytes on SD before action
servoCenter~90~3~N~Angle at which servo centered
servoDelay~0~3~N~Delay between each 1 degree change (ms)
servoMaxAngle~180~3~N~Set max angle for servo model
servoMaxPulseWidth~2400~3~N~Set max pulse width for servo model (usecs)
servoMinAngle~0~3~N~Set min angle for servo model
servoMinPulseWidth~544~3~N~Set min pulse width for servo model (usecs)
servoPanPin~~3~N~Pin used for Pan Servo
servoSteerPin~~4~N~Pin used for steering servo
servoTiltPin~~3~N~Pin used for Tilt Servo
servoUse~0~3~C~Use servos
sharpness~0~98~~na
smtpMaxEmails~10~2~N~Max daily alerts
smtpUse~0~2~C~Enable email sending
smtp_email~~99~~na
smtp_login~~99~~na
smtp_port~465~99~~na
smtp_server~smtp.gmail.com~99~~na
special_effect~0~98~~na
stickUse~0~4~C~Use joystick
stickXpin~~4~N~Pin used for joystick steering
stickYpin~~4~N~Pin used for joystick motor
stickzPushPin~~4~N~Pin used for joystick lights
teleInterval~1~3~N~Telemetry collection interval (secs)
teleUse~0~3~C~Use telemetry recording
tgramChatId~~2~T~Telegram chat identifier
tgramToken~~2~T~Telegram Bot token
tgramUse~0~2~C~Use Telegram Bot
timeLapseOn~0~98~~na
timezone~CET-1CEST,M3.5.0,M10.5.0/3~98~~na
tlDurationMins~720~1~N~Timelapse duration (mins)
tlPlaybackFPS~1~1~N~Timelapse playback FPS
tlSecsBetweenFrames~600~1~N~Timelapse interval (secs)
uartRxdPin~~3~N~UART1 RX pin
uartTxdPin~~3~N~UART1 TX pin
useFtps~~99~~na
useHttps~~99~~na
useIOextender~0~3~C~Use another ESP as IO Extender
usePing~0~0~C~Use ping
useSecure~~99~~na
useUART0~0~99~C~na
vflip~1~98~~na
voltDivider~2~3~N~Voltage divider resistor ratio
voltInterval~5~3~N~Voltage check interval (mins)
voltLow~3~3~N~Warning level for low voltage
voltPin~~3~N~ADC Pin used for battery voltage
voltUse~0~3~C~Use Voltage check
waitTime~20~4~N~Min wait (ms) between updates to ESP32
wakePin~~3~N~Pin used for to wake app from sleep
wakeUse~0~3~C~Deep sleep app during night
wb_mode~0~98~~na
wifiTimeoutSecs~30~0~N~WiFi connect timeout (secs)
wpc~1~98~~na
xclkMhz~20~98~~na
)~";
