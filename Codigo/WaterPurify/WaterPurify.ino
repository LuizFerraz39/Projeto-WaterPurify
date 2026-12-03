#include <EEPROM.h>
#include "GravityTDS.h"

GravityTDS gravityTds;

float tdsValue = 0;

// VARIAVEIS QUE VOCE PODE MUDAR
float temperature = 28; //  Coloque a temperatura media da agua do reservatorio
float LIMITE = 950; // Coloque o limite que voce quer atingir em ppm, o sensor le de 0-1000 ppm
float INTERVALO = 1000; // Coloque o intervalo de atualizacao do arduino em milisegundos

// PINOS DO ARDUINO
#define TdsSensorPin A1; // Pino do Sensor
const int RelePin = 9; // Pino do Modulo Rele


void setup()
{
    Serial.begin(115200);
    pinMode(RelePin, OUTPUT); // seta o pino do Rele como saida
    digitalWrite(RelePin, LOW); // seta o pino do Rele com nivel logico baixo
    gravityTds.setPin(TdsSensorPin); // seta o pino do Sensor
    gravityTds.setAref(5.0);  //reference voltage on ADC, default 5.0V on Arduino UNO
    gravityTds.setAdcRange(1024);  //1024 for 10bit ADC;4096 for 12bit ADC
    gravityTds.begin();  
}

void LigarRele(){
  digitalWrite(RelePin, HIGH);
}

void DesligarRele(){
  digitalWrite(RelePin, LOW);
}

float LeitorCondutividadePPM(){
    //temperature = readTemperature();  //add your temperature sensor and read it
    gravityTds.setTemperature(temperature);  // set the temperature and execute temperature compensation
    gravityTds.update();  //sample and calculate
    tdsValue = gravityTds.getTdsValue();  // then get the value
    Serial.print(tdsValue,0);
    Serial.println("ppm");
    return tdsValue;
}

int ChecarLimite() {
  return LeitorCondutividadePPM() > LIMITE;
}

void TempodeEstabilidade(){
    while (tdsValue > LIMITE * 0,70){ // Se o limite = 950, entao so permite ligar de novo quando tiver abaixo de 665
        delay(INTERVALO * 10);
        LeitorCondutividadePPM();
    }
}

void LigareDesligar(){
  if (ChecarLimite() == 1){
    DesligarRele();
    TempodeEstabilidade();
  }
  else{
    LigarRele();
  }
  delay(INTERVALO);
}

void loop()
{
    LigareDesligar();
}