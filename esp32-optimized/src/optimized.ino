#include <WiFi.h>
#include <esp_now.h>
#define photores_pin 21
#define analogic_pin 32

#define X 0.6 //is in seconds
#define Y 17601 //is in Joule

#define uS_TO_S_FACTOR 1000000

// MAC receiver
uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

esp_now_peer_info_t peerInfo;

// Sending callback
void OnDataSent(const wifi_tx_info_t *mac_addr, esp_now_send_status_t status) {
  Serial.print("Send Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Ok" : "Error");
}

//Receiving Callback
void OnDataRecv(const esp_now_recv_info_t * mac, const uint8_t *data, int len) {
  Serial.print("Message received: ");
  char receivedString[len];
  memcpy(receivedString, data, len);
  Serial.println(String(receivedString));
}

//Saves the bootcount into the memory so when it goes to sleep, it's value won't be resetted
RTC_DATA_ATTR int bootCount = 0;

void setup(){
  Serial.begin(115200);
  ++bootCount;
  Serial.println("Boot numero: " + String(bootCount));
  esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
  switch(wakeup_reason)
  {
    case ESP_SLEEP_WAKEUP_EXT0 : Serial.println("Wakeup caused by the PIR sensor"); break;
    case ESP_SLEEP_WAKEUP_TIMER : Serial.println("Wakeup caused by timer"); break;
    default : Serial.printf("Wakeup was not caused by deep sleep: %d\n",wakeup_reason); break;
  }
  if (wakeup_reason == ESP_SLEEP_WAKEUP_EXT0) {
    //if the esp32 was waken up by the pir sensor, then it must perform all the routine.
    //SETUP
    pinMode(photores_pin, INPUT );
    pinMode(analogic_pin, INPUT );

  //LIGHT INTENSITY SENSING & CONVERSION IN LUX
    int analogValue = analogRead(analogic_pin);
    float voltage = analogValue / 4096. * 5;
    float resistance = 2000 * voltage / (1 - voltage / 5);
    float lux_a = pow(50 * 1e3 * pow(10, 0.7) / resistance, (1 / 0.7));
    String message = "MOTION_DETECTED-LUMINOSITY:" + String(lux_a);

    //WIFI ON
    WiFi.mode(WIFI_STA);
    esp_now_init();
    //send callback
    esp_now_register_send_cb(OnDataSent);
    //receive callback
    esp_now_register_recv_cb(OnDataRecv);
    // Peer Registration
    memcpy(peerInfo.peer_addr, broadcastAddress, 6);
    peerInfo.channel = 0;  
    peerInfo.encrypt = false;
    esp_now_add_peer(&peerInfo);
    
    //TRANSMISSION
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
    esp_now_send(broadcastAddress, (uint8_t*) message.c_str(), message.length() + 1);  

    //WIFI OFF
    WiFi.mode(WIFI_OFF); //actually turning off the wifi
  }
  //after the "if", or if the esp32 was waken up by any other reasons (timer) it must go to sleep again
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_13, HIGH); //enables wake up from deepsleep when the PIR sensor pin is high.
  esp_sleep_enable_timer_wakeup(X * uS_TO_S_FACTOR); //wakes up after X seconds. it is kept just to compute the energy during the deepsleep phase
  // DEEP SLEEP
  Serial.flush(); 
  esp_deep_sleep_start();
}

void loop(){
}