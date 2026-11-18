/*
 Wifi sample UDP-AP（アクセスポイント）側
 - Processing等から受信した速度情報 axis [x, y] を取得
 - 自分のA0値を送信
 - 受信したaxisに応じた状態をLED表示・シリアル出力
*/

#include "WiFiS3.h"
#include "WiFiUdp.h"
#include "ArduinoGraphics.h"
#include "Arduino_LED_Matrix.h"

ArduinoLEDMatrix matrix;
char message[10];

// 受信した機体速度 [x, y] (0〜1023, 停止=512)
int axis_x = 512;
int axis_y = 512;

// アクセスポイントの立ち上げ
char SSID[] = "cafe_00";
char PASS[] = "123456789";
IPAddress IP_1(192, 48, 56, 1); //AP側のIPアドレス
IPAddress IP_2(192, 48, 56, 2); //Processing側のIPアドレス
IPAddress IP_3(192, 48, 56, 3); //no AP側ArduinoのIPアドレス

int PORT = 80;
int status = WL_IDLE_STATUS;
WiFiUDP udp;

//送受信は100ms置きにする
unsigned long lastSendAt = 0;
const unsigned long SEND_INTERVAL = 100; //単位 msec

void setup() {
  Serial.begin(115200);
  matrix.begin();
  pinMode(A0, INPUT);
  wifi_setup();
}

void loop() {
  // 接続されていないときはNOCと表示
  if (WiFi.status() != WL_AP_CONNECTED) {
    LED_print(0, 1, "NOC", NO_SCROLL);
    return;
  }

  // UDPパケットの受信（4バイト: X上位, X下位, Y上位, Y下位）
  int packetSize = udp.parsePacket();
  if (packetSize >= 4) {
    byte rx_byte[4];
    udp.read(rx_byte, 4);

    // 1バイト目を上位、2バイト目を下位としてX軸値を結合 (0〜1023)
    axis_x = ((rx_byte[0] & 0xFF) << 8) | (rx_byte[1] & 0xFF);
    // 3バイト目を上位、4バイト目を下位としてY軸値を結合 (0〜1023)
    axis_y = ((rx_byte[2] & 0xFF) << 8) | (rx_byte[3] & 0xFF);

    // シリアルモニタへのデバッグ出力
    Serial.print("Received axis -> X: ");
    Serial.print(axis_x);
    Serial.print(" | Y: ");
    Serial.println(axis_y);

    // LEDマトリクスに機体の進行方向を表示
    if (axis_y > 600) {
      LED_print(0, 1, "FWD", NO_SCROLL); // 前進 (Forward)
    } else if (axis_y < 400) {
      LED_print(0, 1, "REV", NO_SCROLL); // 後退 (Reverse)
    } else if (axis_x > 600) {
      LED_print(0, 1, "RGT", NO_SCROLL); // 右旋回 (Right)
    } else if (axis_x < 400) {
      LED_print(0, 1, "LFT", NO_SCROLL); // 左旋回 (Left)
    } else {
      LED_print(0, 1, "STP", NO_SCROLL); // 停止 (Stop)
    }

    // パケット内の残りのデータをクリア
    while (udp.available() > 0) {
      udp.read();
    }
  }

  // A0から読んだ値をProcessing(IP_2)へWiFi送信
  if (millis() - lastSendAt >= SEND_INTERVAL) {
    int value = analogRead(A0);
    byte tx[2];
    tx[0] = highByte(value);
    tx[1] = lowByte(value);
    udp.beginPacket(IP_2, PORT);
    udp.write(tx, 2);
    udp.endPacket();
    lastSendAt = millis();
  }
}

void wifi_setup() {
  if (WiFi.status() == WL_NO_MODULE) {
    while (true) {
      LED_print(0, 1, "NOM", NO_SCROLL);
    }
  }

  WiFi.config(IP_1);
  status = WiFi.beginAP(SSID, PASS);
  if (status != WL_AP_LISTENING) {
    while (true) {
      LED_print(0, 1, "APF", NO_SCROLL);
    }
  }
  udp.begin(PORT);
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

