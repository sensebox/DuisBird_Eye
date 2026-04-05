//
#pragma once

class Scale_HX711 {
  int read_value();
  int next_value();
  int next_stable_value();
  float next_weight( bool stable = false, int *raw_value_p = 0 );  // WB~  made public to present in Webserver
  float next_stable_weight( int *raw_value_p = 0 ) { return next_weight( true, raw_value_p ); }
  void update_drift( int zero_raw_value );

  bool is_ready();  //WB+

  void run_intern();
  static void run_intern_( void *arg );



  enum class Scale_State {
    Init,
    Idle,
    MaybePresent,
    Present,
    PhaseOut,
    NotPresent,
    SensorError
  };

  Scale_State scale_state = Scale_State::Init;

  static const unsigned int short_smoothing_num = 7;
  static const unsigned int drift_num = 256;
  // static const float drift_upd_lim = 0.5; // float geht nicht -> verlagert in scale_hx711.cpp
  static const unsigned int measure_num = 256;
  static const unsigned int min_present_count = 3;
  static const unsigned int min_away_count = 4;  //  ~400ms //to prevent flickering caused by hopping birds 

  int scale_calibration_drift;
  int scale_calibration_drift_update;
  int scale_calibration_zero_value;
  int scale_calibration_value;
  float scale_calibration_weight;
  float scale_factor;
  float min_weight;

  int clk_pin;
  int data_pin;

  float short_smoothing[short_smoothing_num];
  float measure[measure_num];
  unsigned int n_measure = 0;
  int drift_raw[drift_num];
  unsigned int n_drift = 0;


  TaskHandle_t runnerHandle = nullptr;
  SemaphoreHandle_t readValueMutex = NULL;

public:
  Scale_HX711();
  ~Scale_HX711();

  bool isCalibrated = false;
  Scale_HX711* myObj;
  bool setup(int clk_pin, int data_pin);
  void reset();
  void calibrate_set_zero();
  void calibration_start();
  void calibrate_set_weight(float weight);
  void set_weight_threshold(float mw);

  void calibration_end();
  bool isSensorWorking();
  void run();
 
};

