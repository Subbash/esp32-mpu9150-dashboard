#include <Arduino.h>
#include <Wire.h>
void setup(){Serial.begin(115200);delay(1000);Wire.begin(21,22);Wire.setClock(100000);Serial.println("I2C scan on SDA=21, SCL=22");}
void loop(){uint8_t found=0;for(uint8_t address=1;address<127;++address){Wire.beginTransmission(address);if(Wire.endTransmission()==0){Serial.printf("Found device at 0x%02X\n",address);++found;}}if(!found)Serial.println("No I2C devices found");Serial.println("Scan complete");delay(3000);}