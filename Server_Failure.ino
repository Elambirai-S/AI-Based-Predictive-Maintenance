#include"dht11.h"
DHT dht;
#define Gas_pin 15
void setup()
{
  Serial.begin(9600);
  pinMode(Gas_pin,INPUT);
}
void loop() {
  dht.dht_read(4);
  int Gas_val=analogRead(Gas_pin);
  Serial.println("TEMPERATURE:"+String(dht.temperature));
  Serial.println("HUMITITY:"+String(dht.RH));
  Serial.println("AIR QUALITY:"+String(Gas_val));
  if(dht.temperature>32){
    Serial.println("Server Environment Temperature is High@...");
  }
  if(Gas_val>500){
        Serial.println("Emergency!!!Toxic gas leak!!!!!");

  }
  
  delay(2000);
}