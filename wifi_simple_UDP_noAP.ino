/*
 Wifi sample UDP-noAP
   2台Arduino通信版（noAP側）
 - AP(cafe_00)へ接続
 - 自分のA0値を2バイト数値データとして送信（先に送信開始してAP側に相手情報を学習させる）
 - AP側から受信したA0値を16進3桁でLED表示
*/

#include "WiFiS3.h"
#include "WiFiUdp.h"
#include "ArduinoGraphics.h"
#include "Arduino_LED_Matrix.h"

ArduinoLEDMatrix matrix;
char message[30];

// 接続先のアクセスポイントの情報
char SSID[] = "cafe_20";
char PASS[] = "123456789";
IPAddress IP_1(192, 48, 56, 1); //AP側ArduinoのIPアドレス
IPAddress IP_3(192, 48, 56, 3); //no AP側ArduinoのIPアドレス
int PORT = 80;
int status = WL_IDLE_STATUS;
WiFiUDP udp;

unsigned long lastSendAt = 0;
const unsigned long SEND_INTERVAL = 100;  // ms

void setup() {
  matrix.begin();
  pinMode(A0, INPUT);
  wifi_setup();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    LED_print(0, 1, "NOC", NO_SCROLL);
    return;
  }

  if (millis() - lastSendAt >= SEND_INTERVAL) {
    int value = analogRead(A0);
    byte tx[2];
    tx[0] = highByte(value);
    tx[1] = lowByte(value);
    udp.beginPacket(IP_1, PORT);
    udp.write(tx, 2);
    udp.endPacket();
    lastSendAt = millis();
  }

  int packetSize = udp.parsePacket();
  if (packetSize > 0) {
    byte rx_byte[2];
    int n = udp.read(rx_byte, 2);
    //1バイト目を上位，2バイト目を下位として2バイト値に結合
    int value = ((rx_byte[0] & 0xFF) << 8) | (rx_byte[1] & 0xFF);
    sprintf(message, "%03X", value & 0x3FF);
    LED_print(0, 1, message, NO_SCROLL);

    while (udp.available() > 0) {
      udp.read();
    }
  }
}

void wifi_setup() {
  if (WiFi.status() == WL_NO_MODULE) {
    while (true) {
      LED_print(0, 1, "NOM", NO_SCROLL);
    }
  }

  WiFi.config(IP_3);
  while (WiFi.status() != WL_CONNECTED) {
    status = WiFi.begin(SSID, PASS);
    LED_print(0, 1, "NOC", NO_SCROLL);
    delay(1000);
  }
  udp.begin(PORT);  // ローカル受信ポート
}

void LED_print(int x, int y, char text[], int scroll) {
  matrix.beginDraw();
  matrix.textScrollSpeed(80);
  matrix.stroke(0xFFFFFFFF);
  matrix.textFont(Font_4x6);
  matrix.beginText(x, y, 0xFFFFFF);
  matrix.println(text);
  matrix.endText(scroll);
  matrix.endDraw();
}

