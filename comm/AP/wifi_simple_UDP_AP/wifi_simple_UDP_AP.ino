//WiFI関連のライブラリ
#include "WiFiS3.h"
#include "WiFiUdp.h"
#include "ArduinoGraphics.h"
#include "Arduino_LED_Matrix.h"

ArduinoLEDMatrix matrix;
char message[10];

// アクセスポイントの立ち上げ
char SSID[] = "cafe_20";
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

//ロータリーエンコーダのピン
const int R_ENC = 2;
const int L_ENC = 3;

//ロータリーエンコーダのカウント
int R_count = 0;
int L_count = 0;

//モータードライバのピン配置
const int R_Motor_pwm = 6;
const int R_Motor_f = 7;
const int R_Motor_b = 8;
const int L_Motor_pwm = 9;
const int L_Motor_f = 10;
const int L_Motor_b = 11;

//コントローラー信号0~1023
int signal_x = 512;
int signal_y = 512;

//モーター駆動用信号
int R_Msignal = 0;
int L_Msignal = 0;

//方向転換の強さ
const int turn_lv = 40;

enum Motor { R_Motor,
             L_Motor };

void setup() {
  //ロータリーエンコーダの割り込み
  attachInterrupt(digitalPinToInterrupt(R_ENC), R_encord, CHANGE);
  attachInterrupt(digitalPinToInterrupt(L_ENC), L_encord, CHANGE);

  //モータードライバのピン
  pinMode(R_Motor_pwm, OUTPUT);
  pinMode(R_Motor_f, OUTPUT);
  pinMode(R_Motor_b, OUTPUT);
  pinMode(L_Motor_pwm, OUTPUT);
  pinMode(L_Motor_f, OUTPUT);
  pinMode(L_Motor_b, OUTPUT);

  //デバッグ用のシリアル通信・マトリックス表示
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
    signal_x = ((rx_byte[0] & 0xFF) << 8) | (rx_byte[1] & 0xFF);
    // 3バイト目を上位、4バイト目を下位としてY軸値を結合 (0〜1023)
    signal_y = ((rx_byte[2] & 0xFF) << 8) | (rx_byte[3] & 0xFF);
    // シリアルモニタへのデバッグ出力
    Serial.print("Received axis -> X: ");
    Serial.print(signal_x);
    Serial.print(" | Y: ");
    Serial.println(signal_y);
    // LEDマトリクスに機体の進行方向を表示
    if (signal_y > 600) {
      LED_print(0, 1, "FWD", NO_SCROLL); // 前進 (Forward)
    } else if (signal_y < 400) {
      LED_print(0, 1, "REV", NO_SCROLL); // 後退 (Reverse)
    } else if (signal_x > 600) {
      LED_print(0, 1, "RGT", NO_SCROLL); // 右旋回 (Right)
    } else if (signal_x < 400) {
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
  MotorControl(signal_x,signal_y);
}

void R_encord() {
  if (R_Msignal > 0) {
    R_count = R_count + 1;
  }
  if (R_Msignal < 0) {
    R_count = R_count - 1;
  }
}

void L_encord() {
  if (L_Msignal > 0) {
    L_count = L_count + 1;
  }
  if (L_Msignal < 0) {
    L_count = L_count - 1;
  }
}

void MotorControl(int signal_x, int signal_y) {
  int Msignal_x = (int)map(Msignal_x, 0, 1023, -turn_lv, turn_lv);
  int Msignal_y = (int)map(Msignal_y, 0, 1023, -255, 255);
  R_Msignal = -Msignal_x + Msignal_y;
  L_Msignal = Msignal_x + Msignal_y;


  MotorDrive(R_Motor, Msignal_x, Msignal_y);
  MotorDrive(L_Motor, Msignal_x, Msignal_y);
}

//Msignalは-255~255//
void MotorDrive(Motor Motor, int R_Msignal, int L_Msignal) {
  switch (Motor) {
    case R_Motor:
      {
        if (R_Msignal == 0) {
          analogWrite(R_Motor_pwm, 255);
          digitalWrite(R_Motor_f, HIGH);
          digitalWrite(R_Motor_b, HIGH);
        }
        if (R_Msignal > 0) {
          analogWrite(R_Motor_pwm, abs(R_Msignal));
          digitalWrite(R_Motor_f, HIGH);
          digitalWrite(R_Motor_b, LOW);
        }
        if (R_Msignal < 0) {
          analogWrite(R_Motor_pwm, abs(R_Msignal));
          digitalWrite(R_Motor_f, LOW);
          digitalWrite(R_Motor_b, HIGH);
        }
        break;
      }

    case L_Motor:
      {
        if (L_Msignal == 0) {
          analogWrite(L_Motor_pwm, 255);
          digitalWrite(L_Motor_f, HIGH);
          digitalWrite(L_Motor_b, HIGH);
        }
        if (L_Msignal > 0) {
          analogWrite(L_Motor_pwm, abs(L_Msignal));
          digitalWrite(L_Motor_f, HIGH);
          digitalWrite(L_Motor_b, LOW);
        }
        if (L_Msignal < 0) {
          analogWrite(L_Motor_pwm, abs(L_Msignal));
          digitalWrite(L_Motor_f, LOW);
          digitalWrite(L_Motor_b, HIGH);
        }
        break;
      }

    default:
      {
        break;
      }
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

