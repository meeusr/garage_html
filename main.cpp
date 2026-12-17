#include <Arduino.h>
#include <NimBLEDevice.h>

// --- INSTELLINGEN ---
#define DEVICE_NAME   "ESP32-LOCK"
#define PAIRING_PIN   123456        // 6-cijferige pincode
#define MAX_PHONES    5             // Maximaal aantal toegestane telefoons
#define RELAY_PIN     15            // Pas aan naar jouw LED- of relaispin op de ESP32-C6

// Nordic UART Service (NUS) UUID's (identiek aan de webpagina)
#define SERVICE_UUID  "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define RX_UUID       "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define TX_UUID       "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

NimBLEServer* pServer = nullptr;

// --- SERVER & SECURITY CALLBACKS ---
class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
    Serial.printf("Verbinding gestart met: %s\n", connInfo.getAddress().toString().c_str());
    // Start direct de versleuteling / pairing-check bij verbinden
    NimBLEDevice::startSecurity(connInfo.getConnHandle());
  }

  void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
    Serial.println("Verbinding verbroken. Opnieuw adverteren...");
    NimBLEDevice::startAdvertising();
  }

  uint32_t onPassKeyDisplay() override {
    Serial.printf("Voer op je GSM de pincode in: %06d\n", PAIRING_PIN);
    return PAIRING_PIN;
  }

  void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
    if (!connInfo.isEncrypted() || !connInfo.isBonded()) {
      Serial.println("Authenticatie mislukt -> verbinding verbroken!");
      pServer->disconnect(connInfo.getConnHandle());
      return;
    }

    int aantalBonds = NimBLEDevice::getNumBonds();
    Serial.printf("Beveiligd verbonden! Aantal opgeslagen telefoons: %d/%d\n", aantalBonds, MAX_PHONES);

    // Extra beveiliging: als er door een race-condition toch > 5 bonds zijn, direct wissen en verbreken
    if (aantalBonds > MAX_PHONES) {
      Serial.println("LIMIET BEREIKT: 6e telefoon geweigerd!");
      NimBLEDevice::deleteBond(connInfo.getAddress());
      pServer->disconnect(connInfo.getConnHandle());
    }
  }
};

// --- COMMANDO'S ONTVANGEN ---
class RxCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
    // Extra controle: alleen versleutelde & gekoppelde toestellen mogen schrijven
    if (!connInfo.isEncrypted() || !connInfo.isBonded()) {
      Serial.println("Onbeveiligde schrijfpoging geweigerd!");
      pServer->disconnect(connInfo.getConnHandle());
      return;
    }

    std::string rxValue = pCharacteristic->getValue();
    if (rxValue.length() > 0) {
      String cmd = String(rxValue.c_str());
      cmd.trim();
      Serial.println("Beveiligd commando ontvangen: " + cmd);

      if (cmd == "AAN") {
        digitalWrite(RELAY_PIN, HIGH);
      } else if (cmd == "UIT") {
        digitalWrite(RELAY_PIN, LOW);
      }
    }
  }
};

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  // Initialiseer NimBLE
  NimBLEDevice::init(DEVICE_NAME);

  // Beveiliging: Bonding aan, MITM (pincode) aan, Secure Connections aan, Display-only PIN
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  NimBLEDevice::setSecurityPasskey(PAIRING_PIN);

  // Server aanmaken
  pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  // UART Service aanmaken
  NimBLEService* pService = pServer->createService(SERVICE_UUID);

  // RX Characteristic: vereist versleuteling + authenticatie (PIN) om te mogen schrijven!
  NimBLECharacteristic* pRxCharacteristic = pService->createCharacteristic(
    RX_UUID,
    NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN
  );
  pRxCharacteristic->setCallbacks(new RxCallbacks());

  // TX Characteristic
  pService->createCharacteristic(
    TX_UUID,
    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
  );

  pService->start();

  // Adverteren starten
  NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setName(DEVICE_NAME);
  pAdvertising->start();

  Serial.printf("ESP32-C6 klaar! Gekoppelde telefoons in geheugen: %d/%d\n",
                NimBLEDevice::getNumBonds(), MAX_PHONES);

  Serial.printf("ESP32-C6 klaar\n");
}

int loopcount = 0;
void loop() {
  loopcount++;
  Serial.printf("ESP32-C6 klaar! Gekoppelde telefoons in geheugen: %d/%d count=%d\n",
                NimBLEDevice::getNumBonds(), MAX_PHONES, loopcount);

  delay(1000);
}
