#include <WiFi.h>
#include <esp_now.h>
#define pir_pin 13
#define photores_pin 21
#define analogic_pin 32

// powers from the csv are in mW 
#define P_DEEP 45.65
#define P_SETUP 252.58

#define P_WIFION_RX 623.37 
#define P_WIFIOFF 253.46

#define P_SENSING 348.83
#define P_TX_195dbm 686.20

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

void setup() {
  // put your setup code here, to run once:
  double t0=0, t1=0, t2=0, t3=0, t4=0, t5=0, t6=0;
  String message;
  
  //SETUP
  t0 = micros(); //starting time of the setup phase (first idle phase)
  Serial.begin(115200);
  Serial.println("Hello, ESP32!");
  pinMode(pir_pin, INPUT);
  pinMode(photores_pin, INPUT );
  pinMode(analogic_pin, INPUT );
  
 //SENSING

  t1 = micros(); //starting of the sensing time
  double t_setup = t1-t0; //time duration of the setup phase (idle phase 1)

  //conversion of the analog read to the lux measure unit.
  int analogValue = analogRead(analogic_pin);
  float voltage = analogValue / 4096. * 5;
  float resistance = 2000 * voltage / (1 - voltage / 5);
  float lux_a = pow(50 * 1e3 * pow(10, 0.7) / resistance, (1 / 0.7));
  if(digitalRead(pir_pin) == HIGH){
    Serial.println("MOTION_DETECTED-LUMINOSITY:" + String(lux_a));
    message = "MOTION_DETECTED-LUMINOSITY:" + String(lux_a);
  }
  else{
    Serial.println("MOTION_NOT_DETECTED-LUMINOSITY:" + String(lux_a));
    message = "MOTION_NOT_DETECTED-LUMINOSITY:" + String(lux_a);
  }

  //WIFI ON
  t2 = micros(); //ending sensing time and starting of the wifi on phase
  double t_sensing = t2-t1; 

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


  //TRANSMITTING

  t3 = micros();
  //the power during the tx phase given by the csv files already counts the wifi being on (but in tx mode).
  //this means that this interval of time does not contribute to the WIFI ON - RX MODE we started at t2.
  //t3 is also the ending of the sensing phase.
 
  double t_wifiON = t3-t2;
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  esp_now_send(broadcastAddress, (uint8_t*) message.c_str(), message.length() + 1);  
  
  //WIFI OFF (IDLE PHASE 2) here i will do most of the computation for the energies.

  t4 = micros(); //stop of the transmitting phase and the wifi is still on but in RX mode.
  double t_transmitting = t4-t3; //time interval of the transmitting phase
  WiFi.mode(WIFI_OFF); //actually turning off the wifi
  t5 = micros(); //start of the wifi off phase  
  t_wifiON = t_wifiON + (t5-t4); //in the end this is the amount of time the wifi stays on in RX mode.
  //energies are in nJ since the power is in mW and the time is in micros
  double E_SETUP = (t_setup) * P_SETUP  ;
  double E_WIFI_RX = (t_wifiON) * (P_WIFION_RX);
  double E_SENSING = (t_sensing) * (P_SENSING);
  double E_TX = (t_transmitting) * (P_TX_195dbm);

  //DEEP SLEEP

  t6 = micros(); //end of wifi off phase (idle)
  double t_wifiOFF = t6-t5; //time interval of the wifi off phase.
  double E_WIFI_OFF = (t_wifiOFF) * (P_WIFIOFF);
  double E_DEEP = X * (P_DEEP)* uS_TO_S_FACTOR; //nJ
  double time_in_microsec = t_setup + t_sensing + t_transmitting + t_wifiOFF + t_wifiON + (X*uS_TO_S_FACTOR); //us
  Serial.println("Deep sleep starting now.");
  esp_sleep_enable_timer_wakeup(X * uS_TO_S_FACTOR);
  Serial.flush();
  esp_deep_sleep_start();
}

void loop() {
}
