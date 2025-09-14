#include <NewPing.h>
#include <Arduino.h>
#include <Servo.h>
#include <ESP8266WiFi.h>
#include <ArduinoJson.h>
#include <ArduinoMqttClient.h>

#define TRIGGER_PIN D3
#define ECHO_PIN D2
#define MAX_DISTANCE 400
#define VALVE_OPENED 0
#define VALVE_CLOSED 180
#define ANALOG_IN_PIN A0
#define CLOSE_MINIMA 20
#define OPEN_MINIMA 3

NewPing sonar(TRIGGER_PIN, ECHO_PIN, MAX_DISTANCE);
float tempval1;
float tempval2;
int finalval;
Servo myservo;
int pos = VALVE_CLOSED;
const char *ssid = "Brainrot Machine 3000";
const char *password = "akusuka123";
WiFiClient wifiClient;

// Floats for ADC voltage & Input voltage
float adc_voltage = 0.0;
float in_voltage = 0.0;

// Floats for resistor values in divider (in ohms)
float R1 = 30000.0;
float R2 = 7500.0;

// Float for Reference Voltage
float ref_voltage = 3.3;

// Integer for ADC value
int adc_value = 0;
unsigned long lastMillis = 0; // Stores the last time the action was performed
unsigned long lastOpened = 0;
const long interval = 1000;
const long openTime = 30000;

MqttClient mqttClient(wifiClient);
const char broker[] = "aira.teguhbayu.xyz";
int port = 1883;
const char topic[] = "initopic";
JsonDocument doc;

void readV()
{
  adc_value = analogRead(ANALOG_IN_PIN);

  // Determine voltage at ADC input
  adc_voltage = (adc_value * ref_voltage) / 1024.0;

  // Calculate voltage at divider input
  in_voltage = adc_voltage / (R2 / (R1 + R2));
}

void setup()
{
  Serial.begin(57600);
  myservo.attach(D8);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED)
  { // Wait for the Wi-Fi to connect
    delay(1000);
    Serial.println(".");
  }
  Serial.println("Connection established!");
  Serial.print("IP address:\t");
  Serial.println(WiFi.localIP());

  Serial.print("Attempting to connect to the MQTT broker: ");

  Serial.println(broker);

  if (!mqttClient.connect(broker, port))
  {
    Serial.print("MQTT connection failed! Error code = ");
    Serial.println(mqttClient.connectError());
    while (1)
      ;
  }
  Serial.println("You're connected to the MQTT broker!");
  Serial.println();
}

void sendMqtt(char message[100])
{
  unsigned long currentMillis = millis();
  if (currentMillis - lastMillis >= interval)
  {
    lastMillis = currentMillis;

    mqttClient.beginMessage(topic);

    mqttClient.print(message);

    mqttClient.endMessage();
  }
}

void loop()
{
  mqttClient.poll();

  delay(20);
  // Serial.print("Ping: ");
  readV();
  int iterations = 5;
  tempval1 = ((sonar.ping_median(iterations) / 2) * 0.0343);
  if (tempval1 - tempval2 > 60 || tempval1 - tempval2 < -60)
  {
    tempval2 = (tempval1 * 0.02) + (tempval2 * 0.98);
  }
  else
  {
    tempval2 = (tempval1 * 0.4) + (tempval2 * 0.6);
  }
  finalval = tempval2;

  if (finalval <= OPEN_MINIMA && pos == VALVE_CLOSED)
  {
    pos = VALVE_OPENED;
    lastOpened = millis();
  }
  unsigned long currentMillis = millis();
  if (finalval >= CLOSE_MINIMA && pos == VALVE_OPENED & currentMillis - lastOpened >= openTime)
  {
    pos = VALVE_CLOSED;
  }
  myservo.write(pos);

  doc["valve_pos"] = pos;
  doc["water_level"] = finalval;
  doc["generated_v"] = ((int)(in_voltage * 100)) / 100.0;

  char jsonBuffer[100];
  serializeJson(doc, jsonBuffer);

  sendMqtt(jsonBuffer);

  // Serial.print(finalval);
  // Serial.println("cm");
}
