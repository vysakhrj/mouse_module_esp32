#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <BLEHIDDevice.h>

// Pin Configuration
const int BUTTON_PIN = 0;     // BOOT button
const int LED_PIN = 2;        // Built-in LED

// Movement Configuration
const int MIN_DELAY = 5000;  // 30 seconds
const int MAX_DELAY = 10000;  // 60 seconds
const int MIN_MOVEMENT = -10;
const int MAX_MOVEMENT = 10;

// LED Configuration
const int LED_BLINK_DURATION = 200;

// State Variables
bool enabled = true;
bool lastButtonState = HIGH;
unsigned long lastDebounceTime = 0;
unsigned long lastMoveTime = 0;
unsigned long nextMoveDelay = 30000;
unsigned long ledBlinkStart = 0;
bool ledBlinking = false;
bool deviceConnected = false;

// BLE Objects
BLEHIDDevice* hid;
BLECharacteristic* input;

// HID Report Descriptor for Mouse
const uint8_t hidReportDescriptor[] = {
  0x05, 0x01,        // Usage Page (Generic Desktop)
  0x09, 0x02,        // Usage (Mouse)
  0xA1, 0x01,        // Collection (Application)
  0x09, 0x01,        //   Usage (Pointer)
  0xA1, 0x00,        //   Collection (Physical)
  0x05, 0x09,        //     Usage Page (Buttons)
  0x19, 0x01,        //     Usage Minimum (Button 1)
  0x29, 0x03,        //     Usage Maximum (Button 3)
  0x15, 0x00,        //     Logical Minimum (0)
  0x25, 0x01,        //     Logical Maximum (1)
  0x95, 0x03,        //     Report Count (3)
  0x75, 0x01,        //     Report Size (1)
  0x81, 0x02,        //     Input (Data, Variable, Absolute)
  0x95, 0x01,        //     Report Count (1)
  0x75, 0x05,        //     Report Size (5)
  0x81, 0x01,        //     Input (Constant) - Padding
  0x05, 0x01,        //     Usage Page (Generic Desktop)
  0x09, 0x30,        //     Usage (X)
  0x09, 0x31,        //     Usage (Y)
  0x09, 0x38,        //     Usage (Wheel)
  0x15, 0x81,        //     Logical Minimum (-127)
  0x25, 0x7F,        //     Logical Maximum (127)
  0x75, 0x08,        //     Report Size (8)
  0x95, 0x03,        //     Report Count (3)
  0x81, 0x06,        //     Input (Data, Variable, Relative)
  0xC0,              //   End Collection
  0xC0               // End Collection
};

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) {
    deviceConnected = true;
    Serial.println("\n*** Bluetooth Mouse Connected! ***");
    
    // Connection feedback - 3 quick blinks
    for (int i = 0; i < 3; i++) {
      digitalWrite(LED_PIN, HIGH);
      delay(50);
      digitalWrite(LED_PIN, LOW);
      delay(50);
    }
  }

  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    Serial.println("\n*** Bluetooth Mouse Disconnected! ***");
    Serial.println("Waiting for reconnection...\n");
    
    // Restart advertising
    BLEDevice::startAdvertising();
  }
};

void setup() {
  Serial.begin(115200);
  
  // Initialize pins
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  
  Serial.println("\n================================");
  Serial.println("Zebronics Bluetooth HID Mouse");
  Serial.println("================================");
  
  // Initialize BLE
  BLEDevice::init("Zebronics Mouse");
  BLEServer* server = BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());
  
  // Create HID Device
  hid = new BLEHIDDevice(server);
  input = hid->inputReport(1); // Report ID 1
  
  // Set HID parameters
  hid->manufacturer()->setValue("Espressif");
  hid->pnp(0x02, 0xe502, 0xa111, 0x0210);
  hid->hidInfo(0x00, 0x01);
  hid->reportMap((uint8_t*)hidReportDescriptor, sizeof(hidReportDescriptor));
  hid->startServices();
  
  // Setup advertising
  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->setAppearance(0x03C2); // Mouse appearance
  advertising->addServiceUUID(hid->hidService()->getUUID());
  advertising->start();
  
  hid->setBatteryLevel(100);
  
  Serial.println("Device Name: Zebronics Mouse");
  Serial.println("Waiting for Bluetooth connection...");
  Serial.println("");
  Serial.println("Instructions:");
  Serial.println("1. Pair with 'Zebronics Mouse' from your Mac");
  Serial.println("2. Press BOOT button to enable/disable");
  Serial.println("3. LED blinks when mouse moves");
  Serial.println("================================\n");
  
  // Seed random
  randomSeed(analogRead(0));
  nextMoveDelay = random(MIN_DELAY, MAX_DELAY);
  
  // Startup LED pattern
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(100);
    digitalWrite(LED_PIN, LOW);
    delay(100);
  }
}

void checkButton() {
  int reading = digitalRead(BUTTON_PIN);
  
  if (reading != lastButtonState) {
    lastDebounceTime = millis();
  }
  
  if ((millis() - lastDebounceTime) > 50) {
    if (reading == LOW && lastButtonState == HIGH) {
      enabled = !enabled;
      
      Serial.println("================================");
      Serial.print("Status: ");
      Serial.println(enabled ? "ENABLED" : "DISABLED");
      Serial.println("================================");
      
      if (enabled) {
        for (int i = 0; i < 2; i++) {
          digitalWrite(LED_PIN, HIGH);
          delay(100);
          digitalWrite(LED_PIN, LOW);
          delay(100);
        }
      } else {
        digitalWrite(LED_PIN, HIGH);
        delay(500);
        digitalWrite(LED_PIN, LOW);
      }
    }
  }
  
  lastButtonState = reading;
}

void updateLED() {
  if (ledBlinking) {
    if (millis() - ledBlinkStart >= LED_BLINK_DURATION) {
      digitalWrite(LED_PIN, LOW);
      ledBlinking = false;
    }
  }
}

void moveMouse(int8_t x, int8_t y) {
  if (!deviceConnected) return;
  
  uint8_t report[] = {0, x, y, 0}; // buttons, x, y, wheel
  input->setValue(report, sizeof(report));
  input->notify();
}

void moveMouseRandomly() {
  if (!deviceConnected) return;
  
  int8_t moveX = random(MIN_MOVEMENT, MAX_MOVEMENT);
  int8_t moveY = random(MIN_MOVEMENT, MAX_MOVEMENT);
  
  if (moveX == 0 && moveY == 0) {
    moveX = random(0, 2) ? MIN_MOVEMENT : MAX_MOVEMENT;
  }
  
  moveMouse(moveX, moveY);
  
  digitalWrite(LED_PIN, HIGH);
  ledBlinking = true;
  ledBlinkStart = millis();
  
  Serial.print("Mouse moved: X=");
  Serial.print(moveX);
  Serial.print(", Y=");
  Serial.print(moveY);
  Serial.print(" | Next in ");
  Serial.print(nextMoveDelay / 1000);
  Serial.println("s");
}

void loop() {
  unsigned long currentTime = millis();
  
  checkButton();
  updateLED();
  
  if (enabled && deviceConnected) {
    if (currentTime - lastMoveTime >= nextMoveDelay) {
      moveMouseRandomly();
      lastMoveTime = currentTime;
      nextMoveDelay = random(MIN_DELAY, MAX_DELAY);
    }
  }
  
  delay(10);
}
