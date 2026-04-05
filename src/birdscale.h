/**
 * @file birdscale.h
 * @brief Header file for the BirdScale class, which supports the scale (load cell) functionality 
 *        for the birdiary project.
 * 
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 * 
 * This file defines the BirdScale class, which provides methods for initializing, calibrating, 
 * and interacting with the HX711 load cell sensor. It also includes GPIO pin definitions for 
 * different hardware configurations.
 * 
 * @details
 * The BirdScale class encapsulates the functionality required to manage the HX711 load cell 
 * sensor, including calibration, taring, and checking sensor availability. It provides a 
 * user-friendly interface for interacting with the scale in the birdiary project.
 * 
 * GPIO Definitions:
 * - For CAMERA_MODEL_XIAO_ESP32S3:
 *   - HX711_CLK_Pin: GPIO 3 (default) or GPIO 1 (alternative)
 *   - HX711_Data_Pin: GPIO 4 (default) or GPIO 2 (alternative)
 * - For other models:
 *   - HX711_CLK_Pin: GPIO 15
 *   - HX711_Data_Pin: GPIO 16
 * 
 * @class BirdScale
 * @brief Represents the scale functionality for the birdiary project.
 * 
 * @section Public Methods
 * - BirdScale(): Constructor for the BirdScale class.
 * - ~BirdScale(): Destructor for the BirdScale class.
 * - bool begin(): Initializes the scale.
 * - bool CheckSensorHX711(): Checks if the HX711 sensor is available.
 * - bool recalibrate(): Recalibrates the scale.
 * - bool tare(): Tares the scale.
 * - void scaleSetNewZeroValue(): Sets a new zero value for the scale.
 * - void scaleSetCalibrationWeight(float w): Sets the calibration weight.
 * - void scaleCalibrationDone(float weightThreshold): Marks the calibration as complete.
 * - bool isSensorAvialable(): Checks if the sensor is available.
 * - bool isCalibrated(): Checks if the scale is calibrated.
 * - bool isTared(): Checks if the scale is tared.
 * 
 * @section Private Members
 * - Scale_HX711* oScale_HX711: Pointer to the HX711 scale object.
 * - bool _hx711IsAvailable: Indicates if the HX711 sensor is available.
 * - bool _isTared: Indicates if the scale is tared.
 * - bool _isCalibrated: Indicates if the scale is calibrated.
 * 
 * @note This class is designed to work with the HX711 load cell sensor and is tailored for 
 *       the birdiary project.
 */

#pragma once
#include "birdiary.h"


// GPIO Defintions for the supported sensors

 #ifdef CAMERA_MODEL_XIAO_ESP32S3 

    #define HX711_CLK_Pin 3  // on D2 an XIAO, 15   an UICPAL
    #define HX711_Data_Pin 4 // On D3 an XIAO, 16   an UICPAL

    // Alternative 

    //#define HX711_CLK_Pin 1  // on D0 , 15 an UICPAL
    //#define HX711_Data_Pin 2 // On D1 , 16 an UICPAL
#endif 
#ifdef CAMERA_MODEL_SENSEBOX_EYE

    #define HX711_CLK_Pin 48  // on D0 , 15 an UICPAL
    #define HX711_Data_Pin 14 // On D1 , 16 an UICPAL

#else
   #define HX711_CLK_Pin 15
   #define HX711_Data_Pin 16

#endif   

#include "scale_hx711.h"

class BirdScale
{

  public:

    // Construction

    BirdScale();
    ~BirdScale();
    
    // INIT
    bool begin();

    // configuration properties

    float calibration_weight;
    int   calibration_weight_sensor_value;
    int   terminal_weight_sensor_value;
    bool  scale_is_calibrated;          // from the users Point of View

    // Methods
    bool CheckSensorHX711 ();

    bool recalibrate();
    bool tare();
    void scaleSetNewZeroValue();
    void scaleSetCalibrationWeight(float w);
    void scaleCalibrationDone( float weightThreshhold);

    //Inquiries
    bool isSensorAvialable();
    bool isCalibrated();
    bool isTared();

  private: 

    Scale_HX711*  oScale_HX711;

    bool _hx711IsAvailable = false;
    bool _isTared = false;
    bool _isCalibrated = false; 


};

extern BirdScale oBirdScale;

