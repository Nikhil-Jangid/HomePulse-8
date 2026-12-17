/**********************************************************************************
 * HomePulse-8 : 8-Channel Smart Home Controller (ESP32 + ESP RainMaker)
 *
 * Features
 *   - 8 relays, app/cloud control with real-time feedback
 *   - 8 manual inputs, each configurable as wall switch (latching) or push button
 *   - True debounce: an input must stay stable for 50 ms before it is accepted
 *   - Fully non-blocking loop (10 ms tick), non-blocking reset button
 *   - Relay states saved to flash and restored after a power cut
 *   - Unique BLE provisioning name per board (taken from the chip's MAC address)
 *   - OTA, time-zone service and schedules enabled
 *
 * Author  : Nikhilesh Jangid
 * Version : 1.0
 * Date    : 17 December 2026
 * Based on the ESP RainMaker relay example by Tech StudyCell.
 *
 * Board: ESP32 DEVKIT V1 (DOIT ESP32 DEVKIT V1 in the Arduino IDE)
 * Partition scheme: "RainMaker"
 **********************************************************************************/

#include "RMaker.h"
#include "WiFi.h"
#include "WiFiProv.h"
#include <Preferences.h>

/* ============================== USER SETTINGS ============================== */

#define NUM_CH 8

// Name shown for the whole board in the RainMaker app
const char *NODE_NAME = "HomePulse-8";

// Provisioning. The BLE name is built in setup() as  PROV_HP8_XXXXXX  (XXXXXX = chip ID).
// Keep the "PROV_" prefix: the RainMaker phone app only lists devices that start with it.
// POP is the proof-of-possession PIN asked for (or read from the QR code) while pairing.
// Change it to your own value before flashing.
const char *POP = "HP8x4729";

// Relay drive level. true = relay turns ON when the GPIO is LOW (same as the original code).
const bool RELAY_ACTIVE_LOW = true;

// true  = relays come back in their last state after a power cut
// false = all relays start OFF
const bool RESTORE_STATE_ON_BOOT = true;

// Input types
const uint8_t LATCHING    = 0;   // wall switch: every flip (ON->OFF or OFF->ON) toggles the relay
const uint8_t PUSH_BUTTON = 1;   // momentary button: each press toggles the relay, release is ignored

//                                    CH1  CH2  CH3  CH4  CH5  CH6  CH7  CH8
const uint8_t relayPin[NUM_CH]    = {  23,  22,  21,  19,  18,   5,  25,  26 };
const uint8_t switchPin[NUM_CH]   = {  13,  12,  14,  27,  33,  32,  15,   4 };

// Set a channel to PUSH_BUTTON if you use the on-board S1..S8 buttons for it,
// or LATCHING if a wall switch is wired to the External Switches header.
const uint8_t inputMode[NUM_CH]   = { LATCHING, LATCHING, LATCHING, LATCHING,
                                      LATCHING, LATCHING, LATCHING, LATCHING };

const uint8_t WIFI_LED_PIN  = 2;    // D2
const uint8_t RESET_BTN_PIN = 0;    // BOOT button: hold 3 s = Wi-Fi reset, 10 s = factory reset

const unsigned long DEBOUNCE_MS      = 50;     // input must be stable this long
const unsigned long SAVE_DELAY_MS    = 1000;   // wait this long after the last change before saving
const unsigned long WIFI_RESET_MS    = 3000;
const unsigned long FACTORY_RESET_MS = 10000;
const unsigned long LOOP_TICK_MS     = 10;

/* ============================ END OF USER SETTINGS ========================= */

// RainMaker devices (names can be changed later from the app)
static Switch sw1("Switch1"), sw2("Switch2"), sw3("Switch3"), sw4("Switch4"),
              sw5("Switch5"), sw6("Switch6"), sw7("Switch7"), sw8("Switch8");
static Switch *rmSwitch[NUM_CH] = { &sw1, &sw2, &sw3, &sw4, &sw5, &sw6, &sw7, &sw8 };
static const char *deviceName[NUM_CH] = { "Switch1", "Switch2", "Switch3", "Switch4",
                                          "Switch5", "Switch6", "Switch7", "Switch8" };

// Runtime state
volatile bool relayState[NUM_CH] = { false };   // true = relay ON
bool          stableLevel[NUM_CH];              // last accepted (debounced) input level
bool          lastReading[NUM_CH];              // last raw input level
unsigned long lastChangeMs[NUM_CH];             // when the raw level last changed

volatile bool          saveNeeded   = false;
volatile unsigned long lastStateMs  = 0;

char service_name[20];                          // "PROV_HP8_XXXXXX"
Preferences prefs;

/* ------------------------------- Relay helpers ----------------------------- */

inline void writeRelay(uint8_t ch, bool on)
{
    // on + active-low -> LOW ; off + active-low -> HIGH (and the opposite for active-high boards)
    digitalWrite(relayPin[ch], (on != RELAY_ACTIVE_LOW) ? HIGH : LOW);
}

// Single place where a relay changes. Used by the app callback and by the manual inputs.
void setRelay(uint8_t ch, bool on)
{
    relayState[ch] = on;
    writeRelay(ch, on);
    lastStateMs = millis();
    saveNeeded  = true;
}

uint8_t loadSavedStates()
{
    if (!RESTORE_STATE_ON_BOOT) return 0;
    return prefs.getUChar("relays", 0);         // one bit per channel
}

// Called from loop(). Saves once, a moment after the last change, to limit flash wear.
void saveStatesIfNeeded(unsigned long now)
{
    if (!RESTORE_STATE_ON_BOOT || !saveNeeded) return;
    if (now - lastStateMs < SAVE_DELAY_MS) return;

    uint8_t mask = 0;
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        if (relayState[ch]) mask |= (1 << ch);
    }
    saveNeeded = false;
    if (prefs.getUChar("relays", 0) != mask) {
        prefs.putUChar("relays", mask);
    }
}

/* ----------------------------- RainMaker callbacks ------------------------- */

void sysProvEvent(arduino_event_t *sys_event)
{
    switch (sys_event->event_id) {
        case ARDUINO_EVENT_PROV_START:
#if CONFIG_IDF_TARGET_ESP32
            Serial.printf("\nProvisioning started with name \"%s\" and PoP \"%s\" on BLE\n", service_name, POP);
            printQR(service_name, POP, "ble");
#else
            Serial.printf("\nProvisioning started with name \"%s\" and PoP \"%s\" on SoftAP\n", service_name, POP);
            printQR(service_name, POP, "softap");
#endif
            break;
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            Serial.printf("\nConnected to Wi-Fi\n");
            break;
        default:
            break;
    }
}

// App / cloud / schedule commands
void write_callback(Device *device, Param *param, const param_val_t val, void *priv_data, write_ctx_t *ctx)
{
    const char *device_name = device->getDeviceName();
    const char *param_name  = param->getParamName();

    if (strcmp(param_name, ESP_RMAKER_DEF_POWER_NAME) != 0) return;

    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        if (strcmp(device_name, deviceName[ch]) == 0) {
            setRelay(ch, val.val.b);
            param->updateAndReport(val);
            return;
        }
    }
}

/* ------------------------------- Manual inputs ----------------------------- */

void manual_control(unsigned long now)
{
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        bool reading = digitalRead(switchPin[ch]);

        // Raw level moved: restart the stability timer and wait
        if (reading != lastReading[ch]) {
            lastReading[ch]  = reading;
            lastChangeMs[ch] = now;
            continue;
        }

        // Level has been steady long enough and differs from the accepted one
        if (reading != stableLevel[ch] && (now - lastChangeMs[ch]) >= DEBOUNCE_MS) {
            stableLevel[ch] = reading;

            bool toggle;
            if (inputMode[ch] == PUSH_BUTTON) {
                toggle = (reading == LOW);      // act on press only (input pulled to GND)
            } else {
                toggle = true;                  // wall switch: any flip toggles
            }

            if (toggle) {
                bool newState = !relayState[ch];
                setRelay(ch, newState);
                rmSwitch[ch]->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, newState);
            }
        }
    }
}

/* ------------------------------- Reset button ------------------------------ */

void handleResetButton(unsigned long now)
{
    static unsigned long pressStart = 0;
    static bool pressed = false;

    if (digitalRead(RESET_BTN_PIN) == LOW) {            // held down
        if (!pressed) {
            pressed    = true;
            pressStart = now;
        }
    } else if (pressed) {                               // just released
        unsigned long held = now - pressStart;
        pressed = false;

        if (held >= FACTORY_RESET_MS) {
            Serial.println("Factory reset");
            RMakerFactoryReset(2);
        } else if (held >= WIFI_RESET_MS) {
            Serial.println("Wi-Fi reset");
            RMakerWiFiReset(2);
        }
    }
}

/* ---------------------------------- Setup ---------------------------------- */

void setup()
{
    Serial.begin(115200);

    // Unique provisioning name from the chip's MAC address
    uint32_t chipId = (uint32_t)((ESP.getEfuseMac() >> 24) & 0xFFFFFF);
    snprintf(service_name, sizeof(service_name), "PROV_HP8_%06X", (unsigned int)chipId);

    // Saved relay states
    prefs.begin("homepulse8", false);
    uint8_t saved = loadSavedStates();

    // Relays: set the level first, then make the pin an output, so nothing clicks at boot
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        relayState[ch] = (saved >> ch) & 0x01;
        writeRelay(ch, relayState[ch]);
        pinMode(relayPin[ch], OUTPUT);
        writeRelay(ch, relayState[ch]);
    }

    // Inputs: remember where every switch is right now so boot never triggers a toggle
    unsigned long now = millis();
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        pinMode(switchPin[ch], INPUT_PULLUP);
    }
    delay(5);                                           // let the pull-ups settle (one-time, at boot)
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        stableLevel[ch]  = digitalRead(switchPin[ch]);
        lastReading[ch]  = stableLevel[ch];
        lastChangeMs[ch] = now;
    }

    pinMode(RESET_BTN_PIN, INPUT_PULLUP);
    pinMode(WIFI_LED_PIN, OUTPUT);
    digitalWrite(WIFI_LED_PIN, LOW);

    // RainMaker node and devices
    Node my_node = RMaker.initNode(NODE_NAME);
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        rmSwitch[ch]->addCb(write_callback);
        my_node.addDevice(*rmSwitch[ch]);
    }

    RMaker.enableOTA(OTA_USING_PARAMS);
    RMaker.enableTZService();       // the phone app sets the time zone
    RMaker.enableSchedule();

    Serial.printf("\nHomePulse-8 starting. Chip ID: %06X  Provisioning name: %s\n",
                  (unsigned int)chipId, service_name);
    RMaker.start();

    WiFi.onEvent(sysProvEvent);
#if CONFIG_IDF_TARGET_ESP32
    WiFiProv.beginProvision(WIFI_PROV_SCHEME_BLE, WIFI_PROV_SCHEME_HANDLER_FREE_BTDM, WIFI_PROV_SECURITY_1, POP, service_name);
#else
    WiFiProv.beginProvision(WIFI_PROV_SCHEME_SOFTAP, WIFI_PROV_SCHEME_HANDLER_NONE, WIFI_PROV_SECURITY_1, POP, service_name);
#endif

    // Tell the app the real state of every relay
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        rmSwitch[ch]->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, (bool)relayState[ch]);
    }
    saveNeeded = false;
}

/* ----------------------------------- Loop ---------------------------------- */

void loop()
{
    unsigned long now = millis();

    handleResetButton(now);
    manual_control(now);
    saveStatesIfNeeded(now);

    // Wi-Fi status LED: write only when the status changes
    static bool ledOn = false;
    bool connected = (WiFi.status() == WL_CONNECTED);
    if (connected != ledOn) {
        ledOn = connected;
        digitalWrite(WIFI_LED_PIN, ledOn ? HIGH : LOW);
    }

    delay(LOOP_TICK_MS);            // 10 ms tick; also yields to Wi-Fi/RainMaker tasks
}
