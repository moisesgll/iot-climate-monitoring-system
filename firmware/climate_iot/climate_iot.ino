/*
  PROYECTO: SISTEMA DE CLIMATIZACION IoT
  PLACA: ESP32-S3 DevKitC-1

  SENSORES:
  - DHT22: temperatura y humedad
  - MQ-2: gases inflamables / humo
  - YG1006: deteccion infrarroja de flama

  ACTUADORES:
  - Ventilador DC 5V mediante MOSFET SW-M221
  - Buzzer activo

  COMUNICACION:
  - Monitor Serie USB a 115200 baudios

  Arduino-ESP32 Core 3.x
*/
#include <string.h>
#include <Arduino.h>
#include <DHT.h>
#include <WiFi.h>
#include <PubSubClient.h>

// ==================================================
// 1. PINES
// ==================================================

#define PIN_DHT       4
#define PIN_FLAMA     5
#define PIN_MQ2       6
#define PIN_MOSFET    7
#define PIN_BUZZER    8

#define TIPO_DHT DHT22

DHT dht(PIN_DHT, TIPO_DHT);

// ==================================================
// 2. CONFIGURACION
// ==================================================

// TEMPERATURA
const float TEMP_VENTILADOR_1 = 25.0;
const float TEMP_VENTILADOR_2 = 30.0;

// HUMEDAD
const float HUMEDAD_MAXIMA = 60.0;

// MQ-2
const int MQ2_DELTA_ON  = 300;
const int MQ2_DELTA_OFF = 180;

// Tiempo inicial de espera del MQ-2
const unsigned long MQ2_CALENTAMIENTO = 60000;

// Tiempo para calcular referencia inicial
const unsigned long MQ2_TIEMPO_CALIBRACION = 8000;

// PWM DEL VENTILADOR
const int PWM_FRECUENCIA = 1000;
const int PWM_RESOLUCION = 8;

const int VELOCIDAD_MEDIA = 128; // Aproximadamente 50 %
const int VELOCIDAD_MAXIMA = 255;

// TIEMPOS
const unsigned long INTERVALO_DHT = 2500;
const unsigned long INTERVALO_MQ2 = 400;
const unsigned long INTERVALO_MONITOR = 2000;

const unsigned long PITIDO_MQ2 = 2000;
const unsigned long PITIDO_HUMEDAD = 5000;
const unsigned long DURACION_PITIDO = 250;

// ==================================================
// COMUNICACION WIFI Y MQTT
// ==================================================

const char* WIFI_SSID = "Nombre de tu red";
const char* WIFI_PASSWORD = "Clave de tu red";

// IPv4 DEL PC DONDE ESTA INSTALADO MOSQUITTO
const char* MQTT_SERVER = "IP del servidor MQTT";
const int MQTT_PORT = 1883;

// CREDENCIALES CONFIGURADAS EN MOSQUITTO
const char* MQTT_USER = "Usuario MQTT";
const char* MQTT_PASSWORD = "Clave MQTT";

// TOPICO DE PUBLICACION
const char* TOPIC_TELEMETRIA = "climatizacion/telemetria";

// OBJETOS DE COMUNICACION
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// INTERVALOS
const unsigned long INTERVALO_WIFI = 10000;
const unsigned long INTERVALO_MQTT = 5000;
const unsigned long INTERVALO_PUBLICACION = 2000;

// ==================================================
// 3. VARIABLES
// ==================================================

float temperatura = NAN;
float humedad = NAN;

bool dhtCorrecto = false;

bool flamaDetectada = false;
bool mq2Detectado = false;
bool humedadAlta = false;

int lecturaMQ2 = 0;
int referenciaMQ2 = 0;
int umbralMQ2_ON = 0;
int umbralMQ2_OFF = 0;

float voltajeMQ2 = 0.0;

bool mq2Listo = false;
bool mq2Calibrando = false;

unsigned long inicioSistema;
unsigned long inicioCalibracionMQ2;
unsigned long ultimaMuestraMQ2 = 0;
unsigned long ultimaLecturaMQ2 = 0;
unsigned long ultimaLecturaDHT = 0;
unsigned long ultimoMonitor = 0;

unsigned long sumaMQ2 = 0;
int cantidadMuestrasMQ2 = 0;

// WIFI Y MQTT
unsigned long ultimoIntentoWiFi = 0;
unsigned long ultimoIntentoMQTT = 0;
unsigned long ultimaPublicacionMQTT = 0;

bool buzzerEncendido = false;

// VENTILADOR
bool pwmDisponible = false;

int velocidadVentilador = 0;
bool ventiladorArrancando = false;
unsigned long finArranqueVentilador = 0;

// ==================================================
// 4. FUNCIONES DEL MQ-2
// ==================================================

void actualizarMQ2(unsigned long ahora) {
  // Espera inicial para el calentamiento
  if (!mq2Listo) {
    if (ahora - inicioSistema < MQ2_CALENTAMIENTO) {
      return;
    }

    // Iniciar referencia inicial
    if (!mq2Calibrando) {
      mq2Calibrando = true;
      inicioCalibracionMQ2 = ahora;
      sumaMQ2 = 0;
      cantidadMuestrasMQ2 = 0;
      Serial.println("MQ-2: calculando referencia...");
    }
    // Tomar muestras cada 200 ms
    if (ahora - ultimaMuestraMQ2 >= 200) {
      sumaMQ2 += analogRead(PIN_MQ2);
      cantidadMuestrasMQ2++;
      ultimaMuestraMQ2 = ahora;
    }

    // Finalizar referencia inicial
    if (ahora - inicioCalibracionMQ2 >=
        MQ2_TIEMPO_CALIBRACION) {
      if (cantidadMuestrasMQ2 > 0) {
        referenciaMQ2 =
          sumaMQ2 / cantidadMuestrasMQ2;
        umbralMQ2_ON =
          referenciaMQ2 + MQ2_DELTA_ON;
        umbralMQ2_OFF =
          referenciaMQ2 + MQ2_DELTA_OFF;
        if (umbralMQ2_ON > 4095) {
          umbralMQ2_ON = 4095;
        }
        if (umbralMQ2_OFF > 4095) {
          umbralMQ2_OFF = 4095;
        }
        mq2Listo = true;
        Serial.println("MQ-2: referencia establecida");
        Serial.print("Referencia: ");
        Serial.println(referenciaMQ2);
        Serial.print("Umbral de alerta: ");
        Serial.println(umbralMQ2_ON);
      }
    }
    return;
  }
  // Lectura normal
  if (ahora - ultimaLecturaMQ2 >= INTERVALO_MQ2) {
    const int muestras = 10;
    unsigned long sumaRaw = 0;
    unsigned long sumaMv = 0;
    for (int i = 0; i < muestras; i++) {
      sumaRaw += analogRead(PIN_MQ2);
      sumaMv += analogReadMilliVolts(PIN_MQ2);
      delayMicroseconds(200);
    }
    lecturaMQ2 = sumaRaw / muestras;
    voltajeMQ2 =
      (sumaMv / (float)muestras) * 2.0 / 1000.0;
    // Histéresis para evitar cambios repetidos
    if (!mq2Detectado &&
        lecturaMQ2 >= umbralMQ2_ON) {
      mq2Detectado = true;
      Serial.println("ALERTA: MQ-2 - GAS/HUMO");
    }
    else if (mq2Detectado &&
             lecturaMQ2 <= umbralMQ2_OFF) {
      mq2Detectado = false;
      Serial.println("MQ-2: nivel por debajo del umbral");
    }
    ultimaLecturaMQ2 = ahora;
  }
}

// ==================================================
// 5. FUNCION DHT22
// ==================================================

void actualizarDHT(unsigned long ahora) {
  if (ahora - ultimaLecturaDHT >= INTERVALO_DHT) {
    ultimaLecturaDHT = ahora;
    float nuevaTemperatura = dht.readTemperature();
    float nuevaHumedad = dht.readHumidity();
    if (isnan(nuevaTemperatura) ||
        isnan(nuevaHumedad)) {
      dhtCorrecto = false;
      Serial.println("ERROR: DHT22 sin lectura");
      return;
    }
    temperatura = nuevaTemperatura;
    humedad = nuevaHumedad;
    dhtCorrecto = true;
    humedadAlta = (humedad >= HUMEDAD_MAXIMA);
  }
}

// ==================================================
// 6. SENSOR DE FLAMA
// ==================================================

void actualizarFlama() {
  // El modulo YG1006 activa DO en LOW.
  flamaDetectada = (digitalRead(PIN_FLAMA) == LOW);
}

// ==================================================
// 7. CONTROL DEL VENTILADOR
// ==================================================

void controlarVentilador(unsigned long ahora) {
  int velocidadDeseada = 0;
  if (dhtCorrecto) {
    if (temperatura >= TEMP_VENTILADOR_2) {
      velocidadDeseada = VELOCIDAD_MAXIMA;
    }
    else if (temperatura >= TEMP_VENTILADOR_1) {
      velocidadDeseada = VELOCIDAD_MEDIA;
    }
    else {
      velocidadDeseada = 0;
    }
  }

  // Cambiar velocidad solamente si es necesario
  if (velocidadDeseada != velocidadVentilador) {
    int velocidadAnterior = velocidadVentilador;
    velocidadVentilador = velocidadDeseada;
    if (velocidadDeseada == 0) {
      ledcWrite(PIN_MOSFET, 0);
      ventiladorArrancando = false;
    }
    else if (velocidadAnterior == 0) {
      // Impulso inicial para ayudar al arranque
      ledcWrite(PIN_MOSFET, 255);
      ventiladorArrancando = true;
      finArranqueVentilador = ahora + 600;
    }
    else if (!ventiladorArrancando) {
      ledcWrite(PIN_MOSFET, velocidadDeseada);
    }
  }
  // Finalizar impulso de arranque
  if (ventiladorArrancando &&
      (long)(ahora - finArranqueVentilador) >= 0) {
    ledcWrite(PIN_MOSFET, velocidadVentilador);
    ventiladorArrancando = false;
  }
}

// ==================================================
// 8. CONTROL DEL BUZZER
// ==================================================

void escribirBuzzer(bool encendido) {
  buzzerEncendido = encendido;
  // Se supone un buzzer activo HIGH
  digitalWrite(PIN_BUZZER,
               encendido ? HIGH : LOW);
}

void controlarBuzzer(unsigned long ahora) {
  bool sonar = false;
  // PRIORIDAD 1: FLAMA
  if (flamaDetectada) {
    sonar = true;
  }
  // PRIORIDAD 2: MQ-2
  else if (mq2Listo && mq2Detectado) {
    sonar = ((ahora % PITIDO_MQ2) <
             DURACION_PITIDO);
  }

  // PRIORIDAD 3: HUMEDAD
  else if (humedadAlta) {
    sonar = ((ahora % PITIDO_HUMEDAD) <
             DURACION_PITIDO);
  }
  escribirBuzzer(sonar);
}

// ==================================================
// 9. MONITOR SERIE
// ==================================================

void mostrarEstado(unsigned long ahora) {
  if (ahora - ultimoMonitor < INTERVALO_MONITOR) {
    return;
  }
  ultimoMonitor = ahora;
  Serial.println();
  Serial.println("========== SISTEMA IoT ==========");
  // DHT22
  if (dhtCorrecto) {
    Serial.print("Temperatura: ");
    Serial.print(temperatura, 1);
    Serial.println(" C");

    Serial.print("Humedad: ");
    Serial.print(humedad, 1);
    Serial.println(" %");
  }
  else {
    Serial.println("DHT22: ERROR");
  }

  // MQ-2
  if (mq2Listo) {
    Serial.print("MQ-2 ADC: ");
    Serial.println(lecturaMQ2);
    Serial.print("MQ-2 AO: ");
    Serial.print(voltajeMQ2, 2);
    Serial.println(" V");
    Serial.print("Alerta MQ-2: ");
    Serial.println(mq2Detectado ? "SI" : "NO");
  }

  else if (mq2Calibrando) {
    Serial.println("MQ-2: CALIBRANDO REFERENCIA");
  }

  else {
    Serial.println("MQ-2: CALENTANDO");
  }

  // FLAMA
  Serial.print("Flama: ");
  Serial.println(flamaDetectada ? "DETECTADA" : "NO");

  // VENTILADOR
  Serial.print("Ventilador: ");
  Serial.print((velocidadVentilador * 100) / 255);
  Serial.println(" %");

  // BUZZER / ALERTAS
  Serial.print("Humedad alta: ");
  Serial.println(humedadAlta ? "SI" : "NO");
  if (flamaDetectada) {
    Serial.println("ALARMA: FLAMA");
  }
  else if (mq2Listo && mq2Detectado) {
    Serial.println("ALARMA: MQ-2");
  }
  else if (humedadAlta) {
    Serial.println("ALARMA: HUMEDAD");
  }
  else {
    Serial.println("ESTADO: NORMAL");
  }
  Serial.println("=================================");
}

// ==================================================
// WIFI: CONEXION Y RECONEXION
// ==================================================


void gestionarWiFi(unsigned long ahora) {
  static bool conectadoAnteriormente = false;
  bool conectado = (WiFi.status() == WL_CONNECTED);
  if (conectado) {
    if (!conectadoAnteriormente) {
      conectadoAnteriormente = true;
      Serial.println("WIFI: CONECTADO");
      Serial.print("IP de ESP32: ");
      Serial.println(WiFi.localIP());
    }
    return;
  }
  if (conectadoAnteriormente) {
    Serial.println("WIFI: CONEXION PERDIDA");
    conectadoAnteriormente = false;
  }
  if (ahora - ultimoIntentoWiFi >= INTERVALO_WIFI) {
    ultimoIntentoWiFi = ahora;
    Serial.println("WIFI: intentando reconectar...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

// ==================================================
// MQTT: CONEXION Y RECONEXION
// ==================================================

void gestionarMQTT(unsigned long ahora) {

  if (WiFi.status() != WL_CONNECTED) {
    if (mqttClient.connected()) {
      mqttClient.disconnect();
    }
    return;
  }

  // Mantener la conexion MQTT
  if (mqttClient.connected()) {
    mqttClient.loop();
    return;
  }

  // Intentar reconectar cada cierto tiempo
  if (ahora - ultimoIntentoMQTT >= INTERVALO_MQTT) {

    ultimoIntentoMQTT = ahora;

    String clientId = "ESP32S3-Clima-" + WiFi.macAddress();

    Serial.print("Conectando a Mosquitto... ");

    if (mqttClient.connect(
          clientId.c_str(),
          MQTT_USER,
          MQTT_PASSWORD)) {

      Serial.println("CONECTADO");
    }
    else {
      Serial.print("ERROR MQTT: ");
      Serial.println(mqttClient.state());
    }
  }
}

// ==================================================
// PUBLICACION DE DATOS MQTT
// ==================================================

void publicarTelemetriaMQTT(unsigned long ahora) {
  if (!mqttClient.connected()) {
    return;
  }
  if (ahora - ultimaPublicacionMQTT <
      INTERVALO_PUBLICACION) {
    return;
  }
  ultimaPublicacionMQTT = ahora;

  // Preparar valores numericos
  char tempTxt[16];
  char humTxt[16];
  char mq2AdcTxt[12];
  char mq2VoltTxt[16];

  if (dhtCorrecto) {
    snprintf(tempTxt, sizeof(tempTxt),
             "%.1f", temperatura);
    snprintf(humTxt, sizeof(humTxt),
             "%.1f", humedad);
  }
  else {
    strcpy(tempTxt, "null");
    strcpy(humTxt, "null");
  }

  if (mq2Listo) {
    snprintf(mq2AdcTxt, sizeof(mq2AdcTxt),
             "%d", lecturaMQ2);
    snprintf(mq2VoltTxt, sizeof(mq2VoltTxt),
             "%.2f", voltajeMQ2);
  }
  else {
    strcpy(mq2AdcTxt, "null");
    strcpy(mq2VoltTxt, "null");
  }

  // Construir mensaje JSON
  char payload[320];
  snprintf(
    payload,
    sizeof(payload),
    "{\"temperatura\":%s,"
    "\"humedad\":%s,"
    "\"dht_ok\":%s,"
    "\"mq2_adc\":%s,"
    "\"mq2_voltaje\":%s,"
    "\"mq2_listo\":%s,"
    "\"mq2_alerta\":%s,"
    "\"flama\":%s,"
    "\"humedad_alta\":%s,"
    "\"ventilador_pct\":%d,"
    "\"buzzer\":%s}",
    tempTxt,
    humTxt,
    dhtCorrecto ? "true" : "false",
    mq2AdcTxt,
    mq2VoltTxt,
    mq2Listo ? "true" : "false",
    mq2Detectado ? "true" : "false",
    flamaDetectada ? "true" : "false",
    humedadAlta ? "true" : "false",
    (velocidadVentilador * 100) / 255,
    buzzerEncendido ? "true" : "false"
  );

  // Publicar mensaje
  if (mqttClient.publish(
        TOPIC_TELEMETRIA,
        payload)) {
    Serial.println("MQTT: datos publicados");
  }
  else {
    Serial.println("MQTT: error al publicar");
  }
}

// ==================================================
// 10. SETUP
// ==================================================

void setup() {
  Serial.begin(115200);
  delay(1500);
  // INICIAR WIFI
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  ultimoIntentoWiFi = millis();

  Serial.println("Iniciando conexion WiFi...");

  // CONFIGURAR MQTT
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setBufferSize(512);
  mqttClient.setKeepAlive(30);
  mqttClient.setSocketTimeout(1);
  Serial.println();
  Serial.println("INICIANDO SISTEMA DE CLIMATIZACION");
  // DHT22
  dht.begin();
  // Sensor de flama
  pinMode(PIN_FLAMA, INPUT_PULLUP);
  // Buzzer
  pinMode(PIN_BUZZER, OUTPUT);
  escribirBuzzer(false);
  // ADC del ESP32-S3
  analogReadResolution(12);
  analogSetPinAttenuation(
    PIN_MQ2,
    ADC_11db
  );

  // PWM del ventilador
  pwmDisponible = ledcAttach(
    PIN_MOSFET,
    PWM_FRECUENCIA,
    PWM_RESOLUCION
  );

  if (pwmDisponible) {
    ledcWrite(PIN_MOSFET, 0);
    Serial.println("PWM del ventilador configurado");
  }
  else {
    pinMode(PIN_MOSFET, OUTPUT);
    digitalWrite(PIN_MOSFET, LOW);
    Serial.println("ERROR: No se pudo configurar PWM");
  }
  inicioSistema = millis();
  Serial.println("Sensores inicializados");
  Serial.println("Esperando calentamiento del MQ-2...");
}

// ==================================================
// 11. LOOP PRINCIPAL
// ==================================================

void loop() {
  unsigned long ahora = millis();
  actualizarDHT(ahora);
  actualizarMQ2(ahora);
  actualizarFlama();
  if (pwmDisponible) {
    controlarVentilador(ahora);
  }
  controlarBuzzer(ahora);
  mostrarEstado(ahora);
    // COMUNICACION WIFI Y MQTT
   unsigned long tiempoActual = millis();

  gestionarWiFi(tiempoActual);
  gestionarMQTT(tiempoActual);
  publicarTelemetriaMQTT(tiempoActual);
}
