# Industrial Automation System - Demo Version

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)
[![Arduino](https://img.shields.io/badge/Arduino-ESP32-blue.svg)](https://www.arduino.cc/)
[![Platform](https://img.shields.io/badge/Platform-ESP32-green.svg)](https://espressif.com/en/products/socs/esp32)

## Overview

This is a demonstration version of an industrial automation system I developed during my internship. The system controls industrial relays, manages sequences, and provides real-time monitoring with cloud synchronization capabilities.

**⚠️ Note:** All company-specific credentials and sensitive information have been removed and replaced with placeholder values for portfolio purposes.

## 🚀 Features

### Core Functionality
- **Multi-Core Programming**: WiFi operations on Core 0, machine logic on Core 1
- **Industrial Relay Control**: 6-relay system with UP/DOWN/MOTOR/MACHINE control
- **Real-Time Monitoring**: GPIO monitoring with automatic state tracking
- **Power-Cut Recovery**: SQLite-based state persistence with automatic resume
- **User Interface**: OLED display with button navigation (AUTO/MANUAL/TEST modes)

### Advanced Features
- **Database Integration**: SQLite with thread-safe operations and mutex protection
- **API Synchronization**: RESTful API integration with JSON parsing and error handling
- **Cloud Logging**: Automatic upload of operational logs with offline storage
- **NTP Time Sync**: Accurate timestamping for all operations
- **WiFi Management**: Auto-reconnection with fallback AP mode
- **Loading Time Tracking**: Configurable limits with database persistence

### Safety & Reliability
- **PIN Protection**: Secure access control for configuration changes
- **Sequence Validation**: Input validation and error handling
- **Automatic Backups**: Regular state saves for power-cut protection
- **Sync Tracking**: Robust offline/online data synchronization

## 🛠 Hardware Requirements

### ESP32 Development Board
- **Microcontroller**: ESP32 (dual-core)
- **Flash Memory**: Minimum 4MB for LittleFS
- **RAM**: 520KB (standard ESP32)

### Components
- **Display**: SSD1306 OLED (128x64) - I2C
- **Relays**: 6-channel relay module (configurable active-high/low)
- **Buttons**: 5 tactile buttons (UP/DOWN/LEFT/RIGHT/SET)
- **Monitoring**: 2 GPIO inputs for machine/relay status

### Pin Configuration
```cpp
// Display (I2C)
#define OLED_SDA 7
#define OLED_SCL 8

// Buttons
#define BTN_UP 13
#define BTN_DOWN 15
#define BTN_LEFT 16
#define BTN_RIGHT 14
#define BTN_SET 18

// Relays
#define RELAY_1_UP 1
#define RELAY_2_DOWN 2
#define RELAY_3_MOTOR 41
#define RELAY_4_MACHINE 42
#define RELAY_5_SPARE 45
#define RELAY_6_SPARE 46

// Monitoring
#define PIN_MACHINE_POWER 36
#define PIN_RELAY_ACTIVE 37
```

## 📚 Libraries Required

Install these libraries through Arduino IDE Library Manager:

```cpp
#include <Wire.h>                 // I2C communication
#include <Adafruit_GFX.h>         // Graphics library
#include <Adafruit_SSD1306.h>     // OLED display
#include <LittleFS.h>             // File system
#include <sqlite3.h>              // Database
#include <Preferences.h>          // NVS storage
#include <WiFi.h>                 // WiFi connectivity
#include <WiFiManager.h>          // WiFi configuration
#include <HTTPClient.h>           // HTTP requests
#include <WiFiClientSecure.h>     // HTTPS support
#include <ArduinoJson.h>          // JSON parsing
```

## ⚙️ Setup Instructions

### 1. Hardware Setup
1. Connect the OLED display to I2C pins (SDA: 7, SCL: 8)
2. Wire the 5 buttons to their respective GPIO pins with pull-up resistors
3. Connect the 6-channel relay module to the specified relay pins
4. Connect monitoring inputs to GPIO 36 and 37

### 2. Software Configuration

#### Replace Placeholder Values:
```cpp
// API Configuration
const String token = "Bearer YOUR_API_TOKEN_HERE";
const char* calibApiUrl = "https://your-api-server.com/api/calibration";
const char* pressureApiUrl = "https://your-api-server.com/api/pressure";
// ... (replace all API URLs)

// WiFi Configuration
WiFi.begin("YOUR_WIFI_SSID", "YOUR_WIFI_PASSWORD");

// Timezone Configuration
const long gmtOffset_sec = 0;  // Adjust for your timezone
```

#### Relay Logic Configuration:
```cpp
// Configure based on your relay board
#define RELAY_ON HIGH   // Change to LOW if relays are active-low
#define RELAY_OFF LOW   // Change to HIGH if relays are active-low
```

### 3. Upload and Test
1. Upload the code to your ESP32
2. Open Serial Monitor (115200 baud) to see system logs
3. Use the OLED display and buttons to navigate the interface
4. Test relay operations in TEST mode (10-second sequences)

## 🎮 Usage

### Startup Modes
- **AUTO**: Automatically fetches settings from API and runs sequences
- **MANUAL**: Allows manual configuration of all parameters
- **TEST**: Uses hardcoded 10-second sequences for testing

### Navigation
- **UP/DOWN**: Navigate options or change values
- **LEFT/RIGHT**: Move between fields or cancel operations
- **SET (Short Press)**: Confirm selection or move to next field
- **SET (Long Press)**: Start/stop automation sequence

### PIN Protection
- Default PIN: `1234`
- Required for accessing configuration in MANUAL mode
- Change in `validatePIN()` function

## 📊 Database Schema

The system uses SQLite with the following tables:

### Calibration (`cal`)
```sql
CREATE TABLE cal(
    id INTEGER PRIMARY KEY,
    rt INT,           -- Device number
    tn INT,           -- Top-N timing
    nl INT,           -- N-LP timing
    nm INT,           -- N-MP timing
    nh INT,           -- N-HP timing
    ht INT            -- HP-Top timing
);
```

### Sequences (`seq`)
```sql
CREATE TABLE seq(
    id INTEGER PRIMARY KEY,
    type INT,         -- Process type (0-3)
    roll INT,         -- Roll type (0-2)
    s0-s6 INT,        -- Step timings
    total INT         -- Total time
);
```

### Logs (`logs`)
```sql
CREATE TABLE logs(
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    data TEXT,        -- Log type (NORMAL/FORCED)
    datetime TEXT,    -- Timestamp
    rt INT            -- Device number
);
```

## 🔧 API Integration

### Expected API Responses

#### Calibration API
```json
{
    "status": "1",
    "data": {
        "top_n": 10,
        "n_lp": 15,
        "n_mp": 20,
        "n_hp": 25,
        "hp_top": 30,
        "l_t": 15
    }
}
```

#### Logs API (POST)
```json
{
    "type": "NORMAL",
    "data": "Sequence completed",
    "device": "1"
}
```

## 🚨 Safety Features

### Power-Cut Recovery
- Automatic state saving every 10 seconds during operation
- Complete sequence resume after power restoration
- Database integrity protection with mutex locks

### Error Handling
- WiFi disconnection recovery with auto-reconnect
- API timeout handling (15-second timeout)
- Database corruption protection
- Input validation for all user inputs

### Monitoring
- Real-time GPIO monitoring for machine status
- Loading time limit enforcement
- Automatic logging of all operations
- Sync status tracking for offline operations

## 🤝 Contributing

This is a portfolio project, but suggestions and improvements are welcome!

1. Fork the repository
2. Create a feature branch (`git checkout -b feature/improvement`)
3. Commit your changes (`git commit -am 'Add improvement'`)
4. Push to the branch (`git push origin feature/improvement`)
5. Create a Pull Request

## 📄 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## 🙋‍♂️ About

This project demonstrates my experience with:
- **Embedded Systems Programming** (ESP32, Arduino)
- **Industrial Automation** (Relay control, monitoring systems)
- **Database Management** (SQLite, data persistence)
- **API Integration** (RESTful services, JSON handling)
- **Real-Time Systems** (Multi-core programming, state management)
- **User Interface Design** (OLED displays, button navigation)
- **Power Management** (NVS storage, recovery systems)

Developed during my internship at an industrial automation company, this system was used in production environments for controlling manufacturing processes.

---

**⚠️ Disclaimer**: This is a demonstration version with all proprietary information removed. The actual production system included additional safety features and company-specific integrations.