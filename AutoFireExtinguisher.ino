#include <WiFiS3.h>
#include <WiFiSSLClient.h>

// --- Network Settings (iPhone Tethering) ---
const char ssid[] = "soheiPhone";
const char pass[] = "soheitensai";

// Static IP Configuration for iPhone Tethering
IPAddress local_IP(172, 20, 10, 10);
IPAddress gateway(172, 20, 10, 1);
IPAddress subnet(255, 255, 255, 240); 

// --- Slack Webhook Settings ---
const char slackHost[] = "hooks.slack.com";
const char slackPath[] = "/services/T09LGNM34SG/B0AGQM4M8H0/V7zjo7Ya0aWTOR5RClZ0ASAI";

// --- Pin Definitions ---
const int FLAME_LEFT_PIN = 3;
const int FLAME_CENTER_PIN = 2;
const int FLAME_RIGHT_PIN = 4;
const int GAS_SENSOR_PIN = 12;

const int MOTOR_IN1 = 11; // Left Motor Forward
const int MOTOR_IN2 = 10; // Left Motor Backward
const int MOTOR_IN3 = 8; // Right Motor Forward
const int MOTOR_IN4 = 7; // Right Motor Backward

const int WATER_PUMP_PIN = 8;
const int BUZZER_PIN = 10;

// --- Thresholds & States ---
// Note: Adjust thresholds based on your actual sensor readings in the test environment.
// Some flame sensors output lower values when detecting strong light. 
// This code assumes HIGHER value = STRONGER fire/gas. If your sensor is inverted, change the logic.
const int FLAME_THRESHOLD = 300; 
const int GAS_THRESHOLD = 400;   

bool isAlarmActive = false;
bool slackNotified = false;

WiFiServer server(80);
WiFiSSLClient sslClient;

void setup() {
  Serial.begin(115200);
  
  // Initialize Pins
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_IN3, OUTPUT);
  pinMode(MOTOR_IN4, OUTPUT);
  pinMode(WATER_PUMP_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  
  // Network Setup
  WiFi.config(local_IP, gateway, gateway, subnet);
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, pass);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
  Serial.print("Web Server IP Address: ");
  Serial.println(WiFi.localIP()); // Should be 172.20.10.10
  
  server.begin();
}

void loop() {
  // Read Sensors
  int flameLeft = analogRead(FLAME_LEFT_PIN);
  int flameCenter = analogRead(FLAME_CENTER_PIN);
  int flameRight = analogRead(FLAME_RIGHT_PIN);
  int gasLevel = analogRead(GAS_SENSOR_PIN);
  
  // Check conditions
  bool fireDetected = (flameLeft > FLAME_THRESHOLD || flameCenter > FLAME_THRESHOLD || flameRight > FLAME_THRESHOLD);
  bool gasDetected = (gasLevel > GAS_THRESHOLD);
  
  if (fireDetected || gasDetected) {
    if (!isAlarmActive) {
      isAlarmActive = true;
    }
    if (!slackNotified) {
      // sendSlackNotification("🚨 ALERT: Fire or Gas detected by the system!");
      Serial.print("ALERT!");//デバッグ用,上の[//]を消せ
      slackNotified = true;
    }
    
    // Extinguishing Logic: Move towards the flame
    if (fireDetected) {
      trackFlame(flameLeft, flameCenter, flameRight);
    }
  } else {
    stopMotors();
    digitalWrite(WATER_PUMP_PIN, LOW); // Turn off water pump
    slackNotified = false; // Reset notification flag when safe
  }
  
  // Buzzer Control
  if (isAlarmActive) {
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    digitalWrite(BUZZER_PIN, LOW);
  }
  
  // Handle Web Interface requests
  handleWebClient(flameLeft, flameCenter, flameRight, gasLevel);
  
  delay(50); // Small delay for stability
}

// --- Tracking Logic ---
void trackFlame(int left, int center, int right) {
  // Determine the highest reading to find direction
  if (center >= left && center >= right) {
    moveForward();
    // Turn on water pump if the flame is very strong (close)
    if (center > FLAME_THRESHOLD + 200) {
      digitalWrite(WATER_PUMP_PIN, HIGH);
    } else {
      digitalWrite(WATER_PUMP_PIN, LOW);
    }
  } else if (left > center && left > right) {
    turnLeft();
    digitalWrite(WATER_PUMP_PIN, LOW);
  } else if (right > center && right > left) {
    turnRight();
    digitalWrite(WATER_PUMP_PIN, LOW);
  }
}

// --- Motor Controls (L298N) ---
void moveForward() {
  digitalWrite(MOTOR_IN1, HIGH); digitalWrite(MOTOR_IN2, LOW);
  digitalWrite(MOTOR_IN3, HIGH); digitalWrite(MOTOR_IN4, LOW);
}
void turnLeft() {
  digitalWrite(MOTOR_IN1, LOW);  digitalWrite(MOTOR_IN2, HIGH);
  digitalWrite(MOTOR_IN3, HIGH); digitalWrite(MOTOR_IN4, LOW);
}
void turnRight() {
  digitalWrite(MOTOR_IN1, HIGH); digitalWrite(MOTOR_IN2, LOW);
  digitalWrite(MOTOR_IN3, LOW);  digitalWrite(MOTOR_IN4, HIGH);
}
void stopMotors() {
  digitalWrite(MOTOR_IN1, LOW); digitalWrite(MOTOR_IN2, LOW);
  digitalWrite(MOTOR_IN3, LOW); digitalWrite(MOTOR_IN4, LOW);
}

// --- Web Server Logic ---
void handleWebClient(int fL, int fC, int fR, int gas) {
  WiFiClient client = server.available();
  if (client) {
    String currentLine = "";
    while (client.connected()) {
      if (client.available()) {
        char c = client.read();
        if (c == '\n') {
          if (currentLine.length() == 0) {
            // Send HTML response
            client.println("HTTP/1.1 200 OK");
            client.println("Content-type:text/html");
            client.println("Connection: close");
            client.println();
            
            client.println("<!DOCTYPE html><html>");
            client.println("<head><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">");
            client.println("<title>IoT Alert System</title></head>");
            client.println("<body style=\"font-family: Arial; text-align: center; margin-top: 50px;\">");
            client.println("<h1>Fire & Intrusion Alert System</h1>");
            
            client.print("<p><b>Flame Left:</b> "); client.print(fL); client.println("</p>");
            client.print("<p><b>Flame Center:</b> "); client.print(fC); client.println("</p>");
            client.print("<p><b>Flame Right:</b> "); client.print(fR); client.println("</p>");
            client.print("<p><b>Gas Level:</b> "); client.print(gas); client.println("</p>");
            
            client.print("<p><b>Alarm Status:</b> ");
            if (isAlarmActive) client.print("<span style=\"color:red;\">ACTIVE</span>");
            else client.print("<span style=\"color:green;\">NORMAL</span>");
            client.println("</p>");
            
            // Stop Alarm Button
            client.println("<p><a href=\"/stop\"><button style=\"padding: 15px; font-size: 16px; background-color: #f44336; color: white; border: none; border-radius: 5px;\">STOP ALARM</button></a></p>");
            
            client.println("<script>setTimeout(function(){location.reload()}, 3000);</script>"); // Auto-refresh every 3s
            client.println("</body></html>");
            client.println();
            break;
          } else {
            currentLine = "";
          }
        } else if (c != '\r') {
          currentLine += c;
        }
        
        // Check if user clicked "Stop Alarm"
        if (currentLine.endsWith("GET /stop")) {
          isAlarmActive = false;
          slackNotified = false;
        }
      }
    }
    client.stop();
  }
}

// --- Slack Notification ---
void sendSlackNotification(String message) {
  Serial.println("Connecting to Slack...");
  if (sslClient.connect(slackHost, 443)) {
    String payload = "{\"text\": \"" + message + "\"}";
    
    sslClient.print("POST ");
    sslClient.print(slackPath);
    sslClient.println(" HTTP/1.1");
    sslClient.print("Host: ");
    sslClient.println(slackHost);
    sslClient.println("Content-Type: application/json");
    sslClient.print("Content-Length: ");
    sslClient.println(payload.length());
    sslClient.println("Connection: close");
    sslClient.println();
    sslClient.println(payload);
    
    Serial.println("Slack notification sent!");
  } else {
    Serial.println("Slack connection failed.");
  }
  sslClient.stop();
}