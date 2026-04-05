
/**
 * @file birdscale.cpp
 * @brief Implementation of the BirdScale class for handling the scale sensor.
 *
 * This file contains the implementation of the BirdScale class, which is responsible
 * for managing the scale sensor, including data and state gathering. It uses the local
 * HAL class `Scale_HX711` and optionally the HX711 library from Arduino.
 *
 * @copyright Copyright (c) 2024, by Duisentrieb-Makerspace of the VHS Duisburg.
 * @license SPDX-License-Identifier: GPL-3.0-or-later
 *
 * @details
 * The BirdScale class provides methods for:
 * - Initializing the scale sensor.
 * - Checking sensor availability and calibration status.
 * - Performing tare and recalibration operations.
 * - Setting calibration weights and thresholds.
 * - Managing the sensor's state and data.
 *
 * The class interacts with the `Scale_HX711` object to perform hardware-specific
 * operations, such as setting up the sensor, calibrating it, and retrieving its state.
 *
 * @note This implementation assumes the presence of a `Scale_HX711` class and
 *       other dependencies such as `oBirdiary` for movement weight and thresholds.
 *
 * @author WB 2024
 */


#include "birdscale.h"

BirdScale oBirdScale;

// public methods


Scale_HX711* oScale_HX711 = NULL;



/**
 * @brief Initializes the BirdScale sensor.
 *
 * This function checks the HX711 sensor to ensure it is functioning correctly.
 *
 * @return Always returns false.
 */
bool BirdScale::begin()
{
    CheckSensorHX711();
    return false;
}

// inquiries 
/**
 * @brief Checks if the HX711 sensor is available.
 * 
 * This function returns the status of the HX711 sensor availability.
 * 
 * @return true if the HX711 sensor is available, false otherwise.
 */
 bool BirdScale::isSensorAvialable() 
 {    
     return _hx711IsAvailable;
 }

/**
 * @brief Checks if the BirdScale is calibrated.
 * 
 * This function returns the calibration status of the BirdScale by
 * checking the isCalibrated property of the oScale_HX711 object.
 * 
 * @return true if the BirdScale is calibrated, false otherwise.
 */
 bool BirdScale::isCalibrated()
 {
    return oScale_HX711->isCalibrated;
 }

 bool BirdScale::isTared()
 {
     return _isTared;
 }


/**
 * @brief Checks the availability and initializes the HX711 sensor.
 *
 * This function attempts to initialize the HX711 sensor by creating an instance
 * of the Scale_HX711 class if it does not already exist. It then sets up the sensor
 * using the specified clock and data pins. If the setup is successful, the sensor
 * is run and marked as available.
 *
 * @return true if the HX711 sensor is successfully initialized and available, false otherwise.
 */
bool BirdScale::CheckSensorHX711()
{
    _hx711IsAvailable = false;
    if (!oScale_HX711) oScale_HX711 = new Scale_HX711();
    oScale_HX711->myObj = oScale_HX711;
    LOG_DBG("oScale_HX711 = %x", oScale_HX711);
    if(oScale_HX711->setup(HX711_CLK_Pin, HX711_Data_Pin) )  {
        oScale_HX711->run();
        _hx711IsAvailable = true;
        return true;
    } else return false;

 }


 bool BirdScale::recalibrate()
 {
      oScale_HX711->calibration_start();                   // This is a configuration parameter       
 
     return false;
 }
//
/**
 * @brief Tares the bird scale.
 *
 * This function sets the current weight reading to zero (tare) if the sensor is working
 * and the detected weight is less than twice the weight threshold. This is typically used
 * to reset the scale to zero when no bird is present.
 *
 * @return true if the sensor is working and the tare operation was performed, false otherwise.
 */
 bool BirdScale::tare()
 {
     if(oScale_HX711->isSensorWorking()) {
        // Set 0 only if bird is detected
        if(oBirdiary.getMovementWeight() < oBirdiary.weightThreshold * 2) {
            oScale_HX711->calibrate_set_zero();
        }
        return true;
     }
     return false;
 }

/**
 * @brief Sets the calibration weight for the bird scale.
 * 
 * This function sets the calibration weight for the HX711 scale sensor.
 * The calibration weight is used to calibrate the scale for accurate measurements.
 * 
 * @param w The weight to be used for calibration in grams.
 */
 void BirdScale::scaleSetCalibrationWeight(float w )
 {
  oScale_HX711->calibrate_set_weight(w);
  
 }

/**
 * @brief Completes the calibration process for the bird scale.
 * 
 * This function finalizes the calibration of the HX711 scale by ending the calibration process,
 * setting the scale as calibrated, and applying a weight threshold.
 * 
 * @param weightThreshold The weight threshold to be set for the scale.
 */
 void BirdScale::scaleCalibrationDone(float weightThreshold)
 {      
      oScale_HX711->calibration_end();
      scale_is_calibrated = true;
      oScale_HX711->set_weight_threshold(weightThreshold);
      LOG_DBG("scaleCalibrationDone with setting threshhold = %0.1f", weightThreshold);

 }

void BirdScale::scaleSetNewZeroValue()
{
    oScale_HX711->calibrate_set_zero();
}


/**
 * @brief Constructor for the BirdScale class.
 *
 * Initializes the BirdScale object with default values:
 * - _hx711IsAvailable: false
 * - _isTared: false
 * - _isCalibrated: false
 * - terminal_weight_sensor_value: 42700
 * - calibration_weight_sensor_value: 542700
 */
 BirdScale::BirdScale() : _hx711IsAvailable(false) , _isTared (false) ,  
 _isCalibrated (false), terminal_weight_sensor_value (42700), calibration_weight_sensor_value( 542700 )
{
}

BirdScale::~BirdScale()
{
}


