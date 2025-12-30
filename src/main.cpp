#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// API Configuration
const char* API_URL = "https://cardmarket-api-tcg.p.rapidapi.com/pokemon/cards/19395";
const char* API_KEY = "d817ae26e4mshdb8eaa0dbc3ff09p1f0829jsn4be439c53c0f";
const char* API_HOST = "cardmarket-api-tcg.p.rapidapi.com";

// OLED display settings
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

void fetchCardData() {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println(F("Fetching..."));
  display.display();
  
  HTTPClient http;
  http.setTimeout(5000);
  http.begin(API_URL);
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
  wm.resetSettings();
  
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
  
  // Fetch card data
  fetchCardData();
}

void loop() {
  // Nothing needed here
}