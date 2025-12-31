#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// BLE UUIDs
#define SERVICE_UUID           "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CARD_ID_CHAR_UUID      "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define CARD_DATA_CHAR_UUID    "1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e"

// API Configuration
const char* API_BASE = "https://cardmarket-api-tcg.p.rapidapi.com/pokemon/cards/";
const char* API_KEY = "d817ae26e4mshdb8eaa0dbc3ff09p1f0829jsn4be439c53c0f";
const char* API_HOST = "cardmarket-api-tcg.p.rapidapi.com";

// Global variables
String currentCardId = "";  // No default card
String currentCardData = "";
BLECharacteristic* pCardDataCharacteristic = NULL;
bool deviceConnected = false;
// forward declaration so callbacks can call it before it's defined
void fetchCardData(String cardId);
// global advertising pointer so we can stop/start advertising during heavy ops
BLEAdvertising* pAdvertising = NULL;

// OLED display settings
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// BLE Server Callbacks
class MyServerCallbacks: public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) {
    deviceConnected = true;
    Serial.println("BLE Client Connected");
  }

  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    Serial.println("BLE Client Disconnected");
    BLEDevice::startAdvertising();
  }
};

// BLE Characteristic Callbacks - Receive Card ID from app
class CardIdCallbacks: public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *pCharacteristic) {
    String value = pCharacteristic->getValue().c_str();
    if (value.length() > 0) {
      currentCardId = value;
      Serial.printf("Received Card ID: %s\n", currentCardId.c_str());
      fetchCardData(currentCardId);
    }
  }
};

void fetchCardData(String cardId) {
  Serial.printf("Free heap before fetch: %u\n", ESP.getFreeHeap());
  // Stop advertising to free some RAM for TLS
  if (pAdvertising) {
    pAdvertising->stop();
    delay(50);
  }

  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println(F("Fetching..."));
  display.display();

  String apiUrl = String(API_BASE) + cardId;

  WiFiClientSecure client;
  client.setInsecure(); // skip cert verification for now

  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(client, apiUrl)) {
    Serial.println("http.begin failed");
  }
  http.addHeader(F("x-rapidapi-key"), API_KEY);
  http.addHeader(F("x-rapidapi-host"), API_HOST);

  int httpCode = http.GET();
  Serial.printf("HTTP Code: %d\n", httpCode);
  
  if (httpCode == 200) {
    String payload = http.getString();
    
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    
    if (!error) {
      const char* name = doc["data"]["name"];
      const char* rarity = doc["data"]["rarity"];
      float price = doc["data"]["prices"]["tcg_player"]["market_price"];
      
      Serial.println(F("\n=== Card Info ==="));
      Serial.println(name);
      Serial.println(rarity);
      Serial.printf("$%.2f\n", price);
      
      // Store card data as JSON for BLE
      JsonDocument responseDoc;
      responseDoc["id"] = cardId;
      responseDoc["name"] = name;
      responseDoc["rarity"] = rarity;
      responseDoc["price"] = price;
      serializeJson(responseDoc, currentCardData);
      
      // Send to connected BLE device
      if (deviceConnected && pCardDataCharacteristic != NULL) {
        pCardDataCharacteristic->setValue(currentCardData.c_str());
        pCardDataCharacteristic->notify();
        Serial.println("Card data sent via BLE");
      }
      
      display.clearDisplay();
      display.setCursor(0, 0);
      display.setTextSize(1);
      display.println(name);
      display.println(rarity);
      display.println();
      display.setTextSize(2);
      display.printf("$%.2f", price);
      display.display();
    } else {
      Serial.printf("JSON Error: %s\n", error.c_str());
      display.clearDisplay();
      display.setCursor(0, 0);
      display.setTextSize(1);
      display.println(F("Parse error"));
      display.display();
    }
  } else {
    Serial.printf("HTTP Error: %d\n", httpCode);
    display.clearDisplay();
    display.setCursor(0, 0);
    display.setTextSize(1);
    display.printf("HTTP Err: %d", httpCode);
    display.display();
  }
  http.end();

  // restart advertising
  if (pAdvertising) {
    delay(50);
    pAdvertising->start();
  }
  Serial.printf("Free heap after fetch: %u\n", ESP.getFreeHeap());
}

void setup() {
  Serial.begin(115200);
  
  // Initialize OLED
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("OLED fail"));
    for(;;);
  }
  
  display.setTextColor(SSD1306_WHITE);
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("ESP32-OLED"));
  display.println();
  display.println(F("Setup WiFi..."));
  display.display();
  
  // WiFiManager - auto creates AP if no saved credentials
  WiFiManager wm;
  
  // Pokemon-themed colors for captive portal
  const char* customCSS = "<style>"
    "h1{background:#FFDE00;color:#000;padding:15px;margin:-8px -8px 20px -8px;}"
    "button{background:#FFDE00;color:#000;border:none;}"
    "button:hover{background:#FFC700;}"
    "</style>";
  
  wm.setCustomHeadElement(customCSS);
  
  // Uncomment to reset saved WiFi credentials (for testing)
  // wm.resetSettings();
  
  // Try to connect to saved WiFi, or start AP for configuration (no password)
  bool res = wm.autoConnect("Card Flex");
  
  if(!res) {
    Serial.println(F("Failed to connect"));
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println(F("WiFi Failed!"));
    display.display();
    for(;;);
  } 
  
  Serial.println(F("WiFi connected!"));
  Serial.println(WiFi.localIP());
  
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println(F("WiFi Ready!"));
  display.println();
  display.println(WiFi.localIP());
  display.display();
  
  delay(2000);
  
  // Initialize BLE with unique device name
  Serial.println("Starting BLE...");
  uint64_t chipid = ESP.getEfuseMac();
  String deviceName = "Card Flex " + String((uint16_t)(chipid >> 32), HEX);
  deviceName.toUpperCase();
  
  BLEDevice::init(deviceName.c_str());
  Serial.printf("BLE Name: %s\n", deviceName.c_str());
  
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  
  BLEService *pService = pServer->createService(SERVICE_UUID);
  
  // Card ID Characteristic (Write) - App sends card ID to device
  BLECharacteristic *pCardIdCharacteristic = pService->createCharacteristic(
    CARD_ID_CHAR_UUID,
    BLECharacteristic::PROPERTY_WRITE
  );
  pCardIdCharacteristic->setCallbacks(new CardIdCallbacks());
  
  // Card Data Characteristic (Notify) - Device sends card data to app
  pCardDataCharacteristic = pService->createCharacteristic(
    CARD_DATA_CHAR_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  pCardDataCharacteristic->addDescriptor(new BLE2902());
  
  pService->start();
  
  pAdvertising = BLEDevice::getAdvertising();
  // Build advertisement and scan response with friendly TXT fields
  BLEAdvertisementData advData;
  BLEAdvertisementData scanResp;
  

  // Advertise the service UUID so centrals can filter (use advertiser API)
  pAdvertising->addServiceUUID(BLEUUID(SERVICE_UUID));

  // Add small manufacturer/service data (friendly info)
  std::string mfr = "CardFlex;fw=v0.1";
  advData.setManufacturerData(mfr);

  // Scan response: include human-readable name and additional service data
  scanResp.setName(deviceName.c_str());
  std::string svcData = "model=CardFlex;ver=0.1";
  scanResp.setServiceData(BLEUUID(SERVICE_UUID), svcData);

  pAdvertising->setAdvertisementData(advData);
  pAdvertising->setScanResponseData(scanResp);
  pAdvertising->start();
  
  Serial.println("BLE advertising started");
  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println(F("BLE Ready!"));
  display.println();
  display.println(F("Connect app to"));
  display.println(F("select a card"));
  display.display();
}

void loop() {
  // Nothing needed here
}