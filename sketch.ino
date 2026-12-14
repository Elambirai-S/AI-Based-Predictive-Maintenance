#include <WiFi.h>
#include <Wire.h>
#include <BMA222.h>

// WiFi credentials
char ssid[] = "Username";  
char password[] = "password";  

WiFiServer server(80);  // Start web server on port 80

BMA222 mySensor;  // Initialize accelerometer sensor

void setup() {
  Serial.begin(115200);

  // Initialize accelerometer
  Wire.begin();
  mySensor.begin();
  uint8_t chipID = mySensor.chipID();
  Serial.print("Accelerometer chipID: ");
  Serial.println(chipID);

  // Connect to WiFi
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(300);
  }

  Serial.println("\nConnected to WiFi!");
// Wait until IP address is allocated
  while (WiFi.localIP() == INADDR_NONE) {
    // print dots while we wait for an ip addresss
    Serial.print(".");
    delay(300);
  }

  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  server.begin();  // Start web server
}

void loop() {
  WiFiClient client = server.available();  // Check for incoming clients

  if (client) {
    Serial.println("New Client Connected!");
    while (client.connected()) {
      if (client.available()) {
        char c = client.read();
        Serial.write(c);
        if (c == '\n') {

          // Read accelerometer data
          int8_t x = mySensor.readXData();
          int8_t y = mySensor.readYData();
          int8_t z = mySensor.readZData();

          // Print accelerometer data to Serial Monitor
          Serial.print("Accelerometer Data - X: ");
          Serial.print(x);
          Serial.print(" Y: ");
          Serial.print(y);
          Serial.print(" Z: ");
          Serial.println(z);

          // Send HTTP Response
          client.println("HTTP/1.1 200 OK");
          client.println("Content-type:text/html");
          client.println();
          client.println("<html><head>");
          client.println("<meta http-equiv='refresh' content='5'>");  // Auto-refresh every 5 seconds
          client.println("<title>Accelerometer Data</title></head>");
          client.println("<body align=center>");
          client.println("<h1 style='color:blue;'>Accelerometer Data</h1>");

          // Accelerometer Data Display
          client.print("<p><strong>X:</strong> ");
          client.print(x);
          client.println("</p>");

          client.print("<p><strong>Y:</strong> ");
          client.print(y);
          client.println("</p>");

          client.print("<p><strong>Z:</strong> ");
          client.print(z);
          client.println("</p>");

          client.println("</body></html>");
          break;
        }
      }
    }
    client.stop();
    Serial.println("Client Disconnected.");
  }
}