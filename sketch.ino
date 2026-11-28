/*
  Mackenzie - Objetos Inteligentes Conectados - A4
  MONITORAMENTO DE SINAIS VITAIS COM IoT E ALERTAS AUTOMATICOS
  Simulacao didatica em Wokwi: ESP32 + chip virtual MAX30102 + LED.
  Nao faz medicoes reais nem diagnostico.

  Projeto-base do chip virtual (terceiro):
  https://wokwi.com/projects/475585222608740353
  Os registros 0x00 e 0x01 usados abaixo sao uma convencao desse chip
  customizado, NAO registradores de BPM/SpO2 de um MAX30102 fisico.
*/
#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <PubSubClient.h>

// Se mudou o topico no painel, altere a mesma string aqui.
const char* BASE = "mackenzie/ods3/hs2026a4";
const char* BROKER = "broker.hivemq.com";
const uint16_t BROKER_PORT = 1883;
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";

const uint8_t SENSOR_ADDR = 0x57;
const uint8_t PIN_SDA = 21;
const uint8_t PIN_SCL = 22;
const uint8_t PIN_LED = 4;

const unsigned long SAMPLE_INTERVAL = 3000;
const unsigned long RETRY_INTERVAL = 4000;
// SOMENTE demonstracao tecnica, nao interpretar como parametros clinicos.
const int LIM_BPM_ALTO = 120;
const int LIM_SPO2_BAIXO = 94;

WiFiClient rede;
PubSubClient mqtt(rede);
String clientId, topicData, topicCmd, topicCmdAck, topicSensorAck, topicSensorRTT, topicLed;
unsigned long lastSample = 0, lastAttempt = 0, sampleStart = 0;
uint32_t seq = 0;
bool samplePending = false, sensorValid = false, ledOn = false;
int bpm = 0, spo2 = 0;

enum LedMode { AUTO, FORCE_ON, FORCE_OFF };
LedMode mode = AUTO;

bool readVirtualRegister(uint8_t reg, uint8_t &out) {
  Wire.beginTransmission(SENSOR_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(SENSOR_ADDR, (uint8_t)1) != 1) return false;
  if (!Wire.available()) return false;
  out = Wire.read();
  return true;
}

bool readVirtualVitals(int &outBpm, int &outSpo2) {
  uint8_t hr = 0, oxy = 0;
  if (!readVirtualRegister(0x00, hr)) return false;
  if (!readVirtualRegister(0x01, oxy)) return false;
  outBpm = hr;
  outSpo2 = oxy;
  return hr >= 30 && hr <= 240 && oxy >= 70 && oxy <= 100;
}

const char* modeLabel() {
  if (mode == FORCE_ON) return "ON";
  if (mode == FORCE_OFF) return "OFF";
  return "AUTO";
}

void updateLed() {
  bool alarm = sensorValid && (bpm > LIM_BPM_ALTO || spo2 < LIM_SPO2_BAIXO);
  bool desired = (mode == FORCE_ON) || (mode == AUTO && alarm);
  digitalWrite(PIN_LED, desired ? HIGH : LOW);
  ledOn = desired;
}

void announceLed() {
  if (!mqtt.connected()) return;
  char msg[128];
  snprintf(msg, sizeof(msg), "{\"led\":%s,\"modo\":\"%s\",\"simulacao\":true}",
           ledOn ? "true" : "false", modeLabel());
  mqtt.publish(topicLed.c_str(), msg, false);
}

void callback(char* topic, byte* payload, unsigned int len) {
  if (len == 0 || len > 95) return;
  char buffer[96];
  memcpy(buffer, payload, len);
  buffer[len] = '\0';
  String text(buffer);
  String topicStr(topic);

  // Recebimento da confirmacao do painel: atraso ida + volta via MQTT.
  if (topicStr == topicSensorAck) {
    uint32_t ackSeq = (uint32_t)strtoul(text.c_str(), nullptr, 10);
    if (samplePending && ackSeq == seq) {
      unsigned long sensorRtt = millis() - sampleStart;
      samplePending = false;
      char msg[125];
      snprintf(msg, sizeof(msg), "{\"seq\":%lu,\"rtt_ms\":%lu,\"metodo\":\"sensor-painel-ack\"}",
               (unsigned long)seq, sensorRtt);
      mqtt.publish(topicSensorRTT.c_str(), msg, false);
      Serial.printf("MEDICAO_SENSOR_RTT,%lu,%lu ms (ida+volta)\n",
                    (unsigned long)seq, sensorRtt);
    }
    return;
  }

  if (topicStr != topicCmd) return;
  // Formato: ON|id, OFF|id ou AUTO|id
  int bar = text.indexOf('|');
  String cmd = (bar >= 0) ? text.substring(0, bar) : text;
  String id = (bar >= 0) ? text.substring(bar + 1) : "sem_id";
  cmd.trim();
  cmd.toUpperCase();
  if (id.length() > 45) id = id.substring(0, 45);

  if (cmd == "ON") mode = FORCE_ON;
  else if (cmd == "OFF") mode = FORCE_OFF;
  else if (cmd == "AUTO") mode = AUTO;
  else {
    Serial.println("Comando MQTT invalido: " + cmd);
    return;
  }
  unsigned long t0 = micros();
  updateLed();
  unsigned long localUs = micros() - t0;
  char ack[160];
  snprintf(ack, sizeof(ack),
           "{\"id\":\"%s\",\"comando\":\"%s\",\"led\":%s,\"acao_local_us\":%lu}",
           id.c_str(), cmd.c_str(), ledOn ? "true" : "false", localUs);
  mqtt.publish(topicCmdAck.c_str(), ack, false);
  announceLed();
  Serial.printf("COMANDO_MQTT,%s,LED=%s,acao_local=%lu us\n",
                cmd.c_str(), ledOn ? "ON" : "OFF", localUs);
}

void reconnectNetwork() {
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastAttempt >= RETRY_INTERVAL) {
      lastAttempt = millis();
      WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
      Serial.println("Tentando Wi-Fi Wokwi-GUEST...");
    }
    return;
  }
  if (!mqtt.connected() && millis() - lastAttempt >= RETRY_INTERVAL) {
    lastAttempt = millis();
    Serial.printf("Conectando ao broker MQTT %s:%d...\n", BROKER, BROKER_PORT);
    if (mqtt.connect(clientId.c_str())) {
      Serial.println("MQTT CONECTADO!");
      mqtt.subscribe(topicCmd.c_str());
      mqtt.subscribe(topicSensorAck.c_str());
      announceLed();
    } else {
      Serial.printf("Falha MQTT, state=%d; tentando novamente\n", mqtt.state());
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  topicData = String(BASE) + "/sinais";
  topicCmd = String(BASE) + "/alerta/comando";
  topicCmdAck = String(BASE) + "/alerta/ack";
  topicSensorAck = String(BASE) + "/sinais/ack";
  topicSensorRTT = String(BASE) + "/latencia/sensor_rtt";
  topicLed = String(BASE) + "/alerta/estado";

  clientId = "mackenzie_a4_esp32_" + String((uint32_t)ESP.getEfuseMac(), HEX);
  mqtt.setServer(BROKER, BROKER_PORT);
  mqtt.setCallback(callback);
  mqtt.setBufferSize(512);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
  lastAttempt = millis();
  lastSample = millis();
  Serial.println("==== A4 MACKENZIE / SIMULACAO WOKWI ====");
  Serial.println("Sensor MAX30102 VIRTUAL (registradores simplificados 0x00/0x01)");
  Serial.println("Broker HiveMQ: broker.hivemq.com:1883");
  Serial.print("Topicos: "); Serial.println(BASE);
}

void loop() {
  reconnectNetwork();
  mqtt.loop();
  unsigned long now = millis();
  if (now - lastSample < SAMPLE_INTERVAL) return;
  lastSample = now;

  // A medida comeca antes da aquisicao I2C e termina ao voltar o ACK do painel.
  sampleStart = millis();
  sensorValid = readVirtualVitals(bpm, spo2);
  updateLed();

  if (!sensorValid) {
    Serial.println("MAX30102 virtual: sem leitura valida. Confira a ligacao I2C e o chip do projeto-base.");
    bpm = 0;
    spo2 = 0;
  }
  if (!mqtt.connected()) {
    Serial.println("Amostra local sem conexao MQTT.");
    return;
  }
  seq++;
  char data[220];
  snprintf(data, sizeof(data),
           "{\"seq\":%lu,\"bpm\":%d,\"spo2\":%d,\"valido\":%s,\"led\":%s,\"simulacao\":true,\"t_esp_ms\":%lu}",
           (unsigned long)seq, bpm, spo2,
           sensorValid ? "true" : "false", ledOn ? "true" : "false", sampleStart);
  samplePending = mqtt.publish(topicData.c_str(), data, false);
  announceLed();
  Serial.printf("PUBLICADO seq=%lu bpm=%d SpO2=%d valid=%d LED=%d\n",
                (unsigned long)seq, bpm, spo2, sensorValid, ledOn);
}
