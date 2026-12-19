/*
  RG-IoT-Learn - ESP32 NVS demo (Arduino Preferences library)

  This sketch stores a few settings in NVS (Non-Volatile Storage) inside the
  ESP32's flash. The settings survive a reset, power-off, or battery change.

  Open Serial Monitor at 115200 baud and type "help" to see the commands.

  NVS limits used here: namespace and key names must be 15 characters or fewer.
*/

#include <Preferences.h>
#include <math.h>
#include <stdlib.h>

static const char *NVS_NAMESPACE = "rg_nvs_demo";  // 11 chars, max 15
static const char *KEY_BOOT_COUNT = "boot_count";
static const char *KEY_DEVICE_NAME = "device_name";
static const char *KEY_INTERVAL_S = "interval_s";
static const char *KEY_CALIB_GAIN = "calib_gain";
static const char *KEY_ENABLED = "enabled";

static const char *DEFAULT_DEVICE_NAME = "esp32-lab";
static const uint32_t DEFAULT_INTERVAL_S = 30;
static const float DEFAULT_CALIB_GAIN = 1.0f;
static const uint32_t MIN_INTERVAL_S = 1;
static const uint32_t MAX_INTERVAL_S = 3600;
static const float MIN_CALIB_GAIN = 0.1f;
static const float MAX_CALIB_GAIN = 10.0f;
static const size_t MAX_NAME_LEN = 32;
static const size_t MAX_LINE_LEN = 64;

struct Settings {
  uint32_t bootCount = 0;
  String deviceName = DEFAULT_DEVICE_NAME;
  uint32_t intervalS = DEFAULT_INTERVAL_S;
  float calibGain = DEFAULT_CALIB_GAIN;
  bool enabled = false;
};

Preferences prefs;
Settings settings;
String inputLine;
bool nvsReady = false;

void printHelp() {
  Serial.println(F(""));
  Serial.println(F("Commands (type then press Enter):"));
  Serial.println(F("  status              show current values"));
  Serial.println(F("  help                show this help"));
  Serial.println(F("  boot                add 1 to boot_count and save it"));
  Serial.println(F("  name <text>         save device_name (1..32 chars)"));
  Serial.println(F("  interval <seconds>  save interval_s (1..3600)"));
  Serial.println(F("  gain <value>        save calib_gain (0.1..10.0)"));
  Serial.println(F("  enabled on|off      save enabled bool"));
  Serial.println(F("  clear               erase namespace and restore defaults"));
  Serial.println(F(""));
}

void printSettings() {
  Serial.println(F("---- NVS values (namespace: rg_nvs_demo) ----"));
  Serial.printf("device_name : %s\n", settings.deviceName.c_str());
  Serial.printf("interval_s  : %lu s\n", (unsigned long)settings.intervalS);
  Serial.printf("calib_gain  : %.2f\n", (double)settings.calibGain);
  Serial.printf("enabled     : %s\n", settings.enabled ? "on" : "off");
  Serial.printf("boot_count  : %lu\n", (unsigned long)settings.bootCount);
  Serial.printf("free entries: %u\n", (unsigned)(nvsReady ? prefs.freeEntries() : 0));
  Serial.println(F("--------------------------------------------"));
}

bool loadSettings() {
  // boot_count is written once per boot to prove the value survives reset/power loss.
  settings.bootCount = prefs.getUInt(KEY_BOOT_COUNT, 0) + 1;
  if (prefs.putUInt(KEY_BOOT_COUNT, settings.bootCount) == 0) {
    return false;
  }

  if (prefs.isKey(KEY_DEVICE_NAME)) {
    settings.deviceName = prefs.getString(KEY_DEVICE_NAME, DEFAULT_DEVICE_NAME);
  } else {
    settings.deviceName = DEFAULT_DEVICE_NAME;
    if (prefs.putString(KEY_DEVICE_NAME, settings.deviceName) == 0) {
      return false;
    }
  }

  if (prefs.isKey(KEY_INTERVAL_S)) {
    uint32_t value = prefs.getUInt(KEY_INTERVAL_S, DEFAULT_INTERVAL_S);
    if (value < MIN_INTERVAL_S) value = MIN_INTERVAL_S;
    if (value > MAX_INTERVAL_S) value = MAX_INTERVAL_S;
    settings.intervalS = value;
  } else {
    settings.intervalS = DEFAULT_INTERVAL_S;
    if (prefs.putUInt(KEY_INTERVAL_S, settings.intervalS) == 0) {
      return false;
    }
  }

  if (prefs.isKey(KEY_CALIB_GAIN)) {
    float value = prefs.getFloat(KEY_CALIB_GAIN, DEFAULT_CALIB_GAIN);
    if (!(value >= MIN_CALIB_GAIN && value <= MAX_CALIB_GAIN)) {
      value = DEFAULT_CALIB_GAIN;
    }
    settings.calibGain = value;
  } else {
    settings.calibGain = DEFAULT_CALIB_GAIN;
    if (prefs.putFloat(KEY_CALIB_GAIN, settings.calibGain) == 0) {
      return false;
    }
  }

  if (prefs.isKey(KEY_ENABLED)) {
    settings.enabled = prefs.getBool(KEY_ENABLED, false);
  } else {
    settings.enabled = false;
    if (prefs.putBool(KEY_ENABLED, settings.enabled) == 0) {
      return false;
    }
  }
  return true;
}

bool writeDefaults() {
  settings.bootCount = 1;
  settings.deviceName = DEFAULT_DEVICE_NAME;
  settings.intervalS = DEFAULT_INTERVAL_S;
  settings.calibGain = DEFAULT_CALIB_GAIN;
  settings.enabled = false;

  if (prefs.putUInt(KEY_BOOT_COUNT, settings.bootCount) == 0) return false;
  if (prefs.putString(KEY_DEVICE_NAME, settings.deviceName) == 0) return false;
  if (prefs.putUInt(KEY_INTERVAL_S, settings.intervalS) == 0) return false;
  if (prefs.putFloat(KEY_CALIB_GAIN, settings.calibGain) == 0) return false;
  if (prefs.putBool(KEY_ENABLED, settings.enabled) == 0) return false;
  return true;
}

// Matches "keyword value" or "keyword=value" (keyword is case-insensitive).
bool parseSet(const String &line, const String &keyword, String &value) {
  if (line.length() <= keyword.length()) {
    return false;
  }
  if (!line.substring(0, keyword.length()).equalsIgnoreCase(keyword)) {
    return false;
  }
  char sep = line.charAt(keyword.length());
  if (sep != ' ' && sep != '=') {
    return false;
  }
  value = line.substring(keyword.length() + 1);
  value.trim();
  return true;
}

bool parseUint(const String &text, uint32_t &out) {
  if (text.length() == 0 || text.length() > 6) {
    return false;
  }
  for (size_t i = 0; i < text.length(); ++i) {
    if (text[i] < '0' || text[i] > '9') {
      return false;
    }
  }
  out = (uint32_t)strtoul(text.c_str(), NULL, 10);
  return true;
}

bool parseGain(const String &text, float &out) {
  if (text.length() == 0) {
    return false;
  }
  char *end = NULL;
  double value = strtod(text.c_str(), &end);
  if (end == text.c_str() || *end != '\0') {
    return false;
  }
  if (!(value >= MIN_CALIB_GAIN && value <= MAX_CALIB_GAIN)) {
    return false;
  }
  out = (float)value;
  return true;
}

void handleCommand(String rawLine) {
  rawLine.trim();
  if (rawLine.length() == 0) {
    return;
  }

  String lower = rawLine;
  lower.toLowerCase();

  if (lower == "help" || lower == "?") {
    printHelp();
    return;
  }

  if (lower == "status" || lower == "show") {
    printSettings();
    return;
  }

  if (lower == "boot" || lower == "count") {
    settings.bootCount++;
    if (prefs.putUInt(KEY_BOOT_COUNT, settings.bootCount) == 0) {
      Serial.println(F("ERROR: failed to save boot_count"));
    } else {
      Serial.printf("boot_count saved: %lu\n", (unsigned long)settings.bootCount);
    }
    return;
  }

  if (lower == "clear" || lower == "reset") {
    if (!prefs.clear()) {
      Serial.println(F("ERROR: prefs.clear() failed"));
      return;
    }
    if (!writeDefaults()) {
      Serial.println(F("ERROR: failed to write defaults after clear"));
      return;
    }
    Serial.println(F("Namespace cleared; defaults restored."));
    printSettings();
    return;
  }

  String arg;

  if (parseSet(rawLine, "name", arg)) {
    if (arg.length() == 0 || arg.length() > MAX_NAME_LEN) {
      Serial.println(F("Usage: name <1..32 characters>"));
      return;
    }
    if (prefs.putString(KEY_DEVICE_NAME, arg) == 0) {
      Serial.println(F("ERROR: failed to save device_name"));
      return;
    }
    settings.deviceName = prefs.getString(KEY_DEVICE_NAME, DEFAULT_DEVICE_NAME);
    Serial.printf("device_name saved: %s\n", settings.deviceName.c_str());
    return;
  }

  if (parseSet(rawLine, "interval", arg)) {
    uint32_t value = 0;
    if (!parseUint(arg, value) || value < MIN_INTERVAL_S || value > MAX_INTERVAL_S) {
      Serial.println(F("Usage: interval <1..3600>"));
      return;
    }
    if (prefs.putUInt(KEY_INTERVAL_S, value) == 0) {
      Serial.println(F("ERROR: failed to save interval_s"));
      return;
    }
    settings.intervalS = value;
    Serial.printf("interval_s saved: %lu s\n", (unsigned long)value);
    return;
  }

  if (parseSet(rawLine, "gain", arg)) {
    float value = 0.0f;
    if (!parseGain(arg, value)) {
      Serial.println(F("Usage: gain <0.1..10.0>"));
      return;
    }
    if (prefs.putFloat(KEY_CALIB_GAIN, value) == 0) {
      Serial.println(F("ERROR: failed to save calib_gain"));
      return;
    }
    settings.calibGain = value;
    Serial.printf("calib_gain saved: %.2f\n", (double)value);
    return;
  }

  if (parseSet(rawLine, "enabled", arg)) {
    String value = arg;
    value.toLowerCase();
    bool newEnabled;
    if (value == "on" || value == "true" || value == "1") {
      newEnabled = true;
    } else if (value == "off" || value == "false" || value == "0") {
      newEnabled = false;
    } else {
      Serial.println(F("Usage: enabled on|off"));
      return;
    }
    if (prefs.putBool(KEY_ENABLED, newEnabled) == 0) {
      Serial.println(F("ERROR: failed to save enabled"));
      return;
    }
    settings.enabled = newEnabled;
    Serial.printf("enabled saved: %s\n", newEnabled ? "on" : "off");
    return;
  }

  Serial.printf("Unknown command: %s\n", rawLine.c_str());
  Serial.println(F("Type 'help' for the command list."));
}

void setup() {
  Serial.begin(115200);
  uint32_t waitStart = millis();
  while (!Serial && (millis() - waitStart) < 2000) {
    delay(10);
  }
  delay(300);

  Serial.println();
  Serial.println(F("RG-IoT-Learn | ESP32 NVS (Preferences) demo"));
  Serial.println(F("Values are stored in flash and survive reset / power loss."));

  if (!prefs.begin(NVS_NAMESPACE, false)) {
    Serial.println(F("ERROR: prefs.begin() failed"));
    return;
  }
  nvsReady = true;

  if (!loadSettings()) {
    Serial.println(F("ERROR: could not read/write NVS"));
    prefs.end();
    nvsReady = false;
    return;
  }

  printSettings();
  printHelp();
}

void loop() {
  if (!nvsReady) {
    delay(1000);
    return;
  }

  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') {
      continue;
    }
    if (c == '\n') {
      handleCommand(inputLine);
      inputLine = "";
    } else if (inputLine.length() < MAX_LINE_LEN) {
      inputLine += c;
    }
  }
}
