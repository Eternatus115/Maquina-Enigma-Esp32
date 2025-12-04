// ============================================================
//  PROYECTO FINAL CIBERSEGURIDAD: MAQUINA ENIGMA EN ESP32
//  Versión: Final con Validaciones "Anti-Manchados"
//  ESP32 #1 → TRANSMISOR (ENVÍA CIFRADO POR WIFI)
// ============================================================

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>

//                     CONFIG WIFI

const char* WIFI_SSID = "Iphone";
const char* WIFI_PASS = "bianca12";

// IP del ESP32 receptor (Enigma #2)
const char* SERVER_IP = "172.20.10.10";
const int SERVER_PORT = 5000;

WiFiClient client;


//                   MAQUINA ENIGMA CODIFICADORA


const String ALFABETO = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

//  BASE DE DATOS DE ROTORES 
const String WIRING_DB[6] = {
  "", 
  "EKMFLGDQVZNTOWYHXUSPAIBRCJ", // Rotor I
  "AJDKSIRUXBLHWTMCQGZNPYFVOE", // Rotor II
  "BDFHJLCPRTXVZNYEIWGAKMUSQO", // Rotor III
  "ESOVPZJAYQUIRHXLNFTGKDCMWB", // Rotor IV
  "VZBRGITYUPSDNHLXAWMJQOFEKC"  // Rotor V
};

const char NOTCH_DB[6] = { ' ', 'Q', 'E', 'V', 'J', 'Z' };

const String REFLECTOR = "YRUHQSLDPXNGOKMIEBFZCWVJAT";

// VARIABLES DE ESTADO
#define MAX_ROTORES 5
int numRotoresActivos = 0;
String rotores_wiring[MAX_ROTORES];
char rotores_notch[MAX_ROTORES];
int rotores_pos[MAX_ROTORES];
int ids_rotores[MAX_ROTORES];

bool configuracionLista = false;
String configRotoresStr = ""; // NUEVO → Guarda la config original (ej: “123”)

//  FUNCIONES MATEMÁTICAS 
int modulo(int a, int b) {
  int r = a % b;
  return r < 0 ? r + b : r;
}
int letraANumero(char l) { return ALFABETO.indexOf(l); }
char numeroALetra(int n) { return ALFABETO[n]; }

//  CONFIGURACIÓN CON VALIDACIÓN 
void configurarMaquina(String entrada) {
  entrada.trim();
  int longitud = entrada.length();

  // Guardar configuración original
  configRotoresStr = entrada;

  // VALIDACIÓN 1: Longitud
  if (longitud < 3 || longitud > 5) {
    Serial.println("ERROR: Debes elegir entre 3 y 5 rotores.");
    return;
  }

  // VALIDACIÓN 2: Solo números pegados
  for (int i = 0; i < longitud; i++) {
    if (!isDigit(entrada.charAt(i))) {
      Serial.println("ERROR: Solo se permiten numeros pegados (Ej: 123).");
      Serial.println("No uses espacios, letras ni simbolos aqui.");
      return;
    }
  }

  numRotoresActivos = longitud;
  Serial.print("Configurando Maquina con ");
  Serial.print(numRotoresActivos);
  Serial.println(" rotores...");
  
  for (int i = 0; i < longitud; i++) {
    int idRotor = entrada.charAt(i) - '0';

    if (idRotor < 1 || idRotor > 5) {
      Serial.println("ERROR: El número de rotor debe ser entre 1 y 5.");
      configuracionLista = false;
      return;
    }

    int indexArray = (longitud - 1) - i;

    rotores_wiring[indexArray] = WIRING_DB[idRotor];
    rotores_notch[indexArray] = NOTCH_DB[idRotor];
    rotores_pos[indexArray] = 0;
    ids_rotores[indexArray] = idRotor;
  }

  Serial.print("Secuencia VISUAL (Izquierda -> Derecha): [ ");
  for (int i = numRotoresActivos - 1; i >= 0; i--) {
    Serial.print("Rotor ");
    Serial.print(ids_rotores[i]);
    if (i > 0) Serial.print(" | ");
  }
  Serial.println(" ]");

  Serial.println("\n--- MAQUINA LISTA PARA CIFRAR ---");
  Serial.println("Escribe tu mensaje:");

  configuracionLista = true;
}

// MECÁNICA DE ROTACIÓN 
void rotarRotores() {
  bool debeGirar[MAX_ROTORES];
  for (int i = 0; i < MAX_ROTORES; i++) debeGirar[i] = false;

  debeGirar[0] = true;

  for (int i = 0; i < numRotoresActivos - 1; i++) {
    char letraActual = numeroALetra(rotores_pos[i]);
    if (letraActual == rotores_notch[i] && debeGirar[i]) {
      debeGirar[i + 1] = true;
    }
  }

  for (int i = 0; i < numRotoresActivos; i++) {
    if (debeGirar[i])
      rotores_pos[i] = modulo(rotores_pos[i] + 1, 26);
  }
}

//  CIRCUITO ELÉCTRICO 
int mapearAdelante(String wiring, int indiceEntrada, int desplazamiento) {
  int pinEntrada = modulo(indiceEntrada + desplazamiento, 26);
  char letraConectada = wiring[pinEntrada];
  int indiceSalida = ALFABETO.indexOf(letraConectada);
  return modulo(indiceSalida - desplazamiento, 26);
}

int mapearAtras(String wiring, int indiceEntrada, int desplazamiento) {
  int pinEntrada = modulo(indiceEntrada + desplazamiento, 26);
  char letraPin = ALFABETO[pinEntrada];
  int pinConectado = wiring.indexOf(letraPin);
  return modulo(pinConectado - desplazamiento, 26);
}

char encriptarLetra(char c) {
  rotarRotores();
  int señal = letraANumero(c);

  // IDA
  for (int i = 0; i < numRotoresActivos; i++) {
    señal = mapearAdelante(rotores_wiring[i], señal, rotores_pos[i]);
  }
  // REFLECTOR
  señal = mapearAdelante(REFLECTOR, señal, 0);
  // VUELTA
  for (int i = numRotoresActivos - 1; i >= 0; i--) {
    señal = mapearAtras(rotores_wiring[i], señal, rotores_pos[i]);
  }
  return numeroALetra(señal);
}


//        FUNCION PARA ENVIAR TEXTO AL ESP32 RECEPTOR

void enviarAlServidor(String texto) {

  if (!client.connect(SERVER_IP, SERVER_PORT)) {
    Serial.println("ERROR: No se pudo conectar con el ESP32 receptor.");
    return;
  }

  client.println(texto);
  delay(50);
  client.stop();

  Serial.println("Enviado al servidor → " + texto);
}


//                          CONFIG

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("Conectando al WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }

  Serial.println("\nWiFi conectado!");
  Serial.print("IP local del ESP32 transmisor: ");
  Serial.println(WiFi.localIP());

  Serial.println("\n========================================");
  Serial.println("   SISTEMA ENIGMA #1 - TRANSMISOR WIFI");
  Serial.println("========================================");
  Serial.println("Ingresa rotores (ej: 123, 54321):");
}


//                          LOOP

void loop() {

  if (Serial.available()) {

    String input = Serial.readStringUntil('\n');
    input.trim();
    if (input.length() == 0) return;

    // CONFIGURAR MAQUINA 
    if (!configuracionLista) {

      configurarMaquina(input);

      // Enviar configuración al ESP2
      enviarAlServidor("CFG:" + configRotoresStr);

    } 
    else {

      //  VALIDAR TEXTO A CIFRAR 
      String mensajeLimpio = "";
      bool errorDetectado = false;

      for (int i = 0; i < input.length(); i++) {

        char c = input.charAt(i);

        if (c == ' ') continue;

        if (c >= 'a' && c <= 'z')
          c -= 32;

        if (c >= 'A' && c <= 'Z')
          mensajeLimpio += c;
        else {
          errorDetectado = true;
          break;
        }
      }

      if (errorDetectado) {
        Serial.println(">>> profe no sea manchado");
      } 
      else {

        //  CIFRAR
        String mensajeCifrado = "";

        for (int i = 0; i < mensajeLimpio.length(); i++) {
          mensajeCifrado += encriptarLetra(mensajeLimpio[i]);
        }

        Serial.print("Entrada: " + mensajeLimpio + " -> ENIGMA: ");
        Serial.println(mensajeCifrado);

        Serial.print("   [Pos Rotores: ");
        for (int i = numRotoresActivos - 1; i >= 0; i--) {
          Serial.print(numeroALetra(rotores_pos[i]));
        }
        Serial.println("]");

        //ENVIAR MENSAJE CIFRADO AL ESP32 #2 
        enviarAlServidor(mensajeCifrado);
      }
    }
  }
}
