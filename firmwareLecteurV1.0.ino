/******************************************************************
 *                   Mini-Projet Controle Acces			              *
 *                                                                *
 * MaterielS: 	- Raspberry Pi Pico W, 				                    *
 *		          - lecteur NFC Seed studio V1.1                    *
 *              - Ecran LCD 16X2 Seed studio V2.0                 *     
 *                                                                *               
 *  BTS1 CIEL 2025-2026  		 	                           A.K/C.T  *	
 ******************************************************************/

#include <WiFi.h>
#include <HTTPClient.h>
#include <PN532_I2C.h>
#include <PN532.h>
#include <Wire.h>
#include <ArduinoJson.h>
#include "rgb_lcd.h"
#include "config-wifi.h"

// -- configuration des pins dédiées aux bus I2c --
#define SDA_NFC 4  // NFC sur I2C0 (GP4 - GP5)
#define SCL_NFC 5
#define SDA_LCD 6  // lcd sur I2C1 (GP6 - GP7)
#define SCL_LCD 7


PN532_I2C pn532i2c(Wire);
PN532 nfc(pn532i2c);
rgb_lcd lcd;

int zone = 1;  //Zone ou est installé le lecteur de badge

// --- PARAMÈTRES SERVEUR ---
String serverIP = "192.168.9.13";  // <<< Modifier avec l'IP du serveur
int serverPort = 5000;
String serverRoute = "/demande_autorisation";


/******************Initialisation des bus I2c*****************************************/

void InitI2c() {
  Wire.setSDA(SDA_NFC);  // Initialisation des  bus  I2c
  Wire.setSCL(SCL_NFC);
  Wire.begin();
  Wire1.setSDA(SDA_LCD);
  Wire1.setSCL(SCL_LCD);
  Wire1.begin();
  Serial.println("Bus I2c initialisés");
}

/******************Initialisation Lecteur RFID**************************/
void InitLecteurNfc() {
  Serial.println("Initialisation du lecteur NFC");
  uint32_t versiondata = 0;
  while (!versiondata) {
    Serial.print(".");
    nfc.begin();
    delay(1000);
    versiondata = nfc.getFirmwareVersion();
  }
  Serial.println("");
  Serial.println("Lecteur Nfc ok");
  nfc.SAMConfig();  // configure le lecteur pour lire les tags RFID
}

/*******************Initialisation Ecran LCD******************************/

void InitLcd(){
  Serial.println("Initialisation LCD");
  lcd.begin(16, 2, LCD_5x8DOTS, Wire1);
  lcd.setRGB(100, 100, 100);  // Luminosité faible
  delay(1000);
}

/*****************Fonction permettant de se connecter au WiFi*************/
void ConnecterWifi() {
  Serial.println("Connexion au WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  // Affichage de l'adresse IP
  Serial.println("\nConnecté !");
  Serial.print("Adresse IP : ");
  Serial.println(WiFi.localIP());
}

/****************************************************************************************/
String lectureBadge() {
  uint8_t uid[] = { 0, 0, 0, 0 };
  uint8_t success = 0;
  uint8_t uidLength;
  String chaineuid = "";
  Serial.println("Approchez votre Tag...");
  while (!success) {
    success = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength);  // Lecture du tag
  }
  Serial.println("Tag ISO1443A trouvé");
  Serial.println("Le Tag est en mémoire dans uid[]");

  for (byte i = 0; i < 4; i++) {
    if (uid[i] < 0x10) {
      chaineuid += "0";
    }
    chaineuid += String(uid[i], HEX);
  }
  chaineuid.toUpperCase();
  Serial.println(chaineuid);

  return chaineuid;
}

/*****************Fonction permettant l'envoie des données au serveur*****************/
String interrogationServeur(String bodyPost) {
  HTTPClient http;
  String reponse = "";
  String url = "http://" + serverIP + ":" + serverPort + serverRoute;  // Construction de l'URL complète
  Serial.println("URL: " + url);
  Serial.println("corps de la requête POST: " + bodyPost);
  http.begin(url);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  int code = http.POST(bodyPost);
  if (code > 0) {
    delay(1000);
    // Serial.print("Serveur réponse : ");
    reponse = http.getString();
    //Serial.println(reponse);
  } else {
    //Serial.print("Erreur POST : ");
    //Serial.println(code);
    reponse = "Erreur " + code;
  }
  http.end();
  return reponse;
}

/**********************Fonction permettant de "parser" la reponse Json ******************/
int traitementReponse(String reponse) {

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, reponse);

  if (error) {
    Serial.print("Erreur JSON: ");
    Serial.println(error.c_str());
    return -1;
  }
  int autorisation = doc["autorisation"];
  String nom = doc["nom"];
  String zone = doc["zone"];

  Serial.println(autorisation);
  Serial.println(nom);
  Serial.println(zone);

  return autorisation;
}

void affichageLCD(String ligneA, String ligneB)
{
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print(ligneA);
  // Positionnement du curseur sur la ligne n°1
  lcd.setCursor(0,1);
  lcd.print(ligneB );
}

/***************************************************************************************/
void setup() {
  Serial.begin(115200);
  delay(2000);
  pinMode(LED_BUILTIN, OUTPUT);
  InitI2c();
  InitLcd();
  affichageLCD("  Init Systeme", "");
  InitLecteurNfc();
  ConnecterWifi();
}

void loop() {

  if (WiFi.status() == WL_CONNECTED) {
    digitalWrite(LED_BUILTIN, HIGH);
    affichageLCD("Presentez Badge", "       )))");
    String uid = lectureBadge();
     affichageLCD("    Traiement   ","Patientez SVP...");
    String bodyPost = "zone=" + String(zone) + "&uid=" + uid;
    String reponse = interrogationServeur(bodyPost);
    Serial.println(reponse);
    int autorisation = traitementReponse(reponse);
    Serial.println("Autorisation: " + String(autorisation));
    if (autorisation == 1) {
    Serial.println("Autorisé - Bienvenue");
    affichageLCD("     Zone "+String(zone), "    Autorisee");
    }
    else if (autorisation == 0) {
      Serial.println("Acces Non Autorise");
      affichageLCD("     Zone "+String(zone), "  NON Autorisee");
      }
    else {
      Serial.println("Erreur Autorisation");
      affichageLCD("BADGE INCONNU ou", " Erreur Serveur ");
    }
  } 
  else {
    digitalWrite(LED_BUILTIN, LOW);
    Serial.println("WiFi déconnecté !");
  }
  delay(3000);  // envoi toutes les 3 secondes
}