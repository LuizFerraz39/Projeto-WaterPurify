// WaterPurify - controle da bomba pela condutividade
// Placa: Arduino UNO WiFi Rev2 (biblioteca WiFiNINA)
// Sonoff MINIR2 em modo DIY (API local, porta 8081)

#include <SPI.h>
#include <WiFiNINA.h>

// ---------- Configuracoes (preencher) ----------
const char SSID_REDE[]  = "NOME_DA_REDE";       // Wi-Fi 2,4 GHz da pousada
const char SENHA_REDE[] = "SENHA_DA_REDE";

IPAddress IP_SONOFF(192, 168, 0, 50);           // IP fixo reservado no roteador
const int PORTA_SONOFF = 8081;
const char DEVICE_ID[] = "";                    // numero do nome da rede ITEAD-xxxxxxxxxx

#define PIN_SENSOR A0
#define PIN_ALARME 6                            // LED vermelho com resistor de 220 ohms

const float LIMITE = 2.5;                       // em volts; valor real a definir (P01)
const unsigned long INTERVALO = 1000;           // verificacao a cada 1 s
const int TENTATIVAS = 3;                       // tentativas de desligar antes do alarme

// ---------- Wi-Fi ----------
void ConectarWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.print("Conectando ao Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    WiFi.begin(SSID_REDE, SENHA_REDE);
    for (int i = 0; i < 10 && WiFi.status() != WL_CONNECTED; i++) {
      delay(500);
      Serial.print(".");
    }
  }
  Serial.println();
  Serial.print("Conectado. IP do Arduino: ");
  Serial.println(WiFi.localIP());
}

// ---------- Comunicacao com o Sonoff ----------
// Envia um POST para a API DIY e devolve a resposta (texto vazio se falhar).
String RequisicaoSonoff(const char* caminho, const String& dados) {
  WiFiClient cliente;
  if (!cliente.connect(IP_SONOFF, PORTA_SONOFF)) {
    Serial.println("Sonoff nao respondeu");
    return "";
  }

  String corpo = String("{\"deviceid\":\"") + DEVICE_ID + "\",\"data\":" + dados + "}";

  cliente.print("POST ");
  cliente.print(caminho);
  cliente.print(" HTTP/1.1\r\nHost: ");
  cliente.print(IP_SONOFF);
  cliente.print(":");
  cliente.print(PORTA_SONOFF);
  cliente.print("\r\nContent-Type: application/json\r\nContent-Length: ");
  cliente.print(corpo.length());
  cliente.print("\r\nConnection: close\r\n\r\n");
  cliente.print(corpo);

  String resposta = "";
  unsigned long inicio = millis();
  while ((cliente.connected() || cliente.available()) && millis() - inicio < 3000) {
    while (cliente.available()) {
      resposta += (char)cliente.read();
    }
  }
  cliente.stop();
  return resposta;
}

// Pergunta o estado do rele: 1 = ligado, 0 = desligado, -1 = sem resposta.
int ConsultarEstadoSonoff() {
  String resposta = RequisicaoSonoff("/zeroconf/info", "{}");
  int pos = resposta.indexOf("switch");
  if (pos < 0) return -1;

  String trecho = resposta.substring(pos, pos + 16);
  if (trecho.indexOf("off") >= 0) return 0;
  if (trecho.indexOf("on") >= 0) return 1;
  return -1;
}

// Manda ligar (true) ou desligar (false) e confere se o Sonoff obedeceu.
bool EnviarSinalSonoff(bool ligar) {
  String dados = ligar ? "{\"switch\":\"on\"}" : "{\"switch\":\"off\"}";
  RequisicaoSonoff("/zeroconf/switch", dados);
  delay(300);
  return ConsultarEstadoSonoff() == (ligar ? 1 : 0);
}

// Faz o Sonoff voltar desligado depois de uma queda de energia.
void ConfigurarPartidaSonoff() {
  RequisicaoSonoff("/zeroconf/startup", "{\"startup\":\"off\"}");
}

// ---------- Sensor ----------
float LeitorCondutividade() {
  long soma = 0;
  for (int i = 0; i < 10; i++) {               // media de 10 leituras
    soma += analogRead(PIN_SENSOR);
    delay(5);
  }
  float tensao = (soma / 10.0) * (5.0 / 1023.0);
  Serial.print("Tensao do sensor: ");
  Serial.print(tensao);
  Serial.println(" V");
  return tensao;
}

bool ChecarLimite() {
  return LeitorCondutividade() > LIMITE;
}

// ---------- Programa principal ----------
void setup() {
  Serial.begin(9600);
  pinMode(PIN_ALARME, OUTPUT);
  digitalWrite(PIN_ALARME, LOW);

  ConectarWiFi();
  ConfigurarPartidaSonoff();
}

void loop() {
  ConectarWiFi();                              // reconecta se o Wi-Fi caiu

  int estado = ConsultarEstadoSonoff();

  if (estado == -1) {
    Serial.println("Falha de comunicacao com o Sonoff");
    digitalWrite(PIN_ALARME, HIGH);
  }
  else if (estado == 1 && ChecarLimite()) {
    Serial.println("Limite atingido: desligando a bomba");
    bool desligou = false;
    for (int i = 0; i < TENTATIVAS && !desligou; i++) {
      desligou = EnviarSinalSonoff(false);
    }
    if (desligou) {
      Serial.println("Bomba desligada");
    } else {
      Serial.println("ERRO: o Sonoff nao confirmou o desligamento");
    }
    digitalWrite(PIN_ALARME, HIGH);            // avisa que o limite foi atingido
  }
  else if (estado == 1) {
    digitalWrite(PIN_ALARME, LOW);             // bomba ligada e agua dentro do limite
  }

  delay(INTERVALO);
}
