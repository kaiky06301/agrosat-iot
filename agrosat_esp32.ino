/*
 * =====================================================================
 *  AgroSat - Agricultura de Precisao | Global Solution FIAP 2026/1
 *  Disciplina: IoT / Disruptive Architectures
 * ---------------------------------------------------------------------
 *  Plataforma: ESP32 (simulavel no Wokwi -> https://wokwi.com)
 *
 *  O ESP32 fica no TALHAO medindo o solo e o ambiente, mostra as
 *  leituras no LCD, expoe uma API REST por Wi-Fi, publica as leituras
 *  via MQTT e aciona a BOMBA de irrigacao automaticamente quando o
 *  solo fica seco (alem de alertar com LED + buzzer).
 *
 *  ENTRADAS (2 sensores):
 *    - Umidade do solo  -> potenciometro (simula o sensor) no GPIO34 (ADC)
 *    - DHT22            -> temperatura e umidade do AR no GPIO15
 *    (luminosidade tambem e lida de um LDR/pot no GPIO35 p/ completar
 *     os campos do contrato de dominio LeituraSensor)
 *
 *  SAIDAS (2 atuadores):
 *    - Rele -> BOMBA de irrigacao no GPIO26
 *    - LED de alerta de seca no GPIO2  +  Buzzer de alerta no GPIO27
 *
 *  DISPLAY:
 *    - LCD I2C 16x2 (endereco 0x27) - SDA=GPIO21, SCL=GPIO22
 *
 *  Campos do contrato (LeituraSensor, camelCase):
 *    umidadeSolo, temperatura, umidadeAr, luminosidade
 * =====================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>

// ------------------------- CONFIGURACAO -----------------------------

// Wi-Fi (no Wokwi use SSID "Wokwi-GUEST" e senha vazia)
const char* WIFI_SSID     = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// MQTT (broker publico para teste; pode trocar pelo seu)
const char* MQTT_BROKER   = "broker.hivemq.com";
const int   MQTT_PORT     = 1883;
const char* MQTT_TOPIC    = "agrosat/leitura";
const char* MQTT_CLIENT_ID = "agrosat-esp32";

// Identificacao da leitura (espelha o contrato de dominio)
const int   ID_SENSOR     = 1;   // Sensor.id instalado no talhao

// ------------------------- PINOS ------------------------------------
#define PINO_UMIDADE_SOLO  34   // ADC1_CH6 - potenciometro (umidade do solo)
#define PINO_LDR           35   // ADC1_CH7 - LDR/pot (luminosidade)
#define PINO_DHT           15   // DHT22 (temperatura + umidade do ar)
#define PINO_RELE          26   // Rele -> BOMBA de irrigacao
#define PINO_LED_ALERTA     2   // LED de alerta de seca
#define PINO_BUZZER        27   // Buzzer de alerta de seca

#define DHTTYPE DHT22

// ------------------------- REGRA DE NEGOCIO -------------------------
// Limiar de seca: abaixo disso liga alerta e (no modo AUTO) a bomba.
const int LIMIAR_UMIDADE_SECA = 20;   // %

// ------------------------- OBJETOS GLOBAIS --------------------------
LiquidCrystal_I2C lcd(0x27, 16, 2);
DHT dht(PINO_DHT, DHTTYPE);
WebServer server(80);
WiFiClient   espClient;
PubSubClient mqtt(espClient);

// ------------------------- ESTADO -----------------------------------
struct Leitura {
  int   umidadeSolo;    // %
  float temperatura;    // graus Celsius
  float umidadeAr;      // %
  int   luminosidade;   // %
};

Leitura leituraAtual = {0, 0.0, 0.0, 0};
bool  bombaLigada     = false;   // estado do rele/bomba
bool  modoAuto        = true;    // AUTO liga a bomba sozinha; MANUAL nao
bool  alertaSeca      = false;   // LED/buzzer ligados?

unsigned long ultimaLeitura = 0;
const unsigned long INTERVALO_LEITURA = 2000;   // ms
unsigned long ultimoMqtt = 0;
const unsigned long INTERVALO_MQTT = 5000;      // ms

// =====================================================================
//  LEITURA DOS SENSORES
// =====================================================================
void lerSensores() {
  // Potenciometro 0..4095 -> umidade do solo 0..100%
  int adcSolo = analogRead(PINO_UMIDADE_SOLO);
  leituraAtual.umidadeSolo = map(adcSolo, 0, 4095, 0, 100);

  // LDR/pot -> luminosidade 0..100%
  int adcLdr = analogRead(PINO_LDR);
  leituraAtual.luminosidade = map(adcLdr, 0, 4095, 0, 100);

  // DHT22 -> temperatura e umidade do ar
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t)) leituraAtual.temperatura = t;
  if (!isnan(h)) leituraAtual.umidadeAr   = h;
}

// =====================================================================
//  LOGICA DE ALERTA E IRRIGACAO
// =====================================================================
void aplicarRegras() {
  alertaSeca = (leituraAtual.umidadeSolo < LIMIAR_UMIDADE_SECA);

  // LED + buzzer de alerta de seca
  digitalWrite(PINO_LED_ALERTA, alertaSeca ? HIGH : LOW);
  if (alertaSeca) {
    tone(PINO_BUZZER, 2000);   // bipe continuo de alerta
  } else {
    noTone(PINO_BUZZER);
  }

  // No modo AUTO a bomba liga/desliga sozinha conforme a seca.
  if (modoAuto) {
    if (alertaSeca && !bombaLigada) {
      ligarBomba();
    } else if (!alertaSeca && bombaLigada) {
      desligarBomba();
    }
  }
}

void ligarBomba() {
  bombaLigada = true;
  digitalWrite(PINO_RELE, HIGH);
}

void desligarBomba() {
  bombaLigada = false;
  digitalWrite(PINO_RELE, LOW);
}

// =====================================================================
//  DISPLAY LCD
// =====================================================================
void atualizarLCD() {
  lcd.clear();
  // Linha 1: umidade do solo + estado da bomba
  lcd.setCursor(0, 0);
  lcd.print("Solo:");
  lcd.print(leituraAtual.umidadeSolo);
  lcd.print("% ");
  lcd.print(bombaLigada ? "BOMBA-ON" : "BOMBA-off");

  // Linha 2: temperatura + umidade do ar ou alerta de seca
  lcd.setCursor(0, 1);
  if (alertaSeca) {
    lcd.print("!! ALERTA SECA !!");
  } else {
    lcd.print("T:");
    lcd.print(leituraAtual.temperatura, 1);
    lcd.print("C Ar:");
    lcd.print(leituraAtual.umidadeAr, 0);
    lcd.print("%");
  }
}

// =====================================================================
//  MONTA O JSON DA LEITURA (nomes do contrato de dominio)
// =====================================================================
String montarJsonLeitura() {
  StaticJsonDocument<256> doc;
  doc["idSensor"]     = ID_SENSOR;
  doc["umidadeSolo"]  = leituraAtual.umidadeSolo;
  doc["temperatura"]  = leituraAtual.temperatura;
  doc["umidadeAr"]    = leituraAtual.umidadeAr;
  doc["luminosidade"] = leituraAtual.luminosidade;
  doc["dataHora"]     = millis();   // sem RTC: tempo desde boot (ms)
  String out;
  serializeJson(doc, out);
  return out;
}

String montarJsonStatus() {
  StaticJsonDocument<256> doc;
  doc["idSensor"]    = ID_SENSOR;
  doc["wifi"]        = (WiFi.status() == WL_CONNECTED);
  doc["ip"]          = WiFi.localIP().toString();
  doc["mqtt"]        = mqtt.connected();
  doc["bombaLigada"] = bombaLigada;
  doc["modo"]        = modoAuto ? "AUTO" : "MANUAL";
  doc["alertaSeca"]  = alertaSeca;
  doc["limiarSeca"]  = LIMIAR_UMIDADE_SECA;
  doc["uptimeMs"]    = millis();
  String out;
  serializeJson(doc, out);
  return out;
}

// =====================================================================
//  HANDLERS REST
// =====================================================================
void enviarJson(int codigo, const String& corpo) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(codigo, "application/json", corpo);
}

// GET /leitura -> umidadeSolo, temperatura, umidadeAr, luminosidade
void handleLeitura() {
  enviarJson(200, montarJsonLeitura());
}

// GET /status -> estado geral do dispositivo
void handleStatus() {
  enviarJson(200, montarJsonStatus());
}

// POST /irrigar -> liga a bomba (modo MANUAL)
void handleIrrigarOn() {
  modoAuto = false;
  ligarBomba();
  enviarJson(200, "{\"ok\":true,\"bombaLigada\":true,\"modo\":\"MANUAL\"}");
}

// GET /irrigar/off -> desliga a bomba (modo MANUAL)
void handleIrrigarOff() {
  modoAuto = false;
  desligarBomba();
  enviarJson(200, "{\"ok\":true,\"bombaLigada\":false,\"modo\":\"MANUAL\"}");
}

// GET /modo/auto -> volta ao modo automatico
void handleModoAuto() {
  modoAuto = true;
  enviarJson(200, "{\"ok\":true,\"modo\":\"AUTO\"}");
}

// Trata requisicoes OPTIONS (CORS pre-flight do dashboard)
void handleOptions() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET,POST,OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.send(204);
}

void handleNotFound() {
  enviarJson(404, "{\"erro\":\"rota nao encontrada\"}");
}

void configurarRotas() {
  server.on("/leitura",     HTTP_GET,     handleLeitura);
  server.on("/status",      HTTP_GET,     handleStatus);
  server.on("/irrigar",     HTTP_POST,    handleIrrigarOn);
  server.on("/irrigar/off", HTTP_GET,     handleIrrigarOff);
  server.on("/modo/auto",   HTTP_GET,     handleModoAuto);
  server.on("/irrigar",     HTTP_OPTIONS, handleOptions);
  server.onNotFound(handleNotFound);
}

// =====================================================================
//  WI-FI E MQTT
// =====================================================================
void conectarWifi() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Conectando WiFi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int tentativas = 0;
  while (WiFi.status() != WL_CONNECTED && tentativas < 40) {
    delay(250);
    Serial.print(".");
    tentativas++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.print("WiFi OK. IP: ");
    Serial.println(WiFi.localIP());
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("IP do AgroSat:");
    lcd.setCursor(0, 1);
    lcd.print(WiFi.localIP().toString());
    delay(2500);
  } else {
    Serial.println("\nFalha no WiFi.");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("WiFi FALHOU");
    delay(1500);
  }
}

void conectarMqtt() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (mqtt.connected()) return;
  if (mqtt.connect(MQTT_CLIENT_ID)) {
    Serial.println("MQTT conectado.");
  } else {
    Serial.print("MQTT falhou, rc=");
    Serial.println(mqtt.state());
  }
}

void publicarMqtt() {
  if (!mqtt.connected()) return;
  String payload = montarJsonLeitura();
  mqtt.publish(MQTT_TOPIC, payload.c_str());
}

// =====================================================================
//  SETUP
// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(200);

  // Pinos de saida
  pinMode(PINO_RELE, OUTPUT);
  pinMode(PINO_LED_ALERTA, OUTPUT);
  pinMode(PINO_BUZZER, OUTPUT);
  digitalWrite(PINO_RELE, LOW);
  digitalWrite(PINO_LED_ALERTA, LOW);

  // LCD I2C
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("AgroSat ESP32");
  lcd.setCursor(0, 1);
  lcd.print("Iniciando...");
  delay(1500);

  // DHT
  dht.begin();

  // Wi-Fi
  conectarWifi();

  // MQTT
  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  conectarMqtt();

  // WebServer REST
  configurarRotas();
  server.begin();
  Serial.println("WebServer REST iniciado na porta 80.");
}

// =====================================================================
//  LOOP
// =====================================================================
void loop() {
  server.handleClient();

  if (!mqtt.connected()) {
    conectarMqtt();
  }
  mqtt.loop();

  unsigned long agora = millis();

  // Ciclo de leitura + regras + LCD
  if (agora - ultimaLeitura >= INTERVALO_LEITURA) {
    ultimaLeitura = agora;
    lerSensores();
    aplicarRegras();
    atualizarLCD();

    Serial.print("Solo=");      Serial.print(leituraAtual.umidadeSolo);
    Serial.print("% Temp=");    Serial.print(leituraAtual.temperatura);
    Serial.print("C Ar=");      Serial.print(leituraAtual.umidadeAr);
    Serial.print("% Lum=");     Serial.print(leituraAtual.luminosidade);
    Serial.print("% Bomba=");   Serial.println(bombaLigada ? "ON" : "off");
  }

  // Publicacao MQTT periodica
  if (agora - ultimoMqtt >= INTERVALO_MQTT) {
    ultimoMqtt = agora;
    publicarMqtt();
  }
}
