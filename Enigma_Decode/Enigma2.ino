#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiServer.h>
#include <HTTPClient.h>
#include <Arduino.h>


//                   CONFIGURACION WIFI

const char* WIFI_SSID = "Redmi Note 10S";
const char* WIFI_PASS = "123456789";

WiFiServer server(5000);  



//                   CONFIGURACION TELEGRAM

String TELEGRAM_TOKEN = "8465386192:AAEhSKd3yMeiFa1rzejJRF5yQe_ci4rgIFQ";
String TELEGRAM_CHAT_ID = "1219353164";


// FUNCION PARA ENVIAR MENSAJE A TELEGRAM 
// Regresa true si se envió bien, false si hubo error
bool enviarATelegram(String mensaje) {

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi no está conectado, no puedo enviar a Telegram.");
    return false;
  }

  // Codificar texto para URL
  mensaje.replace(" ", "%20");
  mensaje.replace("\n", "%0A");

  String url = "https://api.telegram.org/bot" + TELEGRAM_TOKEN +
               "/sendMessage?chat_id=" + TELEGRAM_CHAT_ID +
               "&text=" + mensaje;

  HTTPClient http;
  http.begin(url);

  int code = http.GET();

  bool ok = false;

  if (code > 0) {
    Serial.print("Código HTTP: ");
    Serial.println(code);
    ok = true;
  } else {
    Serial.print("Error enviando a Telegram. Código: ");
    Serial.println(code);
    ok = false;
  }

  http.end();
  return ok;
}

//               MAQUINA ENIGMA (DESCIFRADOR)

const String ALFABETO = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

const String WIRING_DB[6] = {
  "",
  "EKMFLGDQVZNTOWYHXUSPAIBRCJ",
  "AJDKSIRUXBLHWTMCQGZNPYFVOE",
  "BDFHJLCPRTXVZNYEIWGAKMUSQO",
  "ESOVPZJAYQUIRHXLNFTGKDCMWB",
  "VZBRGITYUPSDNHLXAWMJQOFEKC"
};

const char NOTCH_DB[6] = { ' ', 'Q', 'E', 'V', 'J', 'Z' };
const String REFLECTOR = "YRUHQSLDPXNGOKMIEBFZCWVJAT";

String configRotoresStr = "";
bool configListo = false;

int numRotoresActivos = 0;
String rotores_wiring[5];
char rotores_notch[5];
int rotores_pos[5];
int ids_rotores[5];


//  FUNCIONES DE LA ENIGMA 
int modulo(int a, int b){ int r = a % b; return (r < 0 ? r + b : r); }
int letraANumero(char l){ return ALFABETO.indexOf(l); }
char numeroALetra(int i){ return ALFABETO[i]; }


// CARGAR CONFIGURACION DE ROTORES 
void configurar(String entrada) {

  entrada.trim();
  configRotoresStr = entrada;
  numRotoresActivos = entrada.length();

  // Mismo orden que la Enigma original
  for(int i=0; i < numRotoresActivos; i++){
    int rotorID = entrada.charAt(i) - '0';
    int pos = (numRotoresActivos - 1) - i;

    rotores_wiring[pos] = WIRING_DB[rotorID];
    rotores_notch[pos]  = NOTCH_DB[rotorID];
    rotores_pos[pos] = 0;
    ids_rotores[pos] = rotorID;
  }

  configListo = true;

  Serial.println("\n=== CONFIGURACION RECIBIDA ===");
  Serial.println("Rotores: " + entrada);
}


//  ROTACION 
void rotar() {

  bool girar[5] = {false};
  girar[0] = true;

  for(int i = 0; i < numRotoresActivos - 1; i++){
    if (numeroALetra(rotores_pos[i]) == rotores_notch[i] && girar[i])
      girar[i + 1] = true;
  }

  for(int i = 0; i < numRotoresActivos; i++){
    if (girar[i])
      rotores_pos[i] = modulo(rotores_pos[i] + 1, 26);
  }
}


//  MAPEO ADELANTE / ATRAS 
int mapF(String w, int pin, int sh){
  int e = modulo(pin + sh, 26);
  char c = w[e];
  int s = ALFABETO.indexOf(c);
  return modulo(s - sh, 26);
}

int mapB(String w, int pin, int sh){
  int e = modulo(pin + sh, 26);
  char c = ALFABETO[e];
  int p = w.indexOf(c);
  return modulo(p - sh, 26);
}


// PROCESAR UNA LETRA (ENIGMA) 
char enigma(char c){

  rotar();
  int señal = letraANumero(c);

  for(int i = 0; i < numRotoresActivos; i++)
    señal = mapF(rotores_wiring[i], señal, rotores_pos[i]);

  señal = mapF(REFLECTOR, señal, 0);

  for(int i = numRotoresActivos - 1; i >= 0; i--)
    señal = mapB(rotores_wiring[i], señal, rotores_pos[i]);

  return numeroALetra(señal);
}




//                      SETUP

void setup() {

  Serial.begin(115200);

  Serial.println("Conectando a WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print(".");
  }

  Serial.println("\nWiFi conectado!");
  Serial.print("Mi IP: ");
  Serial.println(WiFi.localIP());

  server.begin();
  Serial.println("\nServidor listo en puerto 5000.");
}




//                      LOOP

void loop() {

  WiFiClient client = server.available();

  if (client) {
    String msg = client.readStringUntil('\n');
    msg.trim();

   
    //   RECIBIR CONFIGURACIÓN
   
    if (msg.startsWith("CFG:")) {

      String cfg = msg.substring(4);
      configurar(cfg);

      return;
    }


 
    //   RECIBIR MENSAJE CIFRADO

    if (configListo) {

      String descifrado = "";

      Serial.println("\n===== MENSAJE RECIBIDO =====");
    
      Serial.println(msg);

      Serial.println("\nDESCIFRANDO (letra por letra):");

      for (int i = 0; i < msg.length(); i++) {
        char c = msg.charAt(i);

        if (c >= 'A' && c <= 'Z') {
          char d = enigma(c);      
          descifrado += d;         

          Serial.println(d);       
          Serial.flush();
          delay(1000);            
        }
      }

      Serial.println("\nDESCIFRADO (completo):");
      Serial.println(descifrado);


      //     ENVIAR TODO A TELEGRAM

      String mensajeTelegram =
          "CFG: " + configRotoresStr +
          "\nCifrado: " + msg +
          "\nDescifrado: " + descifrado;

      bool ok = enviarATelegram(mensajeTelegram);

      if (ok) {
        Serial.println("\nMensaje enviado a Telegram.");
      } else {
        Serial.println("\nNO se pudo enviar a Telegram.");
      }
    }
  }
}
