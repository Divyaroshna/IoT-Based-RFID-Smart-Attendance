#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <time.h>

// --- PIN DEFINITIONS ---
#define RST_PIN D3   
#define SS_PIN  D8   
#define BUZZER_PIN D0

LiquidCrystal_I2C lcd(0x27, 16, 2); 
MFRC522 mfrc522(SS_PIN, RST_PIN);

// --- WIFI CREDENTIALS ---
const char* ssid = "@@@@";
const char* password = "$$$$";

ESP8266WebServer server(80);

// --- STUDENT DATABASE ---
struct Student {
  String uid;
  String name;
  bool isPresent;
  String timeIn;
};

// We have 9 students based on the cards you scanned
const int numStudents = 9;

// Replace "Student 1", "Student 2", etc., with your actual students' names
Student students[numStudents] = {
  {"E1 F3 13 01", "Student 1", false, "--:--:--"},
  {"02 8E E2 06", "Student 2", false, "--:--:--"},
  {"11 34 DD 06", "Student 3", false, "--:--:--"},
  {"1A 47 E0 06", "Student 4", false, "--:--:--"},
  {"87 9C 95 31", "Student 5", false, "--:--:--"},
  {"47 08 02 07", "Student 6", false, "--:--:--"},
  {"FD 6F DD 06", "Student 7", false, "--:--:--"},
  {"81 CB 69 5D", "Student 8", false, "--:--:--"},
  {"59 57 D3 3E", "Student 9", false, "--:--:--"}
};

// --- WEB PAGE HTML ---
void handleRoot() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<meta http-equiv='refresh' content='5'>"; // Auto refresh page every 5 seconds
  html += "<style>";
  html += "body { font-family: Arial, sans-serif; background-color: #f4f7f6; margin: 20px; }";
  html += "h2 { color: #333; text-align: center; }";
  html += "table { width: 100%; border-collapse: collapse; background-color: white; box-shadow: 0 1px 3px rgba(0,0,0,0.2); }";
  html += "th, td { border: 1px solid #ddd; padding: 12px; text-align: left; }";
  html += "th { background-color: #4CAF50; color: white; }";
  html += "tr:nth-child(even) { background-color: #f9f9f9; }";
  html += ".present { color: green; font-weight: bold; }";
  html += ".absent { color: red; }";
  html += "</style></head><body>";
  
  html += "<h2>Smart Attendance Sheet</h2>";
  html += "<table><tr><th>Student Name</th><th>RFID Tag</th><th>Status</th><th>Time In</th></tr>";
  
  for (int i = 0; i < numStudents; i++) {
    html += "<tr>";
    html += "<td>" + students[i].name + "</td>";
    html += "<td>" + students[i].uid + "</td>";
    
    if (students[i].isPresent) {
      html += "<td class='present'>Present</td>";
    } else {
      html += "<td class='absent'>Absent</td>";
    }
    
    html += "<td>" + students[i].timeIn + "</td>";
    html += "</tr>";
  }
  
  html += "</table></body></html>";
  server.send(200, "text/html", html);
}

// Function to get current time
String getCurrentTime() {
  time_t now = time(nullptr);
  struct tm* p_tm = localtime(&now);
  char timeStr[20];
  // Format: HH:MM:SS
  sprintf(timeStr, "%02d:%02d:%02d", p_tm->tm_hour, p_tm->tm_min, p_tm->tm_sec);
  return String(timeStr);
}

void setup() {
  Serial.begin(115200);
  SPI.begin();      
  mfrc522.PCD_Init(); 
  
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW); 

  Wire.begin(D2, D1);
  lcd.init();
  lcd.backlight();
  
  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");
  
  // --- CONNECT TO WIFI ---
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    lcd.print(".");
  }
  
  // --- CONFIGURE TIME (IST Timezone) ---
  // 19800 seconds = GMT +5:30 (India Standard Time).
  configTime(19800, 0, "pool.ntp.org", "time.nist.gov");

  // --- START WEB SERVER ---
  server.on("/", handleRoot);
  server.begin();
  
  Serial.println("");
  Serial.println("WiFi connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("IP Address:");
  lcd.setCursor(0, 1);
  lcd.print(WiFi.localIP());
  
  delay(4000); // Show IP on screen for 4 seconds
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Ready to Scan");
}

void loop() {
  // Handle web server requests
  server.handleClient();

  // Look for new cards
  if (!mfrc522.PICC_IsNewCardPresent() || !mfrc522.PICC_ReadCardSerial()) {
    return;
  }

  // Read the UID
  String cardUID = "";
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    cardUID += String(mfrc522.uid.uidByte[i] < 0x10 ? " 0" : " ");
    cardUID += String(mfrc522.uid.uidByte[i], HEX);
  }
  cardUID.trim();
  cardUID.toUpperCase();

  // Check if the scanned card exists in our database
  int studentIndex = -1;
  for (int i = 0; i < numStudents; i++) {
    if (students[i].uid == cardUID) {
      studentIndex = i;
      break;
    }
  }

  lcd.clear();
  
  // --- LOGIC: What to do with the card ---
  if (studentIndex == -1) {
    // Card not in the database
    digitalWrite(BUZZER_PIN, HIGH); delay(500); digitalWrite(BUZZER_PIN, LOW); // Long beep for error
    lcd.setCursor(0, 0);
    lcd.print("Unknown Card!");
    Serial.println("Unregistered Card Scanned: " + cardUID);
    
  } else {
    // Card IS in the database
    if (students[studentIndex].isPresent) {
      // ALREADY SCANNED LOGIC
      digitalWrite(BUZZER_PIN, HIGH); delay(50); digitalWrite(BUZZER_PIN, LOW); delay(50);
      digitalWrite(BUZZER_PIN, HIGH); delay(50); digitalWrite(BUZZER_PIN, LOW); // Double quick beep
      
      lcd.setCursor(0, 0);
      lcd.print("Already Scanned!");
      lcd.setCursor(0, 1);
      lcd.print(students[studentIndex].name);
      Serial.println(students[studentIndex].name + " is already present.");
      
    } else {
      // NEW SCAN LOGIC
      digitalWrite(BUZZER_PIN, HIGH); delay(150); digitalWrite(BUZZER_PIN, LOW); // Normal beep
      
      students[studentIndex].isPresent = true;
      students[studentIndex].timeIn = getCurrentTime();
      
      lcd.setCursor(0, 0);
      lcd.print("Welcome:");
      lcd.setCursor(0, 1);
      lcd.print(students[studentIndex].name);
      Serial.println(students[studentIndex].name + " logged present at " + students[studentIndex].timeIn);
    }
  }

  mfrc522.PICC_HaltA();

  // Wait before resetting LCD
  delay(2500); 
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Ready to Scan");
}