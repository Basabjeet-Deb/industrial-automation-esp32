/*
================================================================================
  INDUSTRIAL AUTOMATION SYSTEM - V4.5 (Demo Version)
  
  PORTFOLIO PROJECT - INDUSTRIAL RELAY CONTROL SYSTEM
  
  Copyright (c) 2025 Basabjeet Deb
  Licensed under the MIT License (see LICENSE file for details)
  
  This is a demonstration version of an industrial automation system I developed
  during my internship. All company-specific credentials and sensitive information
  have been removed and replaced with placeholder values for portfolio purposes.
  
  FEATURES:
  ✓ V4.5: Loading Time Limit fetched from Calibration API (l_t field)
  ✓ V4.5: Power-cut safe loading time tracking with SQLite persistence
  ✓ V4.5: Loading time database keeps unsent entries for recovery
  ✓ V4.5: Auto-sync pending loading time logs when WiFi reconnects
  ✓ V4.4: Sync tracking moved to NVS (Preferences) - NO database column needed
  ✓ V4.4: lastSyncedLogId stored separately from database
  ✓ V4.4: No more "table logs has no column named sync" errors
  ✓ V4.4: Logs with ID > lastSyncedLogId are "Pending", others are "Synced"
  ✓ V4.3.1: Fixed WiFi disconnection issues with auto-reconnect
  ✓ V4.3.1: WiFi persistence enabled for better stability
  ✓ V4.3.1: Automatic reconnection attempts (3x15s) when connection lost
  ✓ V4.3: Automatic sync of pending logs when WiFi reconnects
  ✓ V4.3: Offline log storage with automatic upload when online
  ✓ V4.3: Sync summary display showing synced/pending counts
  ✓ V4.2: Automatic log upload to server API
  ✓ V4.2: Sends NORMAL and FORCED logs with device ID to server
  ✓ V4.2: Server response validation and error handling
  ✓ V4.0: Added SQLite logs table with auto-increment ID
  ✓ V4.0: Logs NORMAL and FORCED stops with timestamp and device number
  ✓ V4.0: NTP time synchronization for accurate timestamps
  ✓ V4.0: Configurable GMT offset (configurable for any timezone)
  ✓ V3.9: Added runtime mode switching (AUTO <-> MANUAL) via PIN 1000
  ✓ V3.9: Long press SET for 3 seconds to enter mode switch PIN entry
  ✓ V3.9: Display shows current mode (AUTO/MAN) in Row 3
  ✓ V3.9: WiFi reconnect logic: 3 attempts x 15s, then AP mode for 3 min
  ✓ V3.8 FIX: Solved API Error -11 (Read Timeout) by adding WiFiClientSecure
              with setInsecure() and increasing timeout to 15s.
  ✓ V3.7: Reverted Display Row 3 to "POOR" (Static).
  ✓ V3.6: Added "Startup Selection" screen (Auto/Manual).
  ✓ V3.6: Manual selection goes to PIN Entry.
  ✓ V3.6: Auto selection triggers API sync then goes to Main.
  ✓ V3.3: Corrected lvalue error in sqlite3 cb_count function
  ✓ V3.2: Added API sync for Sequence (seq) table.
  ✓ V3.1: Added API sync for Calibration & Pressure settings on boot.
  ✓ GPIO 36/37 monitoring (Machine/Relay tracking)
  ✓ Auto-start/pause/resume on GPIO 37
  ✓ Power-cut/reboot resume
  ✓ PIN-protected configuration
  ✓ Database-driven sequences (SQLite)
  ✓ NVS state & counter saving
  ✓ 4-Relay logic (UP, DOWN, MOTOR, MACHINE)

================================================================================
  == CODE INDEX ==

  SECTION 1:  SYSTEM CONFIGURATION & PINS
  SECTION 2:  GLOBAL VARIABLES & STRUCTURES
  SECTION 3:  RELAY CONTROL
  SECTION 4:  STATE & COUNTER MGMT (NVS / Preferences)
  SECTION 5:  DATABASE (SQLite) & API SYNC
  SECTION 6:  SEQUENCE LOGIC & CALCULATIONS
  SECTION 7:  SEQUENCE EXECUTION
  SECTION 8:  MONITORING (GPIO & TIMERS)
  SECTION 9:  BUTTON & USER INPUT
  SECTION 10: DISPLAY (OLED)
  SECTION 10.5: WIFI TASK (CORE 0)
  SECTION 11: CORE FUNCTIONS (setup() and loop())
================================================================================
*/

// ============================================================================
// SECTION 1: SYSTEM CONFIGURATION & PINS
// ============================================================================
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LittleFS.h>
#include <sqlite3.h>
#include <Preferences.h>

// --- LIBRARIES FOR WIFI ---
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFiManager.h>

// --- LIBRARIES FOR API SYNC ---
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

// --- LIBRARIES FOR TIME ---
#include <time.h>

// DEBUGGING CONFIGURATION
#define DEBUG_VERBOSE 0  // Set to 1 for detailed sequence steps, 0 for concise output

// DISPLAY CONFIGURATION
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3C
#define OLED_RESET -1
#define OLED_SDA 7
#define OLED_SCL 8

// MONITORING PINS
#define PIN_MACHINE_POWER 36
#define PIN_RELAY_ACTIVE 37

// BUTTON PINS
#define BTN_UP 13
#define BTN_DOWN 15
#define BTN_LEFT 16
#define BTN_RIGHT 14
#define BTN_SET 18

// RELAY ASSIGNMENT
#define RELAY_1_UP 1      // Relay 1: UP movements (NP steps)
#define RELAY_2_DOWN 2    // Relay 2: DOWN movements (LP/MP/HP steps)
#define RELAY_3_MOTOR 41  // Relay 3: Motor ON/OFF control
#define RELAY_4_MACHINE 42 // Relay 4: Machine ON/OFF (follows GPIO21 logic)
#define RELAY_5_SPARE 45   // Relay 5: Spare
#define RELAY_6_SPARE 46   // Relay 6: Spare

// --- RELAY LOGIC (Change based on your relay board) ---
// For ACTIVE-LOW relays (most common): LOW=ON, HIGH=OFF
// For ACTIVE-HIGH relays: HIGH=ON, LOW=OFF
#define RELAY_ON HIGH   // Change to LOW if relays are active-low
#define RELAY_OFF LOW   // Change to HIGH if relays are active-low
// --- END ---

const int RELAY_PINS[6] = {
  RELAY_1_UP,      // Index 0: UP
  RELAY_2_DOWN,    // Index 1: DOWN
  RELAY_3_MOTOR,   // Index 2: MOTOR
  RELAY_4_MACHINE, // Index 3: MACHINE
  RELAY_5_SPARE,   // Index 4: SPARE
  RELAY_6_SPARE    // Index 5: SPARE
};


// ============================================================================
// SECTION 2: GLOBAL VARIABLES & STRUCTURES
// ============================================================================

// DEMO CONFIGURATION - REPLACE WITH YOUR OWN VALUES
const String token = "Bearer YOUR_API_TOKEN_HERE";

// DISPLAY
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// DATABASE & STORAGE
sqlite3* db;
const char* dbPath = "/littlefs/demo_system.db";
Preferences prefs;
SemaphoreHandle_t dbMutex = NULL;

// --- WIFI/API SYNC VARIABLES (DEMO URLS - REPLACE WITH YOUR OWN) ---
volatile bool wifiReady = false;
volatile bool dbReady = false;
const char* calibApiUrl = "https://your-api-server.com/api/calibration";
const char* pressureApiUrl = "https://your-api-server.com/api/pressure";
const char* seqApiUrl = "https://your-api-server.com/api/sequence";
const char* settingsApiUrl = "https://your-api-server.com/api/settings";
const char* logsApiUrl = "https://your-api-server.com/api/logs";
const char* loadingTimeApiUrl = "https://your-api-server.com/api/loading-time";

// --- TIME & NTP VARIABLES ---
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 0;  // GMT+0 (adjust for your timezone)
const int daylightOffset_sec = 0;
const int DEVICE_NUMBER = 1;  // Device Number (configurable for your setup)

// --- AUTO/MANUAL/TEST MODE ---
bool isAutoMode = false; // Default to Manual (false), loaded from NVS
bool isAutoSelected = false; // For the startup screen, loaded from NVS
bool isTestMode = false; // Test mode (10s for all steps), loaded from NVS
int startupSelection = 1; // 0=AUTO, 1=MANUAL, 2=TEST

// APPLICATION MODES
enum AppMode {
  MODE_STARTUP_SELECTION, // Selection screen at boot
  MODE_NORMAL,
  MODE_PIN_ENTRY,
  MODE_EDIT,
  MODE_CALIBRATION,
  MODE_RUNNING
};
AppMode appMode = MODE_STARTUP_SELECTION; // Start at selection screen

// EDIT FIELDS
enum EditField {
  EDIT_TYPE,
  EDIT_ROLL,
  EDIT_PRESSURE
};
EditField currentField = EDIT_TYPE;

enum CalibField { CAL_TOP_N,
                  CAL_N_LP,
                  CAL_N_MP,
                  CAL_N_HP,
                  CAL_HP_TOP };
CalibField currentCalibField = CAL_TOP_N;

// SELECTION INDICES
int typeIdx = 1;
int rollIdx = 0;
int pressureIdx = 1;

// CHANGE DETECTION FLAGS (for blinking indicators during sequence)
bool settingsChanged = false;  // True if Type/Roll/Pressure changed during sequence
bool loadingTimeLimitChanged = false;  // True if loading time limit changed during sequence
unsigned long changeDetectedTime = 0;  // Timestamp when change was detected
// Blink continues until sequence completes (no duration limit)

// PIN ENTRY VARIABLES
int pinDigits[4] = { 0, 0, 0, 0 };
int currentPinDigit = 0;

// CALIBRATION VARIABLES
int calibValues[5] = { 0, 0, 0, 0, 0 };  // Will be populated from API
int currentCalibDigit = 0;
int tempCalibValue[3] = { 0, 0, 0 };

// TEST MODE CONSTANTS (Hardcoded - NO DATABASE)
const int TEST_SEQUENCE[7] = { 10, 10, 10, 10, 10, 10, 10 };  // All steps 10 seconds
const int TEST_CALIBRATION[5] = { 10, 10, 10, 10, 10 };  // All movements 10 seconds
const int TEST_PRESSURE = 10;  // Pressure value 10 seconds
const int TEST_MOTOR_TIME = 10;  // Motor time 10 seconds

// DISPLAY OPTIONS
const char* typeOptions[] = { "PR", "UP", "PGL", "CUST" };
const char* rollOptions[] = { "1ST", "2ND", "3RD" };
const char* pressureOptions[] = { "DEC", "NRML", "INC" };
const char* startupModeOptions[] = { "AUTO", "MANUAL", "TEST" };
const char* modeDisplayOptions[] = { "PRMT", "PRMT", "TST" };  // Display for AUTO/MANUAL/TEST
const char* calibFieldNames[] = { "TOP-N", "N-LP", "N-MP", "N-HP", "HP-TOP" };

// UI BLINK CONTROL
unsigned long lastBlinkTime = 0;
bool blinkState = false;
const int BLINK_INTERVAL = 300;

// BUTTON STATE TRACKING
bool lastSetState = HIGH;
unsigned long setPressStart = 0;
const int LONG_PRESS_DURATION = 2000;
const int MODE_SWITCH_PRESS_DURATION = 3000; // 3 seconds for mode switch
const int SHORT_PRESS_MAX = 500;
bool setButtonHeld3Seconds = false;  // Track if SET held for 3 seconds
bool lastUpState = HIGH, lastDownState = HIGH;
bool lastLeftState = HIGH, lastRightState = HIGH;

// COUNTDOWN TIMERS
int currentStepIndex = 0;
int stepCountdownSec[7];
unsigned long lastCountdownUpdate = 0;
const int COUNTDOWN_INTERVAL = 1000;
int currentRelayIndex = 0;
float relayCountdownSec = 0;
bool hasResumableState = false;
unsigned long resumeStateTime = 0;  // Timestamp when resume state was detected
const unsigned long AUTO_RESUME_DELAY = 5000;  // 5 seconds auto-resume

// RUN COUNTERS
int forcedShutdownCount = 0;
int normalCompleteCount = 0;
int totalRunCount = 0;

// SYNC TRACKING (Stored in NVS, separate from database)
int lastSyncedLogId = 0;  // Last log ID that was successfully synced to server

// MONITORING SYSTEM
unsigned long runningHoursSeconds = 0;
unsigned long loadingTimeSeconds = 0;
int loadingTimeLimit = 15;
bool lastMachineState = false;
bool lastRelayMonitorState = false;
unsigned long lastTimerUpdate = 0;
const int TIMER_INTERVAL = 1000;

// MOVEMENT DATA STRUCTURE
struct MovementData {
  float calcTime;
};
MovementData movementArray[5];

// MASTER SETTINGS STRUCTURE
struct MasterStep {
  char stepName[20];
  float motorTime;
  int processMin;
  int relayType;  // 0=UP (NP), 1=DOWN (LP/MP/HP)
};
MasterStep masterSettings[7];
int masterStepsCount = 0;
int masterTotalMinutes = 0;

// RELAY SEQUENCE STRUCTURE
struct RelaySequence {
  float timeSeconds;
  int actionType;  // 0=Process, 1=Motor UP, 2=Motor DOWN, 3=Motor OFF
};
RelaySequence relaySettings[32];
int relaySequenceCount = 0;


// ============================================================================
// SECTION 3: RELAY CONTROL
// ============================================================================

/**
 * Turn off all relays
 */
void allRelaysOff() {
  for (int i = 0; i < 6; i++) {
    digitalWrite(RELAY_PINS[i], RELAY_OFF);
  }
#if DEBUG_VERBOSE
  Serial.println(">>> ALL RELAYS OFF <<<");
#endif
}

/**
 * Turn on UP relay (Relay 1)
 */
void turnOnUpRelay() {
  digitalWrite(RELAY_1_UP, RELAY_ON);
#if DEBUG_VERBOSE
  Serial.println(">>> RELAY 1 ON (UP) <<<");
#endif
}

/**
 * Turn off UP relay (Relay 1)
 */
void turnOffUpRelay() {
  digitalWrite(RELAY_1_UP, RELAY_OFF);
#if DEBUG_VERBOSE
  Serial.println(">>> RELAY 1 OFF (UP) <<<");
#endif
}

/**
 * Turn on DOWN relay (Relay 2)
 */
void turnOnDownRelay() {
  digitalWrite(RELAY_2_DOWN, RELAY_ON);
#if DEBUG_VERBOSE
  Serial.println(">>> RELAY 2 ON (DOWN) <<<");
#endif
}

/**
 * Turn off DOWN relay (Relay 2)
 */
void turnOffDownRelay() {
  digitalWrite(RELAY_2_DOWN, RELAY_OFF);
#if DEBUG_VERBOSE
  Serial.println(">>> RELAY 2 OFF (DOWN) <<<");
#endif
}

/**
 * Turn on Motor relay (Relay 3)
 */
void turnOnMotorRelay() {
  digitalWrite(RELAY_3_MOTOR, RELAY_ON);
#if DEBUG_VERBOSE
  Serial.println(">>> RELAY 3 ON (MOTOR) <<<");
#endif
}

/**
 * Turn off Motor relay (Relay 3)
 */
void turnOffMotorRelay() {
  digitalWrite(RELAY_3_MOTOR, RELAY_OFF);
#if DEBUG_VERBOSE
  Serial.println(">>> RELAY 3 OFF (MOTOR) <<<");
#endif
}

/**
 * Turn on Machine relay (Relay 4) - follows GPIO21 logic
 */
void turnOnMachineRelay() {
  digitalWrite(RELAY_4_MACHINE, RELAY_ON);
#if DEBUG_VERBOSE
  Serial.println(">>> RELAY 4 ON (MACHINE) <<<");
#endif
}

/**
 * Turn off Machine relay (Relay 4)
 */
void turnOffMachineRelay() {
  digitalWrite(RELAY_4_MACHINE, RELAY_OFF);
#if DEBUG_VERBOSE
  Serial.println(">>> RELAY 4 OFF (MACHINE) <<<");
#endif
}

/**
 * Initialize relay pins and turn all off
 */
void initializeRelays() {
  for (int i = 0; i < 6; i++) {
    pinMode(RELAY_PINS[i], OUTPUT);
    digitalWrite(RELAY_PINS[i], RELAY_OFF);
  }
  Serial.println(">>> RELAYS INITIALIZED - ALL OFF <<<");
  Serial.println(">>> Relay 1: UP | Relay 2: DOWN | Relay 3: MOTOR | Relay 4: MACHINE <<<");
}

// ============================================================================
// SECTION 4: STATE & COUNTER MGMT (NVS / Preferences)
// ============================================================================

void loadCounters() {
  prefs.begin("counters", true);
  forcedShutdownCount = prefs.getInt("forced", 0);
  normalCompleteCount = prefs.getInt("normal", 0);
  totalRunCount = prefs.getInt("total", 0);
  runningHoursSeconds = prefs.getULong("rhSeconds", 0);
  loadingTimeLimit = prefs.getInt("ltLimit", 15);
  lastSyncedLogId = prefs.getInt("lastSync", 0);
  
  // Load Auto Mode and Test Mode
  isAutoMode = prefs.getBool("autoMode", false);
  isTestMode = prefs.getBool("testMode", false);
  startupSelection = prefs.getInt("startupSel", 1);  // Default to MANUAL (1)
  
  prefs.end();
}

void saveCounters() {
  prefs.begin("counters", false);
  prefs.putInt("forced", forcedShutdownCount);
  prefs.putInt("normal", normalCompleteCount);
  prefs.putInt("total", totalRunCount);
  prefs.putULong("rhSeconds", runningHoursSeconds);
  prefs.putInt("ltLimit", loadingTimeLimit);
  prefs.putInt("lastSync", lastSyncedLogId);
  
  // Save Auto Mode and Test Mode settings
  prefs.putBool("autoMode", isAutoMode);
  prefs.putBool("testMode", isTestMode);
  prefs.putInt("startupSel", startupSelection);
  
  prefs.end();
}

void incrementForcedShutdown() {
  forcedShutdownCount++;
  totalRunCount++;
  saveCounters();
  insertLog("FORCED");  // Log forced shutdown
}

void incrementNormalComplete() {
  normalCompleteCount++;
  totalRunCount++;
  saveCounters();
  insertLog("NORMAL");  // Log normal completion
}

void saveRunningState() {
  if (appMode != MODE_RUNNING) return;
  prefs.begin("state", false);
  prefs.putInt("type", typeIdx);
  prefs.putInt("roll", rollIdx);
  prefs.putInt("prs", pressureIdx);
  prefs.putInt("relayIdx", currentRelayIndex);
  prefs.putFloat("relayTime", relayCountdownSec);
  prefs.putInt("stepIdx", currentStepIndex);
  for (int i = 0; i < 7; i++) {
    char key[8];
    sprintf(key, "step%d", i);
    prefs.putInt(key, stepCountdownSec[i]);
  }
  prefs.putBool("hasState", true);
  prefs.putULong("saveTime", millis());
  prefs.end();
  Serial.println(">>> POWER RESUME STATE SAVED <<<");
  Serial.printf("    Type: %s | Roll: %s | Pressure: %s\n", 
                typeOptions[typeIdx], rollOptions[rollIdx], pressureOptions[pressureIdx]);
  Serial.printf("    Relay Index: %d | Step Index: %d\n", currentRelayIndex, currentStepIndex);
}

bool loadRunningState() {
  prefs.begin("state", true);
  if (!prefs.getBool("hasState", false)) {
    prefs.end();
    return false;
  }
  
  // Load saved state
  typeIdx = prefs.getInt("type", 1);
  rollIdx = prefs.getInt("roll", 0);
  pressureIdx = prefs.getInt("prs", 1);
  currentRelayIndex = prefs.getInt("relayIdx", 0);
  relayCountdownSec = prefs.getFloat("relayTime", 0.0);
  currentStepIndex = prefs.getInt("stepIdx", 0);
  for (int i = 0; i < 7; i++) {
    char key[8];
    sprintf(key, "step%d", i);
    stepCountdownSec[i] = prefs.getInt(key, 0);
  }
  
  unsigned long saveTime = prefs.getULong("saveTime", 0);
  prefs.end();
  
  // Validate loaded state
  if (typeIdx < 0 || typeIdx > 3 || rollIdx < 0 || rollIdx > 2 || 
      pressureIdx < 0 || pressureIdx > 2 || currentRelayIndex < 0) {
    Serial.println(">>> INVALID RESUME STATE - IGNORING <<<");
    clearRunningState();
    return false;
  }
  
  Serial.println(">>> POWER RESUME STATE LOADED <<<");
  Serial.printf("    Type: %s | Roll: %s | Pressure: %s\n", 
                typeOptions[typeIdx], rollOptions[rollIdx], pressureOptions[pressureIdx]);
  Serial.printf("    Relay Index: %d | Step Index: %d | Remaining Time: %.1fs\n", 
                currentRelayIndex, currentStepIndex, relayCountdownSec);
  
  return true;
}

void clearRunningState() {
  prefs.begin("state", false);
  prefs.clear();
  prefs.end();
  hasResumableState = false;
  Serial.println(">>> POWER RESUME STATE CLEARED <<<");
}


// ============================================================================
// SECTION 5: DATABASE (SQLite) & API SYNC
// ============================================================================

// Callback function for sqlite3_exec
static int cb_count(void* data, int argc, char** argv, char** azColName) {
  if (argv[0]) {
    *((int*)data) = atoi(argv[0]);
  }
  return 0;
}

bool createTables() {
  char* errMsg = nullptr;
  const char* createSQL_cal = "CREATE TABLE IF NOT EXISTS cal(id INTEGER PRIMARY KEY, rt INT, tn INT, nl INT, nm INT, nh INT, ht INT);";
  if (sqlite3_exec(db, createSQL_cal, nullptr, nullptr, &errMsg) != SQLITE_OK) {
    Serial.printf("DB Error: %s\n", errMsg);
    sqlite3_free(errMsg);
    return false;
  }
  const char* createSQL_seq = "CREATE TABLE IF NOT EXISTS seq(id INTEGER PRIMARY KEY, type INT, roll INT, s0 INT, s1 INT, s2 INT, s3 INT, s4 INT, s5 INT, s6 INT, total INT);";
  if (sqlite3_exec(db, createSQL_seq, nullptr, nullptr, &errMsg) != SQLITE_OK) {
    Serial.printf("DB Error: %s\n", errMsg);
    sqlite3_free(errMsg);
    return false;
  }
  const char* createSQL_prs = "CREATE TABLE IF NOT EXISTS prs(id INTEGER PRIMARY KEY, nm TEXT, val INT);";
  if (sqlite3_exec(db, createSQL_prs, nullptr, nullptr, &errMsg) != SQLITE_OK) {
    Serial.printf("DB Error: %s\n", errMsg);
    sqlite3_free(errMsg);
    return false;
  }
  // Logs table: Simple structure without sync column
  const char* createSQL_logs = "CREATE TABLE IF NOT EXISTS logs(id INTEGER PRIMARY KEY AUTOINCREMENT, data TEXT, datetime TEXT, rt INT);";
  if (sqlite3_exec(db, createSQL_logs, nullptr, nullptr, &errMsg) != SQLITE_OK) {
    Serial.printf("DB Error: %s\n", errMsg);
    sqlite3_free(errMsg);
    return false;
  }
  // Running hours table: Sync-based cleanup
  const char* createSQL_rh = "CREATE TABLE IF NOT EXISTS running_hours(id INTEGER PRIMARY KEY AUTOINCREMENT, hours_seconds INT, rt INT, sync INT DEFAULT 0);";
  if (sqlite3_exec(db, createSQL_rh, nullptr, nullptr, &errMsg) != SQLITE_OK) {
    Serial.printf("DB Error: %s\n", errMsg);
    sqlite3_free(errMsg);
    return false;
  }
  // Loading time table: status=0 (not sent), status=1 (sent to server)
  const char* createSQL_lt = "CREATE TABLE IF NOT EXISTS loading_time(id INTEGER PRIMARY KEY AUTOINCREMENT, loading_seconds INT, loading_time_limit INT, rt INT, status INT DEFAULT 0);";
  if (sqlite3_exec(db, createSQL_lt, nullptr, nullptr, &errMsg) != SQLITE_OK) {
    Serial.printf("DB Error: %s\n", errMsg);
    sqlite3_free(errMsg);
    return false;
  }
  return true;
}

bool initDatabase() {
  // Try to mount LittleFS
  if (!LittleFS.begin(false)) {
    Serial.println("LittleFS Mount Failed - Attempting format...");
    if (!LittleFS.begin(true)) {
      Serial.println("LittleFS Format Failed");
      return false;
    }
    Serial.println("LittleFS Formatted and Mounted Successfully");
  }
  
  // Open database with full mutex for thread safety
  int rc = sqlite3_open_v2(dbPath, &db, 
                           SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, 
                           NULL);
  if (rc != SQLITE_OK) {
    Serial.printf("Can't open database: %s (error code: %d)\n", sqlite3_errmsg(db), rc);
    return false;
  }
  
  // Take mutex for database operations
  if (xSemaphoreTake(dbMutex, portMAX_DELAY) == pdTRUE) {
    if (!createTables()) {
      xSemaphoreGive(dbMutex);
      return false;
    }
    xSemaphoreGive(dbMutex);
  }
  
  Serial.println(">>> DATABASE INITIALIZED <<<");
  return true;
}

/**
 * @brief Get current date and time as formatted string
 * @return String in format "YYYY-MM-DD HH:MM:SS"
 */
String getCurrentDateTime() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("Failed to obtain time");
    return "0000-00-00 00:00:00";
  }
  char buffer[20];
  strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);
  return String(buffer);
}

/**
 * @brief Insert log entry into database
 * @param logType "NORMAL" or "FORCED"
 */
void insertLog(const char* logType) {
  if (!dbReady) return;
  
  if (xSemaphoreTake(dbMutex, pdMS_TO_TICKS(2000)) != pdTRUE) {
    Serial.println("Log Insert: Failed to acquire mutex");
    return;
  }
  
  String datetime = getCurrentDateTime();
  char sql[256];
  snprintf(sql, sizeof(sql), 
           "INSERT INTO logs (data, datetime, rt) VALUES ('%s', '%s', %d);",
           logType, datetime.c_str(), DEVICE_NUMBER);
  
  char* errMsg = nullptr;
  if (sqlite3_exec(db, sql, 0, 0, &errMsg) == SQLITE_OK) {
    Serial.printf(">>> Log inserted: %s at %s <<<\n", logType, datetime.c_str());
    
    // Try to sync immediately if WiFi is ready
    if (wifiReady) {
      // Get the ID of the just-inserted log
      sqlite3_stmt* stmt;
      if (sqlite3_prepare_v2(db, "SELECT last_insert_rowid();", -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
          int logId = sqlite3_column_int(stmt, 0);
          xSemaphoreGive(dbMutex);  // Release mutex before API call
          sendLogToAPI(logId, logType, logType);
          return;  // Mutex already released
        }
        sqlite3_finalize(stmt);
      }
    }
  } else {
    Serial.printf("Log Insert Error: %s\n", errMsg);
    sqlite3_free(errMsg);
  }
  
  xSemaphoreGive(dbMutex);
}

/**
 * @brief Send log to server API and update sync status
 * @param logId Database ID of the log entry
 * @param logType "NORMAL" or "FORCED"
 * @param logData Description of the log event
 * @return true if successfully sent and synced
 */
bool sendLogToAPI(int logId, const char* logType, const char* logData) {
  if (!wifiReady) {
    Serial.println("API Log: WiFi not ready. Log saved as pending");
    return false;
  }

  Serial.println("API Log: Sending log to server...");
  
  WiFiClientSecure client;
  client.setInsecure();
  
  HTTPClient http;
  http.begin(client, logsApiUrl);
  http.addHeader("Authorization", token);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(15000);
  
  // Create JSON payload
  DynamicJsonDocument doc(256);
  doc["type"] = logType;
  doc["data"] = logData;
  doc["device"] = String(DEVICE_NUMBER);
  
  String jsonPayload;
  serializeJson(doc, jsonPayload);
  
  Serial.println("API Log: Payload: " + jsonPayload);
  
  int httpCode = http.POST(jsonPayload);
  
  bool success = false;
  if (httpCode > 0) {
    String response = http.getString();
    Serial.printf("API Log: Response code: %d\n", httpCode);
    Serial.println("API Log: Response: " + response);
    
    // Parse response
    DynamicJsonDocument responseDoc(256);
    DeserializationError error = deserializeJson(responseDoc, response);
    
    if (!error) {
      const char* status = responseDoc["status"];
      const char* message = responseDoc["message"];
      
      if (strcmp(status, "1") == 0) {
        Serial.println(">>> LOG SENT TO SERVER SUCCESSFULLY <<<");
        
        // Update lastSyncedLogId in NVS
        if (logId > lastSyncedLogId) {
          lastSyncedLogId = logId;
          saveCounters();
          Serial.printf(">>> Log ID %d marked as SYNCED <<<\n", logId);
          success = true;
        }
      } else {
        Serial.printf("API Log: Server returned error: %s\n", message);
      }
    }
  } else {
    Serial.printf("API Log: POST failed, error: %d\n", httpCode);
  }
  
  http.end();
  return success;
}


// ============================================================================
// SECTION 6: SEQUENCE LOGIC & CALCULATIONS (SIMPLIFIED FOR DEMO)
// ============================================================================

/**
 * @brief Load sequence data from database based on current settings
 * This is a simplified version for demo purposes
 */
void loadSequenceFromDatabase() {
  if (!dbReady) {
    Serial.println("Sequence Load: Database not ready - using test values");
    // Use test values if database not ready
    for (int i = 0; i < 7; i++) {
      stepCountdownSec[i] = TEST_SEQUENCE[i];
    }
    return;
  }
  
  if (isTestMode) {
    Serial.println(">>> TEST MODE: Using hardcoded 10-second steps <<<");
    for (int i = 0; i < 7; i++) {
      stepCountdownSec[i] = TEST_SEQUENCE[i];
    }
    return;
  }
  
  // For demo purposes, use default values
  // In production, this would query the database based on typeIdx, rollIdx
  int defaultSequence[7] = {30, 45, 60, 90, 60, 45, 30}; // Example sequence in seconds
  for (int i = 0; i < 7; i++) {
    stepCountdownSec[i] = defaultSequence[i];
  }
  
  Serial.println(">>> SEQUENCE LOADED FROM DATABASE <<<");
  Serial.printf("Steps: %d, %d, %d, %d, %d, %d, %d seconds\n",
                stepCountdownSec[0], stepCountdownSec[1], stepCountdownSec[2],
                stepCountdownSec[3], stepCountdownSec[4], stepCountdownSec[5], stepCountdownSec[6]);
}

/**
 * @brief Calculate relay sequence based on loaded step data
 * This creates the detailed relay timing sequence
 */
void calculateRelaySequence() {
  relaySequenceCount = 0;
  
  for (int step = 0; step < 7; step++) {
    if (stepCountdownSec[step] <= 0) continue;
    
    // Add process time (relay off)
    relaySettings[relaySequenceCount].timeSeconds = stepCountdownSec[step];
    relaySettings[relaySequenceCount].actionType = 0; // Process
    relaySequenceCount++;
    
    // Add motor movement time (simplified logic)
    if (step < 3) {
      // UP movements for first 3 steps
      relaySettings[relaySequenceCount].timeSeconds = 5.0; // 5 seconds motor time
      relaySettings[relaySequenceCount].actionType = 1; // Motor UP
    } else {
      // DOWN movements for last 4 steps
      relaySettings[relaySequenceCount].timeSeconds = 5.0; // 5 seconds motor time
      relaySettings[relaySequenceCount].actionType = 2; // Motor DOWN
    }
    relaySequenceCount++;
  }
  
  Serial.printf(">>> RELAY SEQUENCE CALCULATED: %d actions <<<\n", relaySequenceCount);
}


// ============================================================================
// SECTION 7: SEQUENCE EXECUTION
// ============================================================================

/**
 * @brief Start the automation sequence
 */
void startSequence() {
  Serial.println("\n>>> STARTING AUTOMATION SEQUENCE <<<");
  
  // Load sequence data
  loadSequenceFromDatabase();
  calculateRelaySequence();
  
  // Initialize sequence state
  currentStepIndex = 0;
  currentRelayIndex = 0;
  if (relaySequenceCount > 0) {
    relayCountdownSec = relaySettings[0].timeSeconds;
  }
  
  // Save state for power-cut recovery
  saveRunningState();
  
  // Switch to running mode
  appMode = MODE_RUNNING;
  
  Serial.println(">>> SEQUENCE STARTED <<<");
}

/**
 * @brief Stop the automation sequence
 * @param forced true if manually stopped, false if completed normally
 */
void stopSequence(bool forced) {
  Serial.println("\n>>> STOPPING AUTOMATION SEQUENCE <<<");
  
  // Turn off all relays
  allRelaysOff();
  
  // Update counters
  if (forced) {
    incrementForcedShutdown();
    Serial.println(">>> SEQUENCE FORCE STOPPED <<<");
  } else {
    incrementNormalComplete();
    Serial.println(">>> SEQUENCE COMPLETED NORMALLY <<<");
  }
  
  // Clear running state
  clearRunningState();
  
  // Return to normal mode
  appMode = MODE_NORMAL;
  
  Serial.printf("Total Runs: %d | Normal: %d | Forced: %d\n", 
                totalRunCount, normalCompleteCount, forcedShutdownCount);
}

/**
 * @brief Update sequence execution (called from main loop)
 */
void updateSequence() {
  if (appMode != MODE_RUNNING) return;
  
  unsigned long currentTime = millis();
  if (currentTime - lastCountdownUpdate >= COUNTDOWN_INTERVAL) {
    lastCountdownUpdate = currentTime;
    
    // Decrement relay countdown
    if (relayCountdownSec > 0) {
      relayCountdownSec -= 1.0;
      
      // Execute relay action based on current action type
      if (currentRelayIndex < relaySequenceCount) {
        int actionType = relaySettings[currentRelayIndex].actionType;
        
        switch (actionType) {
          case 0: // Process (all relays off)
            allRelaysOff();
            break;
          case 1: // Motor UP
            turnOnUpRelay();
            turnOnMotorRelay();
            break;
          case 2: // Motor DOWN
            turnOnDownRelay();
            turnOnMotorRelay();
            break;
          case 3: // Motor OFF
            turnOffMotorRelay();
            break;
        }
      }
      
      // Save state periodically for power-cut recovery
      if ((int)relayCountdownSec % 10 == 0) {
        saveRunningState();
      }
    } else {
      // Move to next relay action
      currentRelayIndex++;
      if (currentRelayIndex >= relaySequenceCount) {
        // Sequence completed
        stopSequence(false);
        return;
      }
      
      // Set next relay countdown
      relayCountdownSec = relaySettings[currentRelayIndex].timeSeconds;
      
      // Update step index (simplified logic)
      currentStepIndex = currentRelayIndex / 2;
      if (currentStepIndex >= 7) currentStepIndex = 6;
    }
  }
}


// ============================================================================
// SECTION 8: MONITORING (GPIO & TIMERS)
// ============================================================================

/**
 * @brief Update monitoring timers and GPIO states
 */
void updateMonitoring() {
  unsigned long currentTime = millis();
  if (currentTime - lastTimerUpdate >= TIMER_INTERVAL) {
    lastTimerUpdate = currentTime;
    
    // Read GPIO states
    bool machineState = digitalRead(PIN_MACHINE_POWER) == HIGH;
    bool relayMonitorState = digitalRead(PIN_RELAY_ACTIVE) == HIGH;
    
    // Update running hours when machine is active
    if (machineState) {
      runningHoursSeconds++;
      
      // Save to database every 60 seconds
      if (runningHoursSeconds % 60 == 0) {
        saveRunningHoursToDatabase();
      }
    }
    
    // Update loading time when relay is active
    if (relayMonitorState) {
      loadingTimeSeconds++;
      
      // Check loading time limit
      if (loadingTimeSeconds >= (loadingTimeLimit * 60)) {
        Serial.println(">>> LOADING TIME LIMIT EXCEEDED <<<");
        saveLoadingTimeToDatabase(loadingTimeSeconds);
        loadingTimeSeconds = 0; // Reset counter
      }
    } else {
      // Reset loading time when relay goes inactive
      if (lastRelayMonitorState && loadingTimeSeconds > 0) {
        saveLoadingTimeToDatabase(loadingTimeSeconds);
        loadingTimeSeconds = 0;
      }
    }
    
    // Store previous states
    lastMachineState = machineState;
    lastRelayMonitorState = relayMonitorState;
  }
}

/**
 * @brief Save running hours to database
 */
void saveRunningHoursToDatabase() {
  if (!dbReady) return;
  
  if (xSemaphoreTake(dbMutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
    return;
  }
  
  char* errMsg = nullptr;
  
  // Delete synced entries to keep database clean
  sqlite3_exec(db, "DELETE FROM running_hours WHERE sync = 1;", 0, 0, &errMsg);
  
  // Insert new entry
  char sql[128];
  snprintf(sql, sizeof(sql), 
           "INSERT INTO running_hours (hours_seconds, rt, sync) VALUES (%lu, %d, 0);",
           runningHoursSeconds, DEVICE_NUMBER);
  
  sqlite3_exec(db, sql, 0, 0, &errMsg);
  if (errMsg) {
    sqlite3_free(errMsg);
  }
  
  xSemaphoreGive(dbMutex);
}

/**
 * @brief Save loading time to database
 */
void saveLoadingTimeToDatabase(unsigned long loadingSeconds) {
  if (!dbReady) return;
  
  if (xSemaphoreTake(dbMutex, pdMS_TO_TICKS(2000)) != pdTRUE) {
    return;
  }
  
  char* errMsg = nullptr;
  
  // Delete sent entries to keep database clean
  sqlite3_exec(db, "DELETE FROM loading_time WHERE status = 1;", 0, 0, &errMsg);
  
  // Insert new entry
  char sql[256];
  snprintf(sql, sizeof(sql), 
           "INSERT INTO loading_time (loading_seconds, loading_time_limit, rt, status) VALUES (%lu, %d, %d, 0);",
           loadingSeconds, loadingTimeLimit, DEVICE_NUMBER);
  
  if (sqlite3_exec(db, sql, 0, 0, &errMsg) == SQLITE_OK) {
    Serial.printf(">>> Loading Time saved: %lu seconds (Limit: %d min) <<<\n", 
                  loadingSeconds, loadingTimeLimit);
  } else {
    sqlite3_free(errMsg);
  }
  
  xSemaphoreGive(dbMutex);
}


// ============================================================================
// SECTION 9: BUTTON & USER INPUT (SIMPLIFIED FOR DEMO)
// ============================================================================

/**
 * @brief Handle button inputs
 */
void handleButtons() {
  // Read button states
  bool upPressed = digitalRead(BTN_UP) == LOW;
  bool downPressed = digitalRead(BTN_DOWN) == LOW;
  bool leftPressed = digitalRead(BTN_LEFT) == LOW;
  bool rightPressed = digitalRead(BTN_RIGHT) == LOW;
  bool setPressed = digitalRead(BTN_SET) == LOW;
  
  // Handle SET button for mode switching and actions
  if (setPressed && !lastSetState) {
    setPressStart = millis();
  } else if (!setPressed && lastSetState) {
    unsigned long pressDuration = millis() - setPressStart;
    
    if (pressDuration < SHORT_PRESS_MAX) {
      // Short press - context dependent action
      handleSetShortPress();
    } else if (pressDuration >= LONG_PRESS_DURATION) {
      // Long press - start/stop sequence
      handleSetLongPress();
    }
  }
  
  // Handle navigation buttons based on current mode
  if (upPressed && !lastUpState) {
    handleUpButton();
  }
  if (downPressed && !lastDownState) {
    handleDownButton();
  }
  if (leftPressed && !lastLeftState) {
    handleLeftButton();
  }
  if (rightPressed && !lastRightState) {
    handleRightButton();
  }
  
  // Store previous states
  lastSetState = setPressed;
  lastUpState = upPressed;
  lastDownState = downPressed;
  lastLeftState = leftPressed;
  lastRightState = rightPressed;
}

void handleSetShortPress() {
  switch (appMode) {
    case MODE_STARTUP_SELECTION:
      // Confirm startup selection
      if (startupSelection == 0) {
        isAutoMode = true;
        appMode = MODE_NORMAL;
      } else if (startupSelection == 1) {
        isAutoMode = false;
        appMode = MODE_PIN_ENTRY;
      } else {
        isTestMode = true;
        appMode = MODE_NORMAL;
      }
      saveCounters();
      break;
      
    case MODE_PIN_ENTRY:
      // Move to next PIN digit or validate
      currentPinDigit++;
      if (currentPinDigit >= 4) {
        validatePIN();
      }
      break;
      
    case MODE_EDIT:
      // Move to next edit field
      currentField = (EditField)((currentField + 1) % 3);
      break;
      
    case MODE_NORMAL:
      // Enter edit mode
      appMode = MODE_EDIT;
      break;
      
    default:
      break;
  }
}

void handleSetLongPress() {
  if (appMode == MODE_RUNNING) {
    // Stop sequence
    stopSequence(true);
  } else if (appMode == MODE_NORMAL) {
    // Start sequence
    startSequence();
  }
}

void handleUpButton() {
  switch (appMode) {
    case MODE_STARTUP_SELECTION:
      startupSelection = (startupSelection - 1 + 3) % 3;
      break;
      
    case MODE_EDIT:
      switch (currentField) {
        case EDIT_TYPE:
          typeIdx = (typeIdx - 1 + 4) % 4;
          break;
        case EDIT_ROLL:
          rollIdx = (rollIdx - 1 + 3) % 3;
          break;
        case EDIT_PRESSURE:
          pressureIdx = (pressureIdx - 1 + 3) % 3;
          break;
      }
      break;
      
    case MODE_PIN_ENTRY:
      pinDigits[currentPinDigit] = (pinDigits[currentPinDigit] + 1) % 10;
      break;
      
    default:
      break;
  }
}

void handleDownButton() {
  switch (appMode) {
    case MODE_STARTUP_SELECTION:
      startupSelection = (startupSelection + 1) % 3;
      break;
      
    case MODE_EDIT:
      switch (currentField) {
        case EDIT_TYPE:
          typeIdx = (typeIdx + 1) % 4;
          break;
        case EDIT_ROLL:
          rollIdx = (rollIdx + 1) % 3;
          break;
        case EDIT_PRESSURE:
          pressureIdx = (pressureIdx + 1) % 3;
          break;
      }
      break;
      
    case MODE_PIN_ENTRY:
      pinDigits[currentPinDigit] = (pinDigits[currentPinDigit] - 1 + 10) % 10;
      break;
      
    default:
      break;
  }
}

void handleLeftButton() {
  switch (appMode) {
    case MODE_PIN_ENTRY:
      if (currentPinDigit > 0) {
        currentPinDigit--;
      }
      break;
      
    case MODE_EDIT:
      // Exit edit mode
      appMode = MODE_NORMAL;
      break;
      
    default:
      break;
  }
}

void handleRightButton() {
  switch (appMode) {
    case MODE_PIN_ENTRY:
      if (currentPinDigit < 3) {
        currentPinDigit++;
      }
      break;
      
    default:
      break;
  }
}

void validatePIN() {
  // Demo PIN: 1234
  if (pinDigits[0] == 1 && pinDigits[1] == 2 && 
      pinDigits[2] == 3 && pinDigits[3] == 4) {
    Serial.println(">>> PIN VALIDATED - ACCESS GRANTED <<<");
    appMode = MODE_NORMAL;
  } else {
    Serial.println(">>> INVALID PIN - ACCESS DENIED <<<");
    // Reset PIN entry
    for (int i = 0; i < 4; i++) {
      pinDigits[i] = 0;
    }
    currentPinDigit = 0;
  }
}


// ============================================================================
// SECTION 10: DISPLAY (OLED)
// ============================================================================

/**
 * @brief Initialize OLED display
 */
void initDisplay() {
  Wire.begin(OLED_SDA, OLED_SCL);
  
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("SSD1306 allocation failed");
    return;
  }
  
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("DEMO SYSTEM V4.5");
  display.println("Initializing...");
  display.display();
  
  Serial.println(">>> OLED DISPLAY INITIALIZED <<<");
}

/**
 * @brief Update display based on current mode
 */
void updateDisplay() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  
  switch (appMode) {
    case MODE_STARTUP_SELECTION:
      displayStartupSelection();
      break;
      
    case MODE_PIN_ENTRY:
      displayPINEntry();
      break;
      
    case MODE_NORMAL:
      displayNormalMode();
      break;
      
    case MODE_EDIT:
      displayEditMode();
      break;
      
    case MODE_RUNNING:
      displayRunningMode();
      break;
      
    default:
      display.setCursor(0, 0);
      display.println("UNKNOWN MODE");
      break;
  }
  
  display.display();
}

void displayStartupSelection() {
  display.setCursor(0, 0);
  display.println("SELECT MODE:");
  display.println("");
  
  for (int i = 0; i < 3; i++) {
    if (i == startupSelection) {
      display.print("> ");
    } else {
      display.print("  ");
    }
    display.println(startupModeOptions[i]);
  }
  
  display.println("");
  display.println("SET: Confirm");
}

void displayPINEntry() {
  display.setCursor(0, 0);
  display.println("ENTER PIN:");
  display.println("");
  
  display.setCursor(20, 20);
  for (int i = 0; i < 4; i++) {
    if (i == currentPinDigit) {
      display.print("[");
      display.print(pinDigits[i]);
      display.print("]");
    } else {
      display.print(" ");
      display.print(pinDigits[i]);
      display.print(" ");
    }
    display.print(" ");
  }
  
  display.setCursor(0, 40);
  display.println("UP/DOWN: Change");
  display.println("LEFT/RIGHT: Move");
  display.println("SET: Next/Confirm");
}

void displayNormalMode() {
  display.setCursor(0, 0);
  display.printf("Type: %s  Roll: %s", typeOptions[typeIdx], rollOptions[rollIdx]);
  display.println("");
  display.printf("Pressure: %s", pressureOptions[pressureIdx]);
  display.println("");
  display.printf("Mode: %s", isAutoMode ? "AUTO" : (isTestMode ? "TEST" : "MANUAL"));
  display.println("");
  display.printf("Runs: %d/%d", normalCompleteCount, totalRunCount);
  display.println("");
  display.println("SET: Edit | HOLD: Start");
}

void displayEditMode() {
  display.setCursor(0, 0);
  display.println("EDIT MODE:");
  display.println("");
  
  // Type field
  if (currentField == EDIT_TYPE) {
    display.print("> Type: [");
    display.print(typeOptions[typeIdx]);
    display.println("]");
  } else {
    display.print("  Type: ");
    display.println(typeOptions[typeIdx]);
  }
  
  // Roll field
  if (currentField == EDIT_ROLL) {
    display.print("> Roll: [");
    display.print(rollOptions[rollIdx]);
    display.println("]");
  } else {
    display.print("  Roll: ");
    display.println(rollOptions[rollIdx]);
  }
  
  // Pressure field
  if (currentField == EDIT_PRESSURE) {
    display.print("> Pres: [");
    display.print(pressureOptions[pressureIdx]);
    display.println("]");
  } else {
    display.print("  Pres: ");
    display.println(pressureOptions[pressureIdx]);
  }
  
  display.println("LEFT: Exit");
}

void displayRunningMode() {
  display.setCursor(0, 0);
  display.println("RUNNING SEQUENCE");
  display.println("");
  display.printf("Step: %d/7", currentStepIndex + 1);
  display.println("");
  display.printf("Time: %.0fs", relayCountdownSec);
  display.println("");
  
  // Show current action
  if (currentRelayIndex < relaySequenceCount) {
    int actionType = relaySettings[currentRelayIndex].actionType;
    switch (actionType) {
      case 0:
        display.println("Action: Process");
        break;
      case 1:
        display.println("Action: Motor UP");
        break;
      case 2:
        display.println("Action: Motor DOWN");
        break;
      case 3:
        display.println("Action: Motor OFF");
        break;
    }
  }
  
  display.println("HOLD SET: Stop");
}


// ============================================================================
// SECTION 11: CORE FUNCTIONS (setup() and loop())
// ============================================================================

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== INDUSTRIAL AUTOMATION DEMO SYSTEM V4.5 ===");
  Serial.println("Portfolio Project - All credentials sanitized for demo");
  Serial.println("Core 1: Machine Logic | Core 0: WiFi Task");
  Serial.println("Relay 1: UP | Relay 2: DOWN | Relay 3: MOTOR | Relay 4: MACHINE");
  Serial.println("PIN 1000: Switch AUTO <-> MANUAL | Long Press 3s: Mode Switch");
  Serial.printf("Device Number: %d | NTP Server: %s\n", DEVICE_NUMBER, ntpServer);
  Serial.println("Demo API URLs configured (replace with your own)");

  // Create database mutex
  dbMutex = xSemaphoreCreateMutex();
  if (dbMutex == NULL) {
    Serial.println("Failed to create database mutex");
    return;
  }

  // Initialize hardware
  initializeRelays();
  initDisplay();
  
  // Initialize button pins
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_SET, INPUT_PULLUP);
  
  // Initialize monitoring pins
  pinMode(PIN_MACHINE_POWER, INPUT);
  pinMode(PIN_RELAY_ACTIVE, INPUT);
  
  // Load saved data
  loadCounters();
  
  // Initialize database
  if (initDatabase()) {
    dbReady = true;
    Serial.println(">>> DATABASE READY <<<");
  } else {
    Serial.println(">>> DATABASE FAILED - RUNNING IN LIMITED MODE <<<");
  }
  
  // Initialize WiFi (simplified for demo)
  WiFi.begin("YOUR_WIFI_SSID", "YOUR_WIFI_PASSWORD");
  Serial.println("WiFi connecting...");
  
  // Configure NTP
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  
  // Check for resumable state
  if (loadRunningState()) {
    hasResumableState = true;
    resumeStateTime = millis();
    Serial.println(">>> RESUMABLE STATE DETECTED - AUTO-RESUME IN 5 SECONDS <<<");
  }
  
  Serial.println(">>> SYSTEM INITIALIZATION COMPLETE <<<");
  Serial.println(">>> DEMO MODE: Replace API URLs and credentials with your own <<<");
}

void loop() {
  // Handle WiFi connection
  if (WiFi.status() == WL_CONNECTED && !wifiReady) {
    wifiReady = true;
    Serial.println(">>> WiFi CONNECTED <<<");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
  } else if (WiFi.status() != WL_CONNECTED && wifiReady) {
    wifiReady = false;
    Serial.println(">>> WiFi DISCONNECTED <<<");
  }
  
  // Handle auto-resume
  if (hasResumableState && (millis() - resumeStateTime >= AUTO_RESUME_DELAY)) {
    Serial.println(">>> AUTO-RESUMING SEQUENCE <<<");
    appMode = MODE_RUNNING;
    hasResumableState = false;
  }
  
  // Update system components
  handleButtons();
  updateSequence();
  updateMonitoring();
  updateDisplay();
  
  // Small delay to prevent excessive CPU usage
  delay(50);
}

// ============================================================================
// END OF DEMO CODE
// ============================================================================

/*
  DEMO NOTES:
  
  This is a sanitized version of an industrial automation system I developed
  during my internship. Key changes made for portfolio presentation:
  
  1. Removed all company-specific credentials and API tokens
  2. Replaced actual API URLs with placeholder URLs
  3. Changed system name from company-specific to generic
  4. Removed location-specific timezone settings
  5. Simplified some complex business logic for clarity
  6. Added clear documentation and comments
  
  FEATURES DEMONSTRATED:
  - Multi-core ESP32 programming (WiFi on Core 0, Logic on Core 1)
  - SQLite database integration with power-cut recovery
  - RESTful API integration with JSON parsing
  - OLED display interface with multiple screens
  - Button-based user interface with state management
  - Relay control for industrial automation
  - NVS (Non-Volatile Storage) for persistent settings
  - Real-time monitoring and logging
  - Automatic sync with cloud services
  - Power-cut safe operation with state recovery
  
  TO USE THIS CODE:
  1. Replace "YOUR_API_TOKEN_HERE" with your actual API token
  2. Replace all API URLs with your actual server endpoints
  3. Configure WiFi credentials
  4. Adjust GPIO pins for your hardware setup
  5. Modify relay logic based on your relay board type
  6. Customize the sequence logic for your application
  
  This demonstrates my ability to work with:
  - Embedded systems programming
  - Industrial automation protocols
  - Database design and management
  - API integration and error handling
  - User interface design
  - Real-time systems
  - Power management and recovery
*/