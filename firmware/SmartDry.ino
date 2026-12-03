/*
 SmartDry 2.0 - Wi-Fi + ThingsBoard MQTT/RPC + Bluetooth Classic
 ESP32 WROOM-32 | Arduino-ESP32 3.x | ArduinoJson 7.x
 GPIO23 (botao da porta) propositalmente pendente.
*/
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <BluetoothSerial.h>
#include <math.h>

// ===== CONFIGURACAO LOCAL =====
const char* WIFI_SSID  = "";
const char* WIFI_SENHA = "";
const char* MQTT_HOST = "";  
const uint16_t MQTT_PORTA = 1883;
const uint16_t AEDES_PORTA = 1884;
const char* TOPICO_AEDES = "";
const char* TOKEN = "";
const char* GRUPO = "";

// ===== PINAGEM =====
const uint8_t PINO_TEMP = 34, PINO_UMIDADE = 35, PINO_LDR = 32;
const uint8_t PINO_BOTAO = 4;
const uint8_t PINO_RELE = 18, PINO_PWM = 22, PINO_ALARME = 19;
// GPIO 23 reservado para a porta; nao usar ate corrigir a montagem.

// ===== CONSTANTES =====
const unsigned long PERIODO_LEITURA = 500;
const unsigned long PERIODO_TELEMETRIA = 5000;
const unsigned long PERIODO_RECONEXAO = 5000;
const unsigned long DEBOUNCE_MS = 50;
const uint8_t NUM_AMOSTRAS = 10;
const float TEMP_ALARME_ON = 120.0f;
const float TEMP_ALARME_OFF = 115.0f;
const float OBSTRUCAO_ALARME = 150.0f;
const char* TOPICO_TELEMETRIA = "v1/devices/me/telemetry";
const char* TOPICO_ATRIBUTOS = "v1/devices/me/attributes";
const char* TOPICO_RPC = "v1/devices/me/rpc/request/+";

WiFiClient wifiClient;
WiFiClient wifiClientAedes;
PubSubClient mqtt(wifiClient);       // ThingsBoard: 1883
PubSubClient mqttAedes(wifiClientAedes); // Node-RED/Aedes: 1884
BluetoothSerial SerialBT;

unsigned long ultimaLeitura = 0, ultimaTelemetria = 0;
unsigned long ultimaWiFi = 0, ultimaMQTT = 0, ultimaAedes = 0, ultimoEventoBotao = 0;
volatile bool interrupcaoBotao = false;
String bufferBT;
bool descartarLinhaBT = false;

float temperatura = 0, umidade = 0, obstrucao = 0;
bool botao = false;
bool rele = false;
int pwm = 0;
bool alarmeTemp = false, alarme = false;
bool atualizarSaidas = true;
bool publicarMudanca = false;

// ISR: apenas sinaliza evento, sem fazer trabalho pesado.
void IRAM_ATTR isrBotao() { interrupcaoBotao = true; }

float lerMediaMilliVolts(uint8_t pino) {
  uint32_t soma = 0;
  for (int i = 0; i < NUM_AMOSTRAS; ++i) soma += analogReadMilliVolts(pino);
  return soma / float(NUM_AMOSTRAS);
}

void lerSensores() {
  temperatura = constrain(lerMediaMilliVolts(PINO_TEMP) / 3300.0f * 150.0f, 0.0f, 150.0f);
  umidade = constrain(lerMediaMilliVolts(PINO_UMIDADE) / 3300.0f * 100.0f, 0.0f, 100.0f);
  // Com LDR ao 3V3 e resistor de 10k ao GND: menos luz = maior obstrucao simulada.
  obstrucao = constrain(100.0f - lerMediaMilliVolts(PINO_LDR) / 3300.0f * 100.0f, 0.0f, 100.0f);

  if (temperatura > TEMP_ALARME_ON) alarmeTemp = true;
  else if (temperatura <= TEMP_ALARME_OFF) alarmeTemp = false;

  bool novoAlarme = alarmeTemp || obstrucao > OBSTRUCAO_ALARME;
  if (novoAlarme != alarme) {
    alarme = novoAlarme;
    atualizarSaidas = true;
    publicarMudanca = true;
  }
}

void atualizarBotao() {
  if (!interrupcaoBotao) return;
  noInterrupts();
  interrupcaoBotao = false;
  interrupts();
  // debounce sem bloquear: agenda uma verificacao depois do intervalo
  ultimoEventoBotao = millis();
}

void confirmarBotao() {
  // Cada borda reinicia a janela. Leitura periodica garante o estado real.
  bool valor = digitalRead(PINO_BOTAO) == LOW;
  if (valor != botao && millis() - ultimoEventoBotao >= DEBOUNCE_MS) {
    botao = valor;
    publicarMudanca = true;
    Serial.println(botao ? "Botao: PRESSIONADO" : "Botao: SOLTO");
  }
}

void aplicarAtuadores() {
  if (!atualizarSaidas) return;
  digitalWrite(PINO_RELE, rele ? HIGH : LOW);
  ledcWrite(PINO_PWM, map(pwm, 0, 100, 0, 255));
  digitalWrite(PINO_ALARME, alarme ? HIGH : LOW);
  atualizarSaidas = false;
}

void publicarTelemetria() {
  if (!mqtt.connected() && !mqttAedes.connected()) return;
  JsonDocument doc;
  doc["temperatura"] = roundf(temperatura * 10) / 10;
  doc["umidade"] = roundf(umidade * 10) / 10;
  doc["obstrucao"] = roundf(obstrucao * 10) / 10;
  doc["botao"] = botao;
  doc["rele"] = rele;
  doc["pwm"] = pwm;
  doc["alarme_local"] = alarme;
  char json[320];
  serializeJson(doc, json, sizeof(json));
  if (mqtt.connected()) {
    bool ok = mqtt.publish(TOPICO_TELEMETRIA, json);
    Serial.println(ok ? "ThingsBoard: publicado" : "ThingsBoard: falha");
  }
  if (mqttAedes.connected()) {
    bool ok = mqttAedes.publish(TOPICO_AEDES, json);
    Serial.println(ok ? "Aedes: publicado" : "Aedes: falha");
  }
  Serial.println(json);
}

void publicarAtributos() {
  JsonDocument doc;
  doc["firmware"] = "SmartDry 2.0 integrado";
  doc["grupo"] = GRUPO;
  doc["local"] = "Bancada SmartDry";
  char json[200];
  serializeJson(doc, json, sizeof(json));
  mqtt.publish(TOPICO_ATRIBUTOS, json);
}

void alterarRele(bool novo) {
  if (novo != rele) {
    rele = novo;
    atualizarSaidas = true;
    publicarMudanca = true;
  }
}
void alterarPwm(int novo) {
  if (novo != pwm) {
    pwm = novo;
    atualizarSaidas = true;
    publicarMudanca = true;
  }
}

void tratarRPC(char* topic, byte* payload, unsigned int length) {
  JsonDocument entrada, resposta;
  DeserializationError err = deserializeJson(entrada, payload, length);
  if (err) {
    resposta["error"] = "JSON invalido";
  } else {
    const char* metodo = entrada["method"] | "";
    JsonVariant params = entrada["params"];
    if (strcmp(metodo, "setRele") == 0) {
      if (!params.is<bool>()) resposta["error"] = "Esperado booleano";
      else {
        alterarRele(params.as<bool>());
        resposta["rele"] = rele;
      }
    } else if (strcmp(metodo, "setPwm") == 0) {
      if (!(params.is<int>() || params.is<double>())) resposta["error"] = "Esperado numero";
      else {
        double valor = params.as<double>();
        if (!isfinite(valor) || valor < 0 || valor > 100) resposta["error"] = "PWM fora da faixa";
        else {
          alterarPwm((int)round(valor));
          resposta["pwm"] = pwm;
        }
      }
    } else if (strcmp(metodo, "getEstado") == 0) {
      resposta["rele"] = rele;
      resposta["pwm"] = pwm;
    } else resposta["error"] = "Metodo desconhecido";
  }
  const String prefixo = "v1/devices/me/rpc/request/";
  String topico = String(topic);
  if (topico.startsWith(prefixo)) {
    String destino = "v1/devices/me/rpc/response/" + topico.substring(prefixo.length());
    char json[192];
    serializeJson(resposta, json, sizeof(json));
    mqtt.publish(destino.c_str(), json);
  }
}

void responderBT(const String& mensagem) {
  Serial.println("BT: " + mensagem);
  SerialBT.println(mensagem);
}

void tratarBluetooth(String comando) {
  comando.trim();
  comando.toUpperCase();
  if (comando == "LIGAR_AQUECIMENTO") {
    alterarRele(true);
    responderBT("OK: Aquecimento ligado");
  } else if (comando == "DESLIGAR_AQUECIMENTO") {
    alterarRele(false);
    responderBT("OK: Aquecimento desligado");
  } else if (comando.startsWith("SET_FAN:")) {
    String val = comando.substring(8);
    val.trim();
    bool valido = val.length() > 0 && val.length() <= 3;
    for (size_t i = 0; i < val.length(); ++i) {
      if (!isDigit(val[i])) valido = false;
    }
    if (!valido || val.toInt() > 100) responderBT("ERRO: PWM deve ser 0 a 100");
    else {
      alterarPwm(val.toInt());
      responderBT("OK: Ventilacao " + String(pwm) + "%");
    }
  } else if (comando == "GET_STATUS") {
    responderBT(String("STATUS | Aquecimento: ") + (rele ? "ON" : "OFF") +
                " | Ventilacao: " + String(pwm) + "% | Alarme: " + (alarme ? "ATIVO" : "NORMAL"));
  } else if (comando == "GET_SENSORES") {
    responderBT("SENSORES | Temp: " + String(temperatura, 1) + " C | Umidade: " +
                String(umidade, 1) + "% | Obstrucao: " + String(obstrucao, 1) +
                "% | Botao: " + (botao ? "PRESSIONADO" : "SOLTO"));
  } else responderBT("ERRO: Comando desconhecido");
}

void lerBluetooth() {
  while (SerialBT.available()) {
    char c = (char)SerialBT.read();
    if (c == '\r' || c == '\n') {
      if (descartarLinhaBT) descartarLinhaBT = false;
      else if (bufferBT.length()) tratarBluetooth(bufferBT);
      bufferBT = "";
    } else if (!descartarLinhaBT) {
      if (bufferBT.length() < 80) bufferBT += c;
      else {
        descartarLinhaBT = true;
        bufferBT = "";
        responderBT("ERRO: Comando muito longo");
      }
    }
  }
}

void conectarWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - ultimaWiFi < PERIODO_RECONEXAO) return;
  ultimaWiFi = millis();
  Serial.println("Tentando Wi-Fi...");
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
}
void conectarMQTT() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (millis() - ultimaMQTT < PERIODO_RECONEXAO) return;
  ultimaMQTT = millis();
  Serial.println("Tentando MQTT...");
  if (mqtt.connect("SmartDryESP32", TOKEN, "")) {
    Serial.println("MQTT conectado!");
    mqtt.subscribe(TOPICO_RPC);
    publicarAtributos();
    publicarTelemetria();
    ultimaTelemetria = millis();
    publicarMudanca = false;
  } else {
    Serial.print("Erro MQTT: ");
    Serial.println(mqtt.state());
  }
}

// Broker local do Node-RED: nao altera a conexao RPC do ThingsBoard.
void conectarAedes() {
  if (WiFi.status() != WL_CONNECTED || mqttAedes.connected()) return;
  if (millis() - ultimaAedes < PERIODO_RECONEXAO) return;
  ultimaAedes = millis();
  if (mqttAedes.connect("SmartDryESP32_Aedes")) {
    Serial.println("Aedes conectado!");
    publicarTelemetria();
  } else {
    Serial.print("Erro Aedes: ");
    Serial.println(mqttAedes.state());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PINO_BOTAO, INPUT_PULLUP);
  pinMode(PINO_RELE, OUTPUT);
  pinMode(PINO_ALARME, OUTPUT);
  digitalWrite(PINO_RELE, LOW);
  digitalWrite(PINO_ALARME, LOW);
  if (!ledcAttach(PINO_PWM, 5000, 8)) Serial.println("ERRO ao configurar PWM");
  ledcWrite(PINO_PWM, 0);
  analogReadResolution(12);
  analogSetPinAttenuation(PINO_TEMP, ADC_11db);
  analogSetPinAttenuation(PINO_UMIDADE, ADC_11db);
  analogSetPinAttenuation(PINO_LDR, ADC_11db);
  attachInterrupt(digitalPinToInterrupt(PINO_BOTAO), isrBotao, CHANGE);
  lerSensores();
  aplicarAtuadores();
  botao = digitalRead(PINO_BOTAO) == LOW;

  mqtt.setServer(MQTT_HOST, MQTT_PORTA);
  mqttAedes.setServer(MQTT_HOST, AEDES_PORTA);
  mqttAedes.setBufferSize(512);
  mqtt.setCallback(tratarRPC);
  mqtt.setBufferSize(512);
  WiFi.mode(WIFI_STA);
  ultimaWiFi = millis() - PERIODO_RECONEXAO;
  ultimaMQTT = millis() - PERIODO_RECONEXAO;
  ultimaAedes = millis() - PERIODO_RECONEXAO;
  if (SerialBT.begin("SmartDry_2.0")) Serial.println("Bluetooth iniciado!");
  else Serial.println("ERRO ao iniciar Bluetooth");
  Serial.println("SMARTDRY 2.0 - INTEGRADO");
}

void loop() {
  unsigned long agora = millis();
  atualizarBotao();
  confirmarBotao();
  if (agora - ultimaLeitura >= PERIODO_LEITURA) {
    ultimaLeitura = agora;
    lerSensores();
  }
  lerBluetooth();
  conectarWiFi();
  conectarMQTT();
  conectarAedes();
  if (mqtt.connected()) mqtt.loop();
  if (mqttAedes.connected()) mqttAedes.loop();
  aplicarAtuadores();
  if ((mqtt.connected() || mqttAedes.connected()) &&
      (publicarMudanca || millis() - ultimaTelemetria >= PERIODO_TELEMETRIA)) {
    ultimaTelemetria = millis();
    publicarMudanca = false;
    publicarTelemetria();
  }
}
