#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// WiFi credentials - CHANGE THESE!
const char* ssid = "Piper's Wifi";
const char* password = "ResintrusteR";

// OLED display settings
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1  // Reset pin (or -1 if sharing Arduino reset pin)
#define SCREEN_ADDRESS 0x3C  // Common I2C address for SSD1306

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

void setup() {
  Serial.begin(115200);
  delay(5000);  // Wait 3 seconds for Serial Monitor to open
  
  Serial.println("Initializing OLED display...");
  
  // Initialize the OLED display
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println("SSD1306 allocation failed");
    for(;;);  // Don't proceed, loop forever
  }
  
  // Connect to WiFi
  Serial.println("\nConnecting to WiFi...");
  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println("\nWiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
  
  // Display WiFi status on OLED
  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.println("WiFi Connected!");
  display.println();
  display.println("IP:");
  display.println(WiFi.localIP());
  display.display();
  
  Serial.println("Ready!");
  
  // Fetch card data from RapidAPI
  Serial.println("\nFetching card data...");
  
  HTTPClient http;
  http.begin("https://cardmarket-api-tcg.p.rapidapi.com/pokemon/cards/19395");
  
  // Add RapidAPI headers
  http.addHeader("x-rapidapi-key", "d817ae26e4mshdb8eaa0dbc3ff09p1f0829jsn4be439c53c0f");
  http.addHeader("x-rapidapi-host", "cardmarket-api-tcg.p.rapidapi.com");
  
  int httpCode = http.GET();
  
  if (httpCode > 0) {
    Serial.printf("HTTP Response code: %d\n", httpCode);
    
    if (httpCode == 200) {
      String response = http.getString();
      
      // Parse JSON response
      JsonDocument doc;
      DeserializationError error = deserializeJson(doc, response);
      
      if (error) {
        Serial.print("JSON parse failed: ");
        Serial.println(error.c_str());
        return;
      }
      
      // Extract data from JSON
      String cardName = doc["data"]["name"].as<String>();      
      String rarity = doc["data"]["rarity"].as<String>();
      float marketPrice = doc["data"]["prices"]["tcg_player"]["market_price"];
      
      // Print to Serial
      Serial.println("\n=== Card Info ===");
      Serial.println("Name: " + cardName);      
      Serial.println("Rarity: " + rarity);
      Serial.printf("Market Price: $%.2f\n", marketPrice);
      
      // Display on OLED
      display.clearDisplay();
      display.setCursor(0, 0);
      display.setTextSize(1);
      display.println(cardName);      
      display.print(rarity);
      display.println();
      display.setTextSize(2);
      display.printf("$%.2f", marketPrice);
      display.display();
    }
  } else {
    Serial.printf("HTTP request failed: %s\n", http.errorToString(httpCode).c_str());
  }
  
  http.end();
}

void loop() {
  // Nothing needed here
}