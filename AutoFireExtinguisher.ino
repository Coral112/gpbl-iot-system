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
// WARNING: Hide this webhook URL before making the code public (e.g., GitHub)
const char slackHost[] = "hooks.slack.com";
const char slackPath[] = "/services/T09LGNM34SG/B0AGQM4M8H0/V7zjo7Ya0aWTOR5RClZ0ASAI";

// --- Pin Definitions ---
// Digital Sensor Pins
const int FLAME_LEFT_PIN = 3;
const int FLAME_CENTER_PIN = 2;
const int FLAME_RIGHT_PIN = 4;
const int GAS_SENSOR_PIN = 12;

// Motor Control Pins (L298N)
const int MOTOR_IN1 = 11; // Left Motor Forward
const int MOTOR_IN2 = 10; // Left Motor Backward (WARNING: Conflicts with BUZZER_PIN)
const int MOTOR_IN3 = 8;  // Right Motor Forward (WARNING: Conflicts with WATER_PUMP_PIN)
const int MOTOR_IN4 = 7;  // Right Motor Backward

// Output Pins
const int WATER_PUMP_PIN = 8; // WARNING: Conflicts with MOTOR_IN3
const int BUZZER_PIN = 10;    // WARNING: Conflicts with MOTOR_IN2

// --- Sensor States ---
// Set to HIGH or LOW depending on what your digital sensor outputs when it detects fire/gas.
// If the sensor does not react, try changing this to LOW.
const int DETECT_STATE = HIGH; 

bool isAlarmActive = false;
bool slackNotified = false;

WiFiServer server(80);
WiFiSSLClient sslClient;

void setup() {
  Serial.begin(115200);
  
  // Initialize Sensor Pins as INPUT
  pinMode(FLAME_LEFT_PIN, INPUT);
  pinMode(FLAME_CENTER_PIN, INPUT);
  pinMode(FLAME_RIGHT_PIN, INPUT);
  pinMode(GAS_SENSOR_PIN, INPUT);

  // Initialize Output Pins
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
  // Read Sensors (Digital Logic: 1 or 0)
  int flameLeft = digitalRead(FLAME_LEFT_PIN);
  int flameCenter = digitalRead(FLAME_CENTER_PIN);
  int flameRight = digitalRead(FLAME_RIGHT_PIN);
  int gasLevel = digitalRead(GAS_SENSOR_PIN);
  
  // Check conditions
  bool fireDetected = (flameLeft == DETECT_STATE || flameCenter == DETECT_STATE || flameRight == DETECT_STATE);
  bool gasDetected = (gasLevel == DETECT_STATE);
  
  if (fireDetected || gasDetected) {
    if (!isAlarmActive) {
      isAlarmActive = true;
    }
    if (!slackNotified) {
      // Uncomment the line below to enable actual Slack notifications
      // sendSlackNotification("🚨 ALERT: Fire or Gas detected by the system!");
      Serial.println("ALERT! - Fire/Gas Detected"); // Debugging 
      slackNotified = true;
    }
    
    // Extinguishing Logic: Move towards the flame
    if (fireDetected) {
      trackFlameDigital(flameLeft, flameCenter, flameRight);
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

// --- Tracking Logic (Digital Version) ---
void trackFlameDigital(int left, int center, int right) {
  // Determine direction based on digital states (1 or 0)
  if (center == DETECT_STATE) {
    moveForward();
    // Turn on water pump if the center sensor detects fire
    digitalWrite(WATER_PUMP_PIN, HIGH);
  } else if (left == DETECT_STATE) {
    turnLeft();
    digitalWrite(WATER_PUMP_PIN, LOW);
  } else if (right == DETECT_STATE) {
    turnRight();
    digitalWrite(WATER_PUMP_PIN, LOW);
  } else {
    stopMotors();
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
        
        // Fixed: Use indexOf for reliable HTTP GET request parsing
        if (currentLine.indexOf("GET /stop") >= 0) {
          isAlarmActive = false;
          slackNotified = false;
        }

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
            
            // Print digital states (1 or 0)
            client.print("<p><b>Flame Left (Digital):</b> "); client.print(fL); client.println("</p>");
            client.print("<p><b>Flame Center (Digital):</b> "); client.print(fC); client.println("</p>");
            client.print("<p><b>Flame Right (Digital):</b> "); client.print(fR); client.println("</p>");
            client.print("<p><b>Gas Level (Digital):</b> "); client.print(gas); client.println("</p>");
            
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