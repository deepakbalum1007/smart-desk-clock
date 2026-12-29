/*
 * ============================================================
 *              SMART DESK CLOCK - V5
 * ============================================================
 *
 * ESP32 DEV MODULE
 *
 * ============================================================
 * GPIO MAP
 * ============================================================
 *
 * OLED SDA       -> GPIO 21
 * OLED SCL       -> GPIO 22
 *
 * DS3231 SDA     -> GPIO 21
 * DS3231 SCL     -> GPIO 22
 *
 * DHT22 DATA     -> GPIO 4
 *
 * HC-SR04 TRIG   -> GPIO 12
 * HC-SR04 ECHO   -> GPIO 13
 *
 * HC-SR501 PIR   -> GPIO 33
 *
 * BUTTON 1       -> GPIO 26
 * BUTTON 2       -> GPIO 27
 * BUTTON 3       -> GPIO 14
 *
 * BUZZER         -> GPIO 25
 *
 * IMPORTANT:
 * HC-SR04 ECHO MUST be reduced to 3.3V
 * using the voltage divider.
 *
 * ============================================================
 * FEATURES
 * ============================================================
 *
 * 1. RTC digital clock/date
 * 2. Alarm ON/OFF
 * 3. EEPROM alarm persistence
 * 4. 5-minute snooze
 * 5. Alarm stop
 * 6. Stopwatch
 * 7. Three elapsed lap times
 * 8. DHT22 temperature/humidity
 * 9. Chennai-oriented comfort score
 * 10. Predictive comfort analysis
 * 11. HC-SR04 distance
 * 12. PIR motion/activity detection
 * 13. Five-minute inactivity sleep
 * 14. B1 wake
 * 15. OLED FSM navigation
 * 16. Button debouncing
 * 17. Short/long button press
 *
 * ============================================================
 */

#include <Wire.h>
#include <RTClib.h>
#include <DHT.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <EEPROM.h>
#include <math.h>


// ============================================================
// GPIO DEFINITIONS
// ============================================================

#define SDA_PIN       21
#define SCL_PIN       22

#define DHT_PIN       4
#define DHT_TYPE      DHT22

#define TRIG_PIN      12
#define ECHO_PIN      13

#define PIR_PIN       33

#define BUTTON1_PIN   26
#define BUTTON2_PIN   27
#define BUTTON3_PIN   14

#define BUZZER_PIN    25


// ============================================================
// OLED
// ============================================================

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
#define OLED_ADDRESS  0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  -1
);


// ============================================================
// SENSOR OBJECTS
// ============================================================

RTC_DS3231 rtc;

DHT dht(
  DHT_PIN,
  DHT_TYPE
);


// ============================================================
// EEPROM
// ============================================================

#define EEPROM_SIZE 64
#define EEPROM_MAGIC 0x5A

struct AlarmData {

  byte magic;

  byte hour;

  byte minute;

  byte enabled;
};

AlarmData alarmData;


// ============================================================
// ALARM VARIABLES
// ============================================================

bool alarmRinging = false;

bool alarmSnoozed = false;

unsigned long snoozeEndMillis = 0;

int lastAlarmDay = -1;

int lastAlarmMinute = -1;


// ============================================================
// ENVIRONMENT VARIABLES
// ============================================================

float temperature = NAN;

float humidity = NAN;

float distanceCm = -1.0;


// ============================================================
// PIR / DESK ACTIVITY
// ============================================================

bool pirMotion = false;

bool deskActive = true;

unsigned long lastMotionTime = 0;


// 5 minutes

const unsigned long INACTIVITY_TIMEOUT =
  5UL * 60UL * 1000UL;


// ============================================================
// SENSOR TIMING
// ============================================================

unsigned long lastDHTRead = 0;

unsigned long lastUltrasonicRead = 0;

unsigned long lastPIRRead = 0;

unsigned long lastDisplayUpdate = 0;


// DHT22 minimum safe interval

const unsigned long DHT_INTERVAL =
  2500;


// HC-SR04 interval

const unsigned long ULTRASONIC_INTERVAL =
  1000;


// PIR interval

const unsigned long PIR_INTERVAL =
  100;


// OLED refresh

const unsigned long DISPLAY_INTERVAL =
  200;


// ============================================================
// CHENNAI-ORIENTED COMFORT PARAMETERS
// ============================================================

const float IDEAL_TEMP =
  25.0;

const float IDEAL_HUMIDITY =
  60.0;


// Temperature boundaries

const float TEMP_COLD =
  20.0;

const float TEMP_COMFORT_HIGH =
  26.0;

const float TEMP_WARM_HIGH =
  29.0;

const float TEMP_HOT =
  30.0;


// Humidity boundaries

const float HUM_DRY =
  40.0;

const float HUM_COMFORT_HIGH =
  70.0;

const float HUM_HUMID_HIGH =
  80.0;


// Weighted comfort score

const float TEMP_WEIGHT =
  0.55;

const float HUMIDITY_WEIGHT =
  0.45;


float comfortScore =
  0;

String comfortStatus =
  "WAITING";


// ============================================================
// PREDICTIVE COMFORT
// ============================================================

#define HISTORY_SIZE 8

const float PREDICTION_MINUTES =
  10.0;


// Predictive thresholds

const float TEMP_WARNING_THRESHOLD =
  29.0;

const float HUMIDITY_WARNING_THRESHOLD =
  75.0;


// Historical environmental reading

struct ComfortReading {

  float temperature;

  float humidity;

  unsigned long timestamp;
};


ComfortReading comfortHistory[
  HISTORY_SIZE
];


int historyIndex =
  0;


int historyCount =
  0;


// Rate per second

float temperatureRate =
  0.0;

float humidityRate =
  0.0;


// Predicted values

float predictedTemperature =
  NAN;

float predictedHumidity =
  NAN;


// Warning

bool predictiveWarning =
  false;

String predictiveWarningText =
  "NO WARNING";


// ============================================================
// BUTTON SYSTEM
// ============================================================

const unsigned long DEBOUNCE_TIME =
  50;

const unsigned long LONG_PRESS_TIME =
  1000;


struct Button {

  int pin;

  bool stableState;

  bool lastReading;

  unsigned long lastChangeTime;

  unsigned long pressStartTime;

  bool longPressHandled;
};


Button button1 = {

  BUTTON1_PIN,
  HIGH,
  HIGH,
  0,
  0,
  false
};


Button button2 = {

  BUTTON2_PIN,
  HIGH,
  HIGH,
  0,
  0,
  false
};


Button button3 = {

  BUTTON3_PIN,
  HIGH,
  HIGH,
  0,
  0,
  false
};


// ============================================================
// BUTTON EVENTS
// ============================================================

enum ButtonEvent {

  BUTTON_NONE,

  BUTTON_SHORT,

  BUTTON_LONG
};


// ============================================================
// SCREEN FSM
// ============================================================

enum ScreenState {

  SCREEN_CLOCK,

  SCREEN_SENSOR,

  SCREEN_ALARM,

  SCREEN_STOPWATCH
};


ScreenState currentScreen =
  SCREEN_CLOCK;


// ============================================================
// STOPWATCH
// ============================================================

bool stopwatchRunning =
  false;

unsigned long stopwatchStart =
  0;

unsigned long stopwatchElapsed =
  0;


// Three laps

unsigned long lapTimes[3] = {

  0,
  0,
  0
};


byte lapCount =
  0;


// ============================================================
// FUNCTION DECLARATIONS
// ============================================================

// EEPROM
void loadAlarm();
void saveAlarm();

// DHT22
void updateDHT();

// Comfort
void calculateComfort();

// Prediction
void storeComfortReading();
void calculatePrediction();
void checkPredictiveWarning();

// Ultrasonic
void updateUltrasonic();
float measureDistance();

// PIR
void updatePIR();
void updateDeskActivity();
void enterSleepMode();
void wakeFromSleep();

// Alarm
void checkAlarm();
void startAlarm();
void stopAlarm();
void snoozeAlarm();

// Buttons
ButtonEvent readButton(Button &button);
void updateButtons();

// Display
void updateDisplay();
void displayClock();
void displaySensor();
void displayAlarm();
void displayStopwatch();
void displayAlarmRinging();
void displaySleep();

// Stopwatch
void stopwatchStartFunction();
void stopwatchStopFunction();
void stopwatchResetFunction();
void recordLap();


// ============================================================
// SETUP
// ============================================================

void setup() {

  Serial.begin(115200);

  delay(1500);


  Serial.println();
  Serial.println(
    "========================================"
  );
  Serial.println(
    "       SMART DESK CLOCK - V5"
  );
  Serial.println(
    "========================================"
  );


  // ==========================================================
  // I2C
  // ==========================================================

  Wire.begin(
    SDA_PIN,
    SCL_PIN
  );


  Serial.println(
    "I2C initialized"
  );


  // ==========================================================
  // EEPROM
  // ==========================================================

  EEPROM.begin(
    EEPROM_SIZE
  );

  loadAlarm();


  // ==========================================================
  // BUTTONS
  // ==========================================================

  pinMode(
    BUTTON1_PIN,
    INPUT_PULLUP
  );

  pinMode(
    BUTTON2_PIN,
    INPUT_PULLUP
  );

  pinMode(
    BUTTON3_PIN,
    INPUT_PULLUP
  );


  button1.lastReading =
    digitalRead(BUTTON1_PIN);

  button1.stableState =
    button1.lastReading;


  button2.lastReading =
    digitalRead(BUTTON2_PIN);

  button2.stableState =
    button2.lastReading;


  button3.lastReading =
    digitalRead(BUTTON3_PIN);

  button3.stableState =
    button3.lastReading;


  // ==========================================================
  // BUZZER
  // ==========================================================

  pinMode(
    BUZZER_PIN,
    OUTPUT
  );

  digitalWrite(
    BUZZER_PIN,
    LOW
  );


  // ==========================================================
  // HC-SR04
  // ==========================================================

  pinMode(
    TRIG_PIN,
    OUTPUT
  );

  pinMode(
    ECHO_PIN,
    INPUT
  );

  digitalWrite(
    TRIG_PIN,
    LOW
  );


  // ==========================================================
  // PIR
  // ==========================================================

  pinMode(
    PIR_PIN,
    INPUT
  );


  // ==========================================================
  // DHT22
  // ==========================================================

  dht.begin();


  // ==========================================================
  // OLED
  // ==========================================================

  if (
    !display.begin(
      SSD1306_SWITCHCAPVCC,
      OLED_ADDRESS
    )
  ) {

    Serial.println(
      "ERROR: OLED NOT FOUND"
    );


    while (true) {

      delay(1000);
    }
  }


  Serial.println(
    "OLED: OK"
  );


  // ==========================================================
  // RTC
  // ==========================================================

  if (!rtc.begin()) {

    Serial.println(
      "ERROR: DS3231 NOT FOUND"
    );


    display.clearDisplay();

    display.setTextColor(
      SSD1306_WHITE
    );

    display.setTextSize(1);

    display.setCursor(
      0,
      0
    );

    display.println(
      "RTC ERROR!"
    );

    display.display();


    while (true) {

      delay(1000);
    }
  }


  Serial.println(
    "DS3231: OK"
  );


  // ==========================================================
  // RTC POWER CHECK
  // ==========================================================

  if (rtc.lostPower()) {

    Serial.println(
      "RTC lost power!"
    );

    Serial.println(
      "Setting RTC to compile time."
    );


    rtc.adjust(
      DateTime(
        F(__DATE__),
        F(__TIME__)
      )
    );
  }


  // ==========================================================
  // INITIAL DESK STATE
  // ==========================================================

  lastMotionTime =
    millis();

  deskActive =
    true;


  // ==========================================================
  // STARTUP SCREEN
  // ==========================================================

  display.clearDisplay();

  display.setTextColor(
    SSD1306_WHITE
  );

  display.setTextSize(1);


  display.setCursor(
    15,
    5
  );

  display.println(
    "SMART DESK CLOCK"
  );


  display.setCursor(
    20,
    25
  );

  display.println(
    "SYSTEM READY"
  );


  display.setCursor(
    20,
    45
  );

  display.println(
    "INITIALIZING..."
  );


  display.display();


  delay(1500);


  Serial.println();
  Serial.println(
    "SYSTEM READY"
  );


  Serial.print(
    "Alarm: "
  );


  if (
    alarmData.enabled
  ) {

    Serial.printf(
      "%02d:%02d ON\n",
      alarmData.hour,
      alarmData.minute
    );

  } else {

    Serial.println(
      "OFF"
    );
  }
}


// ============================================================
// MAIN LOOP
// ============================================================

void loop() {

  unsigned long currentMillis =
    millis();


  // ==========================================================
  // BUTTONS
  // ==========================================================

  updateButtons();


  // ==========================================================
  // ALARM
  // ==========================================================

  checkAlarm();


  // ==========================================================
  // SOFTWARE SLEEP
  // ==========================================================

  if (!deskActive) {

    updatePIR();

    return;
  }


  // ==========================================================
  // PIR
  // ==========================================================

  if (
    currentMillis -
    lastPIRRead >=
    PIR_INTERVAL
  ) {

    lastPIRRead =
      currentMillis;

    updatePIR();
  }


  // ==========================================================
  // DHT22
  // ==========================================================

  if (
    currentMillis -
    lastDHTRead >=
    DHT_INTERVAL
  ) {

    lastDHTRead =
      currentMillis;

    updateDHT();
  }


  // ==========================================================
  // HC-SR04
  // ==========================================================

  if (
    currentMillis -
    lastUltrasonicRead >=
    ULTRASONIC_INTERVAL
  ) {

    lastUltrasonicRead =
      currentMillis;

    updateUltrasonic();
  }


  // ==========================================================
  // ACTIVITY
  // ==========================================================

  updateDeskActivity();


  // ==========================================================
  // DISPLAY
  // ==========================================================

  if (
    currentMillis -
    lastDisplayUpdate >=
    DISPLAY_INTERVAL
  ) {

    lastDisplayUpdate =
      currentMillis;

    updateDisplay();
  }
}


// ============================================================
// EEPROM LOAD
// ============================================================

void loadAlarm() {

  EEPROM.get(
    0,
    alarmData
  );


  if (
    alarmData.magic !=
      EEPROM_MAGIC ||

    alarmData.hour >=
      24 ||

    alarmData.minute >=
      60 ||

    alarmData.enabled > 1
  ) {

    Serial.println(
      "No valid EEPROM alarm data."
    );


    alarmData.magic =
      EEPROM_MAGIC;

    alarmData.hour =
      7;

    alarmData.minute =
      0;

    alarmData.enabled =
      false;


    saveAlarm();


  } else {

    Serial.println(
      "Alarm loaded from EEPROM."
    );


    Serial.printf(
      "Alarm = %02d:%02d\n",
      alarmData.hour,
      alarmData.minute
    );


    Serial.print(
      "Enabled = "
    );


    Serial.println(
      alarmData.enabled
        ? "YES"
        : "NO"
    );
  }
}


// ============================================================
// EEPROM SAVE
// ============================================================

void saveAlarm() {

  EEPROM.put(
    0,
    alarmData
  );


  if (
    EEPROM.commit()
  ) {

    Serial.println(
      "EEPROM SAVE SUCCESS"
    );

  } else {

    Serial.println(
      "EEPROM SAVE FAILED"
    );
  }
}


// ============================================================
// DHT22
// ============================================================

void updateDHT() {

  float newHumidity =
    dht.readHumidity();


  float newTemperature =
    dht.readTemperature();


  if (
    isnan(newHumidity) ||
    isnan(newTemperature)
  ) {

    Serial.println(
      "DHT22 READ FAILED"
    );

    return;
  }


  temperature =
    newTemperature;

  humidity =
    newHumidity;


  // Current comfort

  calculateComfort();


  // Store history

  storeComfortReading();


  // Prediction

  calculatePrediction();


  // Early warning

  checkPredictiveWarning();


  // Serial information

  Serial.print(
    "Temperature: "
  );

  Serial.print(
    temperature,
    1
  );


  Serial.print(
    " C | Humidity: "
  );

  Serial.print(
    humidity,
    1
  );


  Serial.print(
    " % | Score: "
  );

  Serial.print(
    comfortScore,
    1
  );


  Serial.print(
    " | Status: "
  );

  Serial.println(
    comfortStatus
  );


  if (
    !isnan(predictedTemperature)
  ) {

    Serial.print(
      "Prediction "
    );

    Serial.print(
      PREDICTION_MINUTES,
      0
    );

    Serial.print(
      " min -> T: "
    );

    Serial.print(
      predictedTemperature,
      1
    );

    Serial.print(
      " C, H: "
    );

    Serial.print(
      predictedHumidity,
      1
    );

    Serial.println(
      " %"
    );
  }


  if (
    predictiveWarning
  ) {

    Serial.print(
      "EARLY WARNING: "
    );

    Serial.println(
      predictiveWarningText
    );
  }
}


// ============================================================
// CHENNAI-ADAPTED COMFORT SCORE
// ============================================================

void calculateComfort() {

  if (
    isnan(temperature) ||
    isnan(humidity)
  ) {

    comfortScore =
      0;

    comfortStatus =
      "WAITING";

    return;
  }


  // ==========================================================
  // TEMPERATURE SCORE
  // ==========================================================

  float tempScore;


  if (
    temperature <= 25.0
  ) {

    tempScore =
      100.0 -
      (
        25.0 -
        temperature
      ) * 5.0;

  } else {

    tempScore =
      100.0 -
      (
        temperature -
        25.0
      ) * 10.0;
  }


  // Clamp

  if (
    tempScore < 0
  ) {

    tempScore =
      0;
  }


  if (
    tempScore > 100
  ) {

    tempScore =
      100;
  }


  // ==========================================================
  // HUMIDITY SCORE
  // ==========================================================

  float humidityScore;


  if (
    humidity >= 50.0 &&
    humidity <= 60.0
  ) {

    humidityScore =
      100.0;

  }

  else if (
    humidity < 50.0
  ) {

    humidityScore =
      100.0 -
      (
        50.0 -
        humidity
      ) * 2.0;

  }

  else {

    humidityScore =
      100.0 -
      (
        humidity -
        60.0
      ) * 2.5;
  }


  // Clamp

  if (
    humidityScore < 0
  ) {

    humidityScore =
      0;
  }


  if (
    humidityScore > 100
  ) {

    humidityScore =
      100;
  }


  // ==========================================================
  // WEIGHTED FINAL SCORE
  // ==========================================================

  comfortScore =
    (
      TEMP_WEIGHT *
      tempScore
    )
    +
    (
      HUMIDITY_WEIGHT *
      humidityScore
    );


  // ==========================================================
  // CLASSIFICATION
  // ==========================================================

  if (
    temperature <
    TEMP_COLD
  ) {

    comfortStatus =
      "COLD";
  }

  else if (
    temperature >=
    TEMP_HOT
  ) {

    comfortStatus =
      "HOT";
  }

  else if (
    humidity >
    HUM_HUMID_HIGH
  ) {

    comfortStatus =
      "VERY HUMID";
  }

  else if (
    humidity >
    HUM_COMFORT_HIGH
  ) {

    comfortStatus =
      "HUMID";
  }

  else if (
    humidity <
    HUM_DRY
  ) {

    comfortStatus =
      "DRY";
  }

  else if (
    temperature >
    TEMP_COMFORT_HIGH
  ) {

    comfortStatus =
      "WARM";
  }

  else if (
    comfortScore >=
    80
  ) {

    comfortStatus =
      "COMFORTABLE";
  }

  else {

    comfortStatus =
      "SLIGHTLY OFF";
  }
}


// ============================================================
// STORE ENVIRONMENT READING
// ============================================================

void storeComfortReading() {

  comfortHistory[
    historyIndex
  ].temperature =
    temperature;


  comfortHistory[
    historyIndex
  ].humidity =
    humidity;


  comfortHistory[
    historyIndex
  ].timestamp =
    millis();


  historyIndex++;


  if (
    historyIndex >=
    HISTORY_SIZE
  ) {

    historyIndex =
      0;
  }


  if (
    historyCount <
    HISTORY_SIZE
  ) {

    historyCount++;
  }
}


// ============================================================
// PREDICTIVE ANALYSIS
// ============================================================

void calculatePrediction() {

  if (
    historyCount < 3
  ) {

    predictedTemperature =
      NAN;

    predictedHumidity =
      NAN;

    temperatureRate =
      0;

    humidityRate =
      0;

    return;
  }


  // ==========================================================
  // NEWEST READING
  // ==========================================================

  int newestIndex =
    (
      historyIndex -
      1 +
      HISTORY_SIZE
    )
    %
    HISTORY_SIZE;


  // ==========================================================
  // OLDEST READING
  // ==========================================================

  int oldestIndex;


  if (
    historyCount <
    HISTORY_SIZE
  ) {

    /*
     * During startup the valid readings are
     * stored from index 0 onward.
     */

    oldestIndex =
      0;

  } else {

    oldestIndex =
      historyIndex;
  }


  ComfortReading newest =
    comfortHistory[
      newestIndex
    ];


  ComfortReading oldest =
    comfortHistory[
      oldestIndex
    ];


  // ==========================================================
  // TIME DIFFERENCE
  // ==========================================================

  float timeDiffSeconds =
    (
      newest.timestamp -
      oldest.timestamp
    )
    /
    1000.0;


  if (
    timeDiffSeconds <= 0
  ) {

    return;
  }


  // ==========================================================
  // RATE OF CHANGE
  // ==========================================================

  temperatureRate =
    (
      newest.temperature -
      oldest.temperature
    )
    /
    timeDiffSeconds;


  humidityRate =
    (
      newest.humidity -
      oldest.humidity
    )
    /
    timeDiffSeconds;


  // ==========================================================
  // TEN-MINUTE PREDICTION
  // ==========================================================

  float predictionSeconds =
    PREDICTION_MINUTES *
    60.0;


  predictedTemperature =
    newest.temperature +
    (
      temperatureRate *
      predictionSeconds
    );


  predictedHumidity =
    newest.humidity +
    (
      humidityRate *
      predictionSeconds
    );
}


// ============================================================
// PREDICTIVE EARLY WARNING
// ============================================================

void checkPredictiveWarning() {

  predictiveWarning =
    false;


  predictiveWarningText =
    "NO WARNING";


  if (
    isnan(predictedTemperature) ||
    isnan(predictedHumidity)
  ) {

    return;
  }


  // Convert rate to per-minute

  float tempRatePerMinute =
    temperatureRate *
    60.0;


  float humidityRatePerMinute =
    humidityRate *
    60.0;


  // ==========================================================
  // TEMPERATURE WARNING
  // ==========================================================

  if (
    tempRatePerMinute >=
      0.15 &&

    predictedTemperature >=
      TEMP_WARNING_THRESHOLD
  ) {

    predictiveWarning =
      true;


    predictiveWarningText =
      "TEMP RISING";


    return;
  }


  // ==========================================================
  // HUMIDITY WARNING
  // ==========================================================

  if (
    humidityRatePerMinute >=
      1.0 &&

    predictedHumidity >=
      HUMIDITY_WARNING_THRESHOLD
  ) {

    predictiveWarning =
      true;


    predictiveWarningText =
      "HUMIDITY RISING";


    return;
  }
}


// ============================================================
// ULTRASONIC UPDATE
// ============================================================

void updateUltrasonic() {

  distanceCm =
    measureDistance();


  if (
    distanceCm < 0
  ) {

    Serial.println(
      "HC-SR04: NO ECHO"
    );

    return;
  }


  Serial.print(
    "Distance: "
  );


  Serial.print(
    distanceCm,
    1
  );


  Serial.println(
    " cm"
  );
}


// ============================================================
// ULTRASONIC MEASUREMENT
// ============================================================

float measureDistance() {

  digitalWrite(
    TRIG_PIN,
    LOW
  );


  delayMicroseconds(
    2
  );


  digitalWrite(
    TRIG_PIN,
    HIGH
  );


  delayMicroseconds(
    10
  );


  digitalWrite(
    TRIG_PIN,
    LOW
  );


  unsigned long duration =
    pulseIn(
      ECHO_PIN,
      HIGH,
      50000UL
    );


  if (
    duration == 0
  ) {

    return -1.0;
  }


  float distance =
    duration *
    0.0343 /
    2.0;


  if (
    distance < 2.0 ||
    distance > 400.0
  ) {

    return -1.0;
  }


  return distance;
}


// ============================================================
// PIR UPDATE
// ============================================================

void updatePIR() {

  bool motion =
    digitalRead(
      PIR_PIN
    );


  if (
    motion
  ) {

    if (
      !pirMotion
    ) {

      Serial.println(
        "PIR: MOTION DETECTED"
      );
    }


    pirMotion =
      true;


    lastMotionTime =
      millis();


    if (
      !deskActive
    ) {

      wakeFromSleep();
    }

  } else {

    pirMotion =
      false;
  }
}


// ============================================================
// DESK ACTIVITY MANAGER
// ============================================================

void updateDeskActivity() {

  if (
    !deskActive
  ) {

    return;
  }


  unsigned long inactiveTime =
    millis() -
    lastMotionTime;


  if (
    inactiveTime >=
    INACTIVITY_TIMEOUT
  ) {

    enterSleepMode();
  }
}


// ============================================================
// ENTER SOFTWARE SLEEP
// ============================================================

void enterSleepMode() {

  if (
    !deskActive
  ) {

    return;
  }


  deskActive =
    false;


  Serial.println();

  Serial.println(
    "================================"
  );

  Serial.println(
    "NO PIR MOTION FOR 5 MINUTES"
  );

  Serial.println(
    "ENTERING DESK SLEEP MODE"
  );

  Serial.println(
    "PRESS B1 TO WAKE"
  );

  Serial.println(
    "================================"
  );


  // Turn OLED OFF

  display.clearDisplay();

  display.display();


  display.ssd1306_command(
    SSD1306_DISPLAYOFF
  );
}


// ============================================================
// WAKE FROM SLEEP
// ============================================================

void wakeFromSleep() {

  deskActive =
    true;


  lastMotionTime =
    millis();


  display.ssd1306_command(
    SSD1306_DISPLAYON
  );


  currentScreen =
    SCREEN_CLOCK;


  // Force immediate refresh

  lastDHTRead =
    0;


  lastUltrasonicRead =
    0;


  lastDisplayUpdate =
    0;


  Serial.println(
    "DESK CLOCK WAKING"
  );
}


// ============================================================
// ALARM CHECK
// ============================================================

void checkAlarm() {

  DateTime now =
    rtc.now();


  // ==========================================================
  // SNOOZE
  // ==========================================================

  if (
    alarmSnoozed
  ) {

    if (
      (long)(
        millis() -
        snoozeEndMillis
      ) >=
      0
    ) {

      alarmSnoozed =
        false;


      startAlarm();
    }


    return;
  }


  // ==========================================================
  // NORMAL ALARM
  // ==========================================================

  if (
    alarmData.enabled &&
    !alarmRinging
  ) {

    if (
      now.hour() ==
        alarmData.hour &&

      now.minute() ==
        alarmData.minute
    ) {

      if (
        lastAlarmDay !=
          now.day() ||

        lastAlarmMinute !=
          now.minute()
      ) {

        lastAlarmDay =
          now.day();


        lastAlarmMinute =
          now.minute();


        // Wake display for alarm

        if (
          !deskActive
        ) {

          wakeFromSleep();
        }


        startAlarm();
      }
    }
  }
}


// ============================================================
// START ALARM
// ============================================================

void startAlarm() {

  alarmRinging =
    true;


  alarmSnoozed =
    false;


  digitalWrite(
    BUZZER_PIN,
    HIGH
  );


  Serial.println();

  Serial.println(
    "!!!!!!!!!!!!!!!!!!!!!!!!"
  );

  Serial.println(
    "       ALARM RINGING"
  );

  Serial.println(
    "B1 = SNOOZE 5 MIN"
  );

  Serial.println(
    "B3 = STOP"
  );

  Serial.println(
    "!!!!!!!!!!!!!!!!!!!!!!!!"
  );
}


// ============================================================
// STOP ALARM
// ============================================================

void stopAlarm() {

  alarmRinging =
    false;


  alarmSnoozed =
    false;


  digitalWrite(
    BUZZER_PIN,
    LOW
  );


  Serial.println(
    "Alarm STOPPED."
  );
}


// ============================================================
// SNOOZE
// ============================================================

void snoozeAlarm() {

  if (
    !alarmRinging
  ) {

    return;
  }


  alarmRinging =
    false;


  digitalWrite(
    BUZZER_PIN,
    LOW
  );


  alarmSnoozed =
    true;


  snoozeEndMillis =
    millis()
    +
    5UL *
    60UL *
    1000UL;


  Serial.println(
    "ALARM SNOOZED FOR 5 MINUTES"
  );
}


// ============================================================
// BUTTON READER
// ============================================================

ButtonEvent readButton(
  Button &button
) {

  bool reading =
    digitalRead(
      button.pin
    );


  if (
    reading !=
    button.lastReading
  ) {

    button.lastChangeTime =
      millis();
  }


  if (
    millis() -
    button.lastChangeTime
    >=
    DEBOUNCE_TIME
  ) {


    // ========================================================
    // BUTTON PRESS
    // ========================================================

    if (
      reading == LOW &&
      button.stableState == HIGH
    ) {

      button.stableState =
        LOW;


      button.pressStartTime =
        millis();


      button.longPressHandled =
        false;
    }


    // ========================================================
    // LONG PRESS
    // ========================================================

    if (
      reading == LOW &&
      button.stableState == LOW
    ) {

      if (
        !button.longPressHandled &&

        millis() -
        button.pressStartTime
        >=
        LONG_PRESS_TIME
      ) {

        button.longPressHandled =
          true;


        button.lastReading =
          reading;


        return BUTTON_LONG;
      }
    }


    // ========================================================
    // BUTTON RELEASE
    // ========================================================

    if (
      reading == HIGH &&
      button.stableState == LOW
    ) {

      button.stableState =
        HIGH;


      unsigned long pressDuration =
        millis() -
        button.pressStartTime;


      button.pressStartTime =
        0;


      button.lastReading =
        reading;


      if (
        !button.longPressHandled &&

        pressDuration <
        LONG_PRESS_TIME
      ) {

        return BUTTON_SHORT;
      }


      button.longPressHandled =
        false;
    }
  }


  button.lastReading =
    reading;


  return BUTTON_NONE;
}


// ============================================================
// BUTTON CONTROL
// ============================================================

void updateButtons() {

  ButtonEvent b1 =
    readButton(
      button1
    );


  ButtonEvent b2 =
    readButton(
      button2
    );


  ButtonEvent b3 =
    readButton(
      button3
    );


  // ==========================================================
  // SLEEP MODE
  // ==========================================================

  if (
    !deskActive
  ) {

    if (
      b1 == BUTTON_SHORT ||
      b1 == BUTTON_LONG
    ) {

      wakeFromSleep();

      return;
    }


    if (
      b3 == BUTTON_SHORT ||
      b3 == BUTTON_LONG
    ) {

      wakeFromSleep();

      return;
    }


    return;
  }


  // ==========================================================
  // B3 LONG = HOME
  // ==========================================================

  if (
    b3 == BUTTON_LONG
  ) {

    if (
      !alarmRinging
    ) {

      currentScreen =
        SCREEN_CLOCK;


      Serial.println(
        "HOME"
      );
    }


    return;
  }


  // ==========================================================
  // B1 SHORT
  // ==========================================================

  if (
    b1 == BUTTON_SHORT
  ) {

    Serial.println(
      "BUTTON 1"
    );


    // Alarm ringing = Snooze

    if (
      alarmRinging
    ) {

      snoozeAlarm();

      return;
    }


    // Clock -> Environment

    if (
      currentScreen ==
      SCREEN_CLOCK
    ) {

      currentScreen =
        SCREEN_SENSOR;
    }


    // Environment -> Clock

    else if (
      currentScreen ==
      SCREEN_SENSOR
    ) {

      currentScreen =
        SCREEN_CLOCK;
    }


    // Alarm -> Hour +

    else if (
      currentScreen ==
      SCREEN_ALARM
    ) {

      alarmData.hour++;


      if (
        alarmData.hour >=
        24
      ) {

        alarmData.hour =
          0;
      }


      saveAlarm();
    }


    // Stopwatch -> Lap

    else if (
      currentScreen ==
      SCREEN_STOPWATCH
    ) {

      if (
        stopwatchRunning
      ) {

        recordLap();
      }
    }
  }


  // ==========================================================
  // B2 SHORT
  // ==========================================================

  if (
    b2 == BUTTON_SHORT
  ) {

    Serial.println(
      "BUTTON 2"
    );


    // Clock -> Alarm

    if (
      currentScreen ==
      SCREEN_CLOCK
    ) {

      currentScreen =
        SCREEN_ALARM;
    }


    // Environment -> Alarm

    else if (
      currentScreen ==
      SCREEN_SENSOR
    ) {

      currentScreen =
        SCREEN_ALARM;
    }


    // Alarm -> Minute +

    else if (
      currentScreen ==
      SCREEN_ALARM
    ) {

      alarmData.minute++;


      if (
        alarmData.minute >=
        60
      ) {

        alarmData.minute =
          0;
      }


      saveAlarm();
    }


    // Stopwatch -> Start/Stop

    else if (
      currentScreen ==
      SCREEN_STOPWATCH
    ) {

      if (
        stopwatchRunning
      ) {

        stopwatchStopFunction();

      } else {

        stopwatchStartFunction();
      }
    }
  }


  // ==========================================================
  // B3 SHORT
  // ==========================================================

  if (
    b3 == BUTTON_SHORT
  ) {

    Serial.println(
      "BUTTON 3"
    );


    // Alarm ringing -> Stop

    if (
      alarmRinging
    ) {

      stopAlarm();

      return;
    }


    // Clock -> Stopwatch

    if (
      currentScreen ==
      SCREEN_CLOCK
    ) {

      currentScreen =
        SCREEN_STOPWATCH;
    }


    // Alarm -> Toggle ON/OFF

    else if (
      currentScreen ==
      SCREEN_ALARM
    ) {

      alarmData.enabled =
        !alarmData.enabled;


      saveAlarm();


      Serial.print(
        "Alarm enabled = "
      );


      Serial.println(
        alarmData.enabled
          ? "YES"
          : "NO"
      );
    }


    // Stopwatch -> Reset

    else if (
      currentScreen ==
      SCREEN_STOPWATCH
    ) {

      stopwatchResetFunction();
    }
  }
}


// ============================================================
// DISPLAY UPDATE
// ============================================================

void updateDisplay() {

  display.clearDisplay();

  display.setTextColor(
    SSD1306_WHITE
  );


  if (
    alarmRinging
  ) {

    displayAlarmRinging();

  }

  else if (
    !deskActive
  ) {

    displaySleep();

  }

  else {

    switch (
      currentScreen
    ) {

      case SCREEN_CLOCK:

        displayClock();

        break;


      case SCREEN_SENSOR:

        displaySensor();

        break;


      case SCREEN_ALARM:

        displayAlarm();

        break;


      case SCREEN_STOPWATCH:

        displayStopwatch();

        break;
    }
  }


  display.display();
}


// ============================================================
// MAIN CLOCK DISPLAY
// ============================================================

void displayClock() {

  DateTime now =
    rtc.now();


  // ==========================================================
  // TIME
  // ==========================================================

  display.setTextSize(2);


  display.setCursor(
    10,
    0
  );


  display.printf(
    "%02d:%02d:%02d",
    now.hour(),
    now.minute(),
    now.second()
  );


  // ==========================================================
  // DATE
  // ==========================================================

  display.setTextSize(1);


  display.setCursor(
    18,
    19
  );


  display.printf(
    "%02d/%02d/%04d",
    now.day(),
    now.month(),
    now.year()
  );


  // ==========================================================
  // TEMPERATURE
  // ==========================================================

  display.setCursor(
    0,
    31
  );


  if (
    !isnan(temperature)
  ) {

    display.printf(
      "T:%.1fC",
      temperature
    );

  } else {

    display.print(
      "T:--"
    );
  }


  // ==========================================================
  // HUMIDITY
  // ==========================================================

  display.setCursor(
    65,
    31
  );


  if (
    !isnan(humidity)
  ) {

    display.printf(
      "H:%.1f%%",
      humidity
    );

  } else {

    display.print(
      "H:--"
    );
  }


  // ==========================================================
  // DESK STATUS
  // ==========================================================

  display.setCursor(
    0,
    43
  );


  if (
    pirMotion
  ) {

    display.print(
      "DESK: ACTIVE"
    );

  } else {

    display.print(
      "DESK: MONITOR"
    );
  }


  // ==========================================================
  // ALARM STATUS
  // ==========================================================

  display.setCursor(
    0,
    55
  );


  if (
    alarmSnoozed
  ) {

    display.print(
      "ALARM SNOOZED"
    );

  }

  else if (
    alarmData.enabled
  ) {

    display.printf(
      "ALARM ON %02d:%02d",
      alarmData.hour,
      alarmData.minute
    );

  }

  else {

    display.print(
      "ALARM OFF"
    );
  }
}


// ============================================================
// ENVIRONMENT DISPLAY
// ============================================================

void displaySensor() {

  display.setTextSize(1);


  // ==========================================================
  // TITLE
  // ==========================================================

  display.setCursor(
    0,
    0
  );


  display.println(
    "ENVIRONMENT"
  );


  // ==========================================================
  // CURRENT T
  // ==========================================================

  display.setCursor(
    0,
    11
  );


  if (
    !isnan(temperature)
  ) {

    display.printf(
      "T:%.1fC",
      temperature
    );

  } else {

    display.print(
      "T:--"
    );
  }


  // ==========================================================
  // CURRENT RH
  // ==========================================================

  display.setCursor(
    65,
    11
  );


  if (
    !isnan(humidity)
  ) {

    display.printf(
      "H:%.1f%%",
      humidity
    );

  } else {

    display.print(
      "H:--"
    );
  }


  // ==========================================================
  // COMFORT SCORE
  // ==========================================================

  display.setCursor(
    0,
    22
  );


  display.printf(
    "Score:%.0f",
    comfortScore
  );


  // ==========================================================
  // STATUS
  // ==========================================================

  display.setCursor(
    70,
    22
  );


  if (
    comfortStatus ==
    "COMFORTABLE"
  ) {

    display.print(
      "GOOD"
    );

  }

  else if (
    comfortStatus ==
    "WARM"
  ) {

    display.print(
      "WARM"
    );

  }

  else if (
    comfortStatus ==
    "HOT"
  ) {

    display.print(
      "HOT"
    );

  }

  else if (
    comfortStatus ==
    "VERY HUMID"
  ) {

    display.print(
      "V.HUMID"
    );

  }

  else if (
    comfortStatus ==
    "HUMID"
  ) {

    display.print(
      "HUMID"
    );

  }

  else if (
    comfortStatus ==
    "DRY"
  ) {

    display.print(
      "DRY"
    );

  }

  else if (
    comfortStatus ==
    "COLD"
  ) {

    display.print(
      "COLD"
    );

  }

  else {

    display.print(
      "OFF"
    );
  }


  // ==========================================================
  // PREDICTED TEMPERATURE
  // ==========================================================

  display.setCursor(
    0,
    33
  );


  if (
    !isnan(predictedTemperature)
  ) {

    display.printf(
      "Pred T:%.1fC",
      predictedTemperature
    );

  } else {

    display.print(
      "Pred T:--"
    );
  }


  // ==========================================================
  // PREDICTED HUMIDITY
  // ==========================================================

  display.setCursor(
    0,
    44
  );


  if (
    !isnan(predictedHumidity)
  ) {

    display.printf(
      "Pred H:%.1f%%",
      predictedHumidity
    );

  } else {

    display.print(
      "Pred H:--"
    );
  }


  // ==========================================================
  // WARNING
  // ==========================================================

  display.setCursor(
    0,
    55
  );


  if (
    predictiveWarning
  ) {

    display.print(
      "WARN:"
    );

    display.print(
      predictiveWarningText
    );

  } else {

    display.print(
      "Prediction:NORMAL"
    );
  }
}


// ============================================================
// ALARM DISPLAY
// ============================================================

void displayAlarm() {

  display.setTextSize(1);


  display.setCursor(
    0,
    0
  );


  display.println(
    "ALARM SETTINGS"
  );


  display.setTextSize(2);


  display.setCursor(
    30,
    14
  );


  display.printf(
    "%02d:%02d",
    alarmData.hour,
    alarmData.minute
  );


  display.setTextSize(1);


  display.setCursor(
    45,
    36
  );


  if (
    alarmData.enabled
  ) {

    display.print(
      "ALARM ON"
    );

  } else {

    display.print(
      "ALARM OFF"
    );
  }


  display.setCursor(
    0,
    48
  );


  display.print(
    "B1:HOUR B2:MIN"
  );


  display.setCursor(
    0,
    58
  );


  display.print(
    "B3:ON/OFF HOLD=HOME"
  );
}


// ============================================================
// ALARM RINGING DISPLAY
// ============================================================

void displayAlarmRinging() {

  display.setTextSize(2);


  display.setCursor(
    22,
    0
  );


  display.println(
    "ALARM!"
  );


  display.setTextSize(1);


  display.setCursor(
    35,
    22
  );


  display.printf(
    "%02d:%02d",
    alarmData.hour,
    alarmData.minute
  );


  display.setCursor(
    5,
    35
  );


  display.print(
    "B1 = SNOOZE"
  );


  display.setCursor(
    5,
    47
  );


  display.print(
    "B3 = STOP"
  );


  display.setCursor(
    5,
    59
  );


  display.print(
    "SNOOZE = 5 MIN"
  );
}


// ============================================================
// SLEEP DISPLAY
// ============================================================

void displaySleep() {

  display.setTextSize(2);


  display.setCursor(
    18,
    5
  );


  display.println(
    "SLEEP"
  );


  display.setTextSize(1);


  display.setCursor(
    18,
    30
  );


  display.println(
    "DESK INACTIVE"
  );


  display.setCursor(
    10,
    45
  );


  display.println(
    "PRESS B1 TO WAKE"
  );
}


// ============================================================
// STOPWATCH DISPLAY
// ============================================================

void displayStopwatch() {

  unsigned long elapsed;


  if (
    stopwatchRunning
  ) {

    elapsed =
      millis()
      -
      stopwatchStart
      +
      stopwatchElapsed;

  } else {

    elapsed =
      stopwatchElapsed;
  }


  unsigned long totalSeconds =
    elapsed /
    1000;


  unsigned long minutes =
    totalSeconds /
    60;


  unsigned long seconds =
    totalSeconds %
    60;


  unsigned long centiseconds =
    (
      elapsed %
      1000
    )
    /
    10;


  // ==========================================================
  // CURRENT TIME
  // ==========================================================

  display.setTextSize(2);


  display.setCursor(
    8,
    0
  );


  display.printf(
    "%02lu:%02lu",
    minutes,
    seconds
  );


  display.setTextSize(1);


  display.setCursor(
    90,
    7
  );


  display.printf(
    ".%02lu",
    centiseconds
  );


  // ==========================================================
  // STATUS
  // ==========================================================

  display.setCursor(
    0,
    22
  );


  if (
    stopwatchRunning
  ) {

    display.print(
      "RUNNING"
    );

  } else {

    display.print(
      "STOPPED"
    );
  }


  // ==========================================================
  // LAPS
  // ==========================================================

  if (
    lapCount == 0
  ) {

    display.setCursor(
      0,
      34
    );


    display.print(
      "No laps recorded"
    );

  } else {

    for (
      int i = 0;
      i < lapCount;
      i++
    ) {

      unsigned long lap =
        lapTimes[i];


      unsigned long lapMinutes =
        lap /
        60000;


      unsigned long lapSeconds =
        (
          lap /
          1000
        )
        %
        60;


      unsigned long lapCentiseconds =
        (
          lap %
          1000
        )
        /
        10;


      display.setCursor(
        0,
        34 +
        i * 9
      );


      display.printf(
        "L%d %02lu:%02lu.%02lu",
        i + 1,
        lapMinutes,
        lapSeconds,
        lapCentiseconds
      );
    }
  }
}


// ============================================================
// STOPWATCH START
// ============================================================

void stopwatchStartFunction() {

  if (
    !stopwatchRunning
  ) {

    stopwatchStart =
      millis();


    stopwatchRunning =
      true;


    Serial.println(
      "Stopwatch START"
    );
  }
}


// ============================================================
// STOPWATCH STOP
// ============================================================

void stopwatchStopFunction() {

  if (
    stopwatchRunning
  ) {

    stopwatchElapsed +=
      millis()
      -
      stopwatchStart;


    stopwatchRunning =
      false;


    Serial.println(
      "Stopwatch STOP"
    );
  }
}


// ============================================================
// STOPWATCH RESET
// ============================================================

void stopwatchResetFunction() {

  stopwatchRunning =
    false;


  stopwatchStart =
    0;


  stopwatchElapsed =
    0;


  lapCount =
    0;


  for (
    int i = 0;
    i < 3;
    i++
  ) {

    lapTimes[i] =
      0;
  }


  Serial.println(
    "Stopwatch RESET"
  );
}


// ============================================================
// RECORD LAP
// ============================================================

void recordLap() {

  if (
    !stopwatchRunning
  ) {

    return;
  }


  if (
    lapCount >= 3
  ) {

    Serial.println(
      "Maximum 3 laps reached."
    );


    return;
  }


  unsigned long currentElapsed =
    millis()
    -
    stopwatchStart
    +
    stopwatchElapsed;


  lapTimes[
    lapCount
  ] =
    currentElapsed;


  lapCount++;


  Serial.print(
    "Lap "
  );


  Serial.print(
    lapCount
  );


  Serial.print(
    " = "
  );


  Serial.print(
    currentElapsed
  );


  Serial.println(
    " ms"
  );
}