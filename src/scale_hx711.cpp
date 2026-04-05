/* Copyright (c) 2024. 
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * 
 *
 *  Implementation of the loadcell weight processing via hx711 for the birdiary project
 *  This file provides a fast and nonblocking weight processing.
*/

#include "appGlobals.h"

#include "scale_hx711.h"
#include "birdscale.h"


 void performLog(char* logtext) {
    LOG_INF("%s",logtext);
  }
#if 0
#define Debug(...) \
  if (1) { \
    char buf[200]; \
    snprintf(buf, sizeof(buf), __VA_ARGS__); \
    /* irgendwas mit buf machen */ \
    /* WB TODO: LOG_DBG Einsetzen */ \
     performLog(buf); \
  } else
#else
#define Debug(...)
#endif

namespace {
  // float geht nicht als static const member
  const float drift_upd_lim = 0.5;

  // spezielle ESP32 Funktionen fuer einen kurzen Delay

  const unsigned int cycles_100ns = 240 / 10;
  const unsigned int delay_calibrate_numer = 240 / 10;

  unsigned int delay_count_100ns;

  unsigned int inline get_cycle_counter() {
    unsigned int ccount;
    //__asm__ __volatile__("rsr %0,ccount":"=a" (ccount));
    asm volatile("esync; rsr %0,ccount"
                : "=a"(ccount));
    return ccount;
  }

  void inline delay_nop() {
    asm("nop");
  }

  // mindestens 100 ns warten, darf auch etwas mehr sein
  void __attribute__((noinline))
  delay_100ns() {
    for (unsigned int i = 0; i < delay_count_100ns; ++i)
      delay_nop();
  }

  void calibrate_delay() {
    // minimaler Overhead von get_cycle_counter
    unsigned int cc_overhead = ~0;

    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    portENTER_CRITICAL(&mux);

    for (unsigned int i = 0; i < delay_calibrate_numer; ++i) {
      unsigned int a = get_cycle_counter();
      unsigned int b = get_cycle_counter();
      unsigned int dur = b - a;
      if (dur < cc_overhead)
        cc_overhead = dur;
    }

    delay_count_100ns = 0;

    unsigned int data = 0;  // Wert wird nicht verwendet

    // minimale Anzahlen, die verlaesslich mindestens 100ns ergeben

    for (unsigned int i = 0; i < delay_calibrate_numer; ++i) {
      for (;; ++delay_count_100ns) {
        unsigned int a = get_cycle_counter();
        delay_100ns();
        unsigned int b = get_cycle_counter();
        unsigned int dur = b - a;
        if (dur >= cc_overhead) {
          dur -= cc_overhead;
          if (dur >= cycles_100ns)
            break;
        }
      }
    }

    portEXIT_CRITICAL(&mux);

    LOG_INF("scale: cc_overhead=%u, delay_count_100ns=%u\n", cc_overhead, delay_count_100ns);
  }
}

void Scale_HX711::reset() {
  //Debug("scale: reset\n");
  digitalWrite(clk_pin, HIGH);
  delay(1);
  digitalWrite(clk_pin, LOW);
}

bool
Scale_HX711::is_ready() {
  return digitalRead(data_pin) == LOW;
}

 int
Scale_HX711::read_value() {
  static const int mode_sel_count = 3;  // WB~ 2 set channel B with Gain 32 (erstmal nicht)

   int data = 0;

  // vor dem ersten Clock HIGH 200 ns, danach zwischen jeder Flanke 100 ns;
  delay_100ns();
 

  for (int i = 0; i < 24 + 1; ++i) {
    delay_100ns();
    digitalWrite(clk_pin, HIGH);
    delay_100ns();
    bool bit = digitalRead(data_pin);
    digitalWrite(clk_pin, LOW);
    data <<= 1;
    data |= bit;
  }
  
  for (int i = 0; i < mode_sel_count; ++i) {
    delay_100ns();
    digitalWrite(clk_pin, HIGH);
    delay_100ns();
    digitalWrite(clk_pin, LOW);
  }

  if(data & 0x800000) data = data | 0xFF000000;     //WB+ extent sign digit from 24 bit value to 32 bit to become a signed int. Loadcell values can be negative 
  Debug("scale: value=%u  %llx\n", data, data);

  return data;
}
 

//WB~
 int
Scale_HX711::next_value() {
  static const int tries_per_second = 100;  //WB~  was 100
  static const int delay_ms = 1000 / tries_per_second;   // this is currently 10ms
  static int max_tries = 5;   //WB+ giving up after this value and return 0 for the value
  int tries = 0;  // WB+
  int wait_count = 0;
  int raw_value; 
  xSemaphoreTake(readValueMutex, portMAX_DELAY);
  while (!is_ready()) {
 
    delay(delay_ms);
    if (++wait_count > tries_per_second  ) { 
        LOG_INF("HX711 chip not ready after %d cycles of %dms .reset and continue", wait_count, delay_ms); 
        if(tries++ > max_tries) {
           LOG_ERR("HX711 chip not ready after max tries reached %d, giving up ", tries); 
           // Signal the main state handler that we assume an sensor error
           oBirdiary.sendStateTransition(StationTransitions::SCALE_ERROR); 
           scale_state = Scale_State::SensorError;
            xSemaphoreGive(readValueMutex);

           return 0;  // give up;
       }
       reset();

       wait_count = 0;
    }
  }
  raw_value = read_value();
  xSemaphoreGive(readValueMutex);
  return raw_value;
}

int
Scale_HX711::next_stable_value() {
  static const int stable_num = 5;
  int values[stable_num];
  for (int i = 0; i < stable_num; ++i)
    values[i] = next_value();
  std::sort(values, values + stable_num);
  int val = values[stable_num / 2];
  //LOG_INF("next_stable_values = %d,%d,%d,%d,%d, drift=%d", values[0],values[1],values[2],values[3],values[4],scale_calibration_drift);
  Debug("scale: next_stable_value=%u\n", val);
  return val;
}

void
Scale_HX711::calibrate_set_zero() {
  scale_calibration_drift = 0;
  scale_calibration_zero_value = next_value();
  LOG_INF("scale_calibration_zero_value = %d", scale_calibration_zero_value);
  /*
  char buf[12];
  sprintf(buf, "%d", scale_calibration_zero_value);
  updateConfigVect("scale_zero_value", buf);
  sprintf(buf, "%d", scale_calibration_value);
  updateConfigVect("scale_weight_value", buf);
  sprintf(buf, "%d", scale_calibration_drift);
  updateConfigVect("scale_calibration_drift", buf);
  */

  oBirdScale.terminal_weight_sensor_value = scale_calibration_zero_value;
  
  scale_calibration_drift_update = scale_calibration_drift;
}

void Scale_HX711::calibration_start() {
  this->isCalibrated = false;
}
void Scale_HX711::calibration_end() {
  this->isCalibrated = true;
}

void Scale_HX711::calibrate_set_weight(float weight) {
  scale_calibration_weight = weight;
  scale_calibration_value = next_stable_value();
  scale_factor = scale_calibration_weight / (scale_calibration_value - scale_calibration_zero_value);
  LOG_INF("scale: calibration: zero_value=%d, value=%d, weight=%g, factor=%g\n", scale_calibration_zero_value, scale_calibration_value, scale_calibration_weight, scale_factor);
  char buf[12];

  oBirdScale.terminal_weight_sensor_value=scale_calibration_zero_value;
  oBirdScale.calibration_weight_sensor_value = scale_calibration_value;

  
  scale_calibration_drift = 0;
  scale_calibration_drift_update = scale_calibration_drift;
}

void Scale_HX711::set_weight_threshold(float mw) {
  min_weight = mw;
}

float Scale_HX711::next_weight( bool stable, int *raw_value_p ) {
  int value = stable ? next_stable_value() : next_value();
  if (raw_value_p)
    *raw_value_p = value;
  value -= (scale_calibration_zero_value + scale_calibration_drift);
  float weight = scale_factor * value;
  Debug("scale: next_weight: value=%u, weight=%g, scale_factor = %f\n", value, weight, scale_factor);
  return weight;
}

void Scale_HX711::update_drift( int zero_raw_value )
{
  if (!isCalibrated)
    return;
  scale_calibration_drift = zero_raw_value - scale_calibration_zero_value;
  if (abs( scale_calibration_drift - scale_calibration_drift_update ) * scale_factor > drift_upd_lim) {
    //char buf[12];
    //sprintf(buf, "%d", scale_calibration_drift);
    //updateConfigVect("scale_calibration_drift", buf);
    scale_calibration_drift_update = scale_calibration_drift;
    LOG_INF("scale_calibration_drift angepasst auf %d", scale_calibration_drift);
  }
}

bool Scale_HX711::setup(int pclk_pin, int pdata_pin) {

  LOG_INF("Scale_HX711:  pclk_pin=%d,  pdata_pin=%d", pclk_pin, pdata_pin );

  this->clk_pin = pclk_pin;
  this->data_pin = pdata_pin;

  char buf[12];

  // get the scale values from config maintained by birdary call 
  scale_calibration_zero_value = oBirdScale.terminal_weight_sensor_value; // raw zero value 
  scale_calibration_value = oBirdScale.calibration_weight_sensor_value;  // raw calibration weight value
  scale_calibration_weight = oBirdScale.calibration_weight;              // weight in gramm used at calibration time
  isCalibrated = oBirdScale.scale_is_calibrated;
  
  if (retrieveConfigVal("scale_calibration_drift",buf)) {
    LOG_INF("scale config: scale_calibration_drift  = %s", buf );
    scale_calibration_drift = atoi(buf);
    scale_calibration_drift_update = scale_calibration_drift;
  }

  scale_factor = scale_calibration_weight / (scale_calibration_value - scale_calibration_zero_value);

  scale_calibration_drift = 0;

  pinMode(clk_pin, OUTPUT);
  pinMode(data_pin, INPUT);

  reset();
  LOG_INF("scale: configuration setup values: zero = %d,  cal.weight value  = %d , cal.weight = %fg, factor=%f,  isCal=%x",
	  scale_calibration_zero_value, scale_calibration_value, scale_calibration_weight , scale_factor, isCalibrated);

  Debug("scale: setup done\n");
  return isSensorWorking();
}

void Scale_HX711::run_intern() {
  Debug("scale: run_intern\n");
  if (scale_state == Scale_State::Init) {
    calibrate_delay();
    reset();
    scale_state = Scale_State::Idle;
  }

  unsigned int ss_count = 0;
  unsigned int ss_idx = 0;
  unsigned int present_count = 0;
  unsigned int away_count = 0;

  #define mS_TO_S_FACTOR 1000  /* Conversion factor for micro seconds to milliseconds */
  #define TIME_TO_SLEEP  70        /* Time ESP32 will go to sleep (in seconds) */
  //esp_sleep_enable_timer_wakeup(TIME_TO_SLEEP * mS_TO_S_FACTOR);

  while (true) {

    delay(31);   // WB+
   
  //LOG_INF("going to light sleep for %dms", TIME_TO_SLEEP);
    //if(!forceRecord &&  !forcePlayback  &&  !oBirdCom.uploadInProgress)  esp_light_sleep_start();
  //LOG_INF("back from sleep");

    int raw_value;
    float weight = next_weight( false, &raw_value );   //Get possibibly noncalibrated values from loadcell
    oBirdiary.setMovementWeight(weight);
    if (!isCalibrated) {
      continue;
    }

    bool non_zero = (weight >= min_weight) & (weight < 500);   //WB~  no abs()  and limit to 500g

    Debug("scale: run state=%d, weight=%f, nz=%d\n", int(scale_state), weight, non_zero);

    if (non_zero) {
      short_smoothing[ss_idx++] = weight;
      if (ss_idx == short_smoothing_num)
        ss_idx = 0;
    }

    switch (scale_state) {

      case Scale_State::Init:

          if (!isCalibrated)
              scale_state = Scale_State::Init;                //WB+
          else
              scale_state = Scale_State::Idle;

      break;  // gibt es hier nicht.  Kann aber sein das noch nicht kalibriert wurde.

      case Scale_State::Idle:
        if (non_zero) {
	  n_measure = 0;
	  n_drift = 0;
          present_count = 0;
          scale_state = Scale_State::MaybePresent;

          //LOG_INF("Idle zu MaybePresent. Start Recording   weight= %f",  weight);
          // -> Kamera usw aktivieren;
          // Send transition message to the main state handler (in the sketch).  */
          oBirdiary.sendStateTransition(StationTransitions::SCALE_BIRD_POSSIBLY_DETECTED);
        }
	else {
	  drift_raw[ n_drift ] = raw_value;
     n_drift++;  // WB changed from increment because used as index on a zero based array 
	  if (n_drift == drift_num) {
            std::sort(drift_raw, drift_raw + n_drift);
            int drift = drift_raw[n_drift / 2];
           // LOG_INF(" call update_drift ( %d )", drift);
	    update_drift( drift );
	    n_drift = 0;
	  }
          break;
	}

        [[fallthrough]];

      case Scale_State::MaybePresent:
        if (non_zero) {
          ++present_count;
          if (present_count >= min_present_count) {  
            away_count = 0;          
            scale_state = Scale_State::Present;
            //LOG_INF("Der Vogel ist wirklich  da!!!!!  , weight= %f",  weight);
            // -> Vogel ist wirklich da

            oBirdiary.sendStateTransition(StationTransitions::SCALE_BIRD_DETECTED);
          }
        } else {
          // -> Irrtum, kein Vogel
           //LOG_INF("Kein Vogel , Irrtum !!!!!, weight= %f",  weight );
           oBirdiary.setBirdRealWeigth(weight);    // This value should be the best of the bird's real weight
           oBirdiary.sendStateTransition(StationTransitions::SCALE_BIRD_DETECTION_ERROR);
           scale_state = Scale_State::Idle;
          break;  //
        }

        [[fallthrough]];

      case Scale_State::Present:
        if (non_zero) {
          if (n_measure < measure_num)
            measure[n_measure++] = weight;
          else
            Debug("scale: run: measure overflow\n");

          break;
        } else {
            scale_state = Scale_State::PhaseOut;  //WB+
            //LOG_INF("Preset zu PhaseOut.  weight= %f",  weight);
        }
        [[fallthrough]];

      case Scale_State::PhaseOut:       // WB+
          if(non_zero) {
            scale_state = Scale_State::Present;
            away_count=0; 
          } else  {
            ++away_count;            
            if (away_count < min_away_count) {  
               scale_state = Scale_State::Present;
            } else {
              if(n_measure > 1) std::sort(measure, measure + n_measure-1);
              float weight = measure[n_measure / 2];
              //LOG_INF("Vogel away, weight=%g\n", weight);
              oBirdiary.setBirdRealWeigth(weight);    // This value should be the best of the bird's real weight
              oBirdiary.sendStateTransition(StationTransitions::SCALE_BIRD_AWAY);
              n_measure = 0;

              //LOG_INF("Stack of Scale_HX711_Task defined: %d, free=%d",HX711_STACK_SIZE, checkStackUse(runnerHandle,0));

              scale_state = Scale_State::Idle;
            }
          }
          break; 
    } // end switch
  } // end loop
} // end run_intern

void
Scale_HX711::run_intern_( void *arg )
{
  Scale_HX711 *tis = static_cast<Scale_HX711 *>(arg);
  //LOG_INF("myObj = %x",tis->myObj);
  tis->myObj->run_intern();
}

void
Scale_HX711::run()
{
  Debug( "scale: run: create task\n" );
  xTaskCreatePinnedToCore( run_intern_, "Scale_HX711_Task", HX711_STACK_SIZE, this, configMAX_PRIORITIES  - 2, &runnerHandle, 0 );
}


// To check whether the sensor is working, we try the following.
// First:  the raw value  must be different from zero.

// Second: the Interquartils value in relation to the median must be less then 3%
//         That means, in terms of scale values we are not accepting a noise higher then 1gr on a 100gr load assuming
//         the scale has a tara of ~ +33 gramm.

bool Scale_HX711::isSensorWorking()
{

  float mean=0;
  float variance=0;
  float sensor_raw_value;
  float simulated_0_value;
  float measures[10];

  for (size_t i = 0; i < 10; ++i)
  {
    sensor_raw_value = float(next_value());     // darf kein Vorzeichnwechsel enthalten!!!!  wg. rel. standardabweichung

    mean += sensor_raw_value;
    measures[i] = sensor_raw_value;
  }
  if (mean == 0)  {
     LOG_ERR("Scale RAW Value == 0");
     return  false;  // 10 times 0  is not realistic for an working sensor.

  }
  #ifdef  REJECT_NEGATIVE_LOADCELL_VALUES
  if (mean < 0) {
    LOG_ERR("Scale RAW Value < 0 (%f)", mean);
     return  false;  //  Do not accept negative raw values. That would mean,  the loadcell is wrong wired or the loadcell upsite down mounted.
  }
  #endif
   mean=mean/10;
   std::sort(measures, measures + 9);
     LOG_INF("measures after sort = 2: %f, 5: %f,  8: %f,  mean: %f ", measures[2],measures[5],measures[8],mean);

   float interquartilsvalue = measures[8] - measures[2];
   float interquartilsdeviation = (interquartilsvalue / (measures[5] -  (mean - 33.0 / scale_factor))) * 100.0;
   if (interquartilsdeviation > 3  ) {
    LOG_ERR("Scale is noisy, interquartilsdeviation > 3 Percent (%f)",interquartilsdeviation);
      return true;
   }
   LOG_INF("Scale interquartilsdeviation: (%f)",interquartilsdeviation);


  return true;


}



Scale_HX711::Scale_HX711()
: min_weight( oBirdiary.weightThreshold)
{
  isCalibrated = false;
  scale_calibration_drift = 0;
  scale_calibration_drift_update = scale_calibration_drift;
  readValueMutex = xSemaphoreCreateMutex();
}


Scale_HX711::~Scale_HX711() {
}
