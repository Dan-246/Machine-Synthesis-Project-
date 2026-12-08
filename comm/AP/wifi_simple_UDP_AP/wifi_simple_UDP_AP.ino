//WiFI関連のライブラリ
#include "WiFiS3.h"
#include "WiFiUdp.h"
#include "ArduinoGraphics.h"
#include "Arduino_LED_Matrix.h"
#include "SR04.h"

//サーボライブラリ
#include <Servo.h>
Servo arm; // 根本
Servo catcher; // 先端

//LEDマトリクス
ArduinoLEDMatrix matrix;
char message[10];

// アクセスポイントの立ち上げ
char SSID[] = "cafe_20";
char PASS[] = "123456789";
IPAddress IP_1(192, 48, 56, 1);  //AP側のIPアドレス
IPAddress IP_2(192, 48, 56, 2);  //Processing側のIPアドレス
IPAddress IP_3(192, 48, 56, 3);  //no AP側ArduinoのIPアドレス
int PORT = 80;
int status = WL_IDLE_STATUS;
WiFiUDP udp;

//送受信は100ms置きにする
unsigned long lastSendAt = 0;
const unsigned long SEND_INTERVAL = 100;  //単位 msec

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
int arm_angle = 0;
bool catch_command = false;
bool autonomous_command = false;

//モーター駆動用信号
int R_Msignal = 0;
int L_Msignal = 0;

//方向転換の強さ
const int turn_lv = 150;

enum Motor { R_Motor,
             L_Motor };

//サーミスタ用ピン
const int thermo = A0;

//サーミスタ用リスト
int thermo_list[5];
const int SIZE = 5; // 要素数
int buffer[SIZE]; // 値を格納する配列
int writeIndex = 0; // 次に書き込む位置
int dataCount = 0;  // 現在入っているデータの数（最大5)
float thermoAverage = 0.0;
int tableTemp = 0; // テーブル温度（0:cool,1:hot）

int PC_PORT = 6001;
bool isCheckingThermo = false; // Jキーが押されているかのフラグ

// 超音波センサ
#define TRIG 5
#define ECHO 4
SR04 sr04 = SR04(ECHO,TRIG);
long distance;

// auto control
int auto_R_count = 0;  //割り込み処理に追加しておく
int auto_L_count = 0;

int auto_control_num = 0;

const int kP = 20;  //比例ゲイン
const int auto_motor_min = 30;
const int auto_motor_max = 255;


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

  //サーボの設定
  arm.attach(12);
  catcher.attach(13);
  arm.write(90);
  catcher.write(90);
}

void loop() {
  // 接続されていないときはNOCと表示
  if (WiFi.status() != WL_AP_CONNECTED) {
    LED_print(0, 1, "NOC", NO_SCROLL);
    return;
  }
  // UDPパケットの受信（5バイト: X上位, X下位, Y上位, Y下位, Jキー状態）
  int packetSize = udp.parsePacket();
  if (packetSize >= 8) {
    byte rx_byte[8];
    int bytesRead = udp.read(rx_byte, sizeof(rx_byte));
    // 1バイト目を上位、2バイト目を下位としてX軸値を結合 (0〜1023)
    signal_x = ((rx_byte[0] & 0xFF) << 8) | (rx_byte[1] & 0xFF);
    // 3バイト目を上位、4バイト目を下位としてY軸値を結合 (0〜1023)
    signal_y = ((rx_byte[2] & 0xFF) << 8) | (rx_byte[3] & 0xFF);
    // 5バイト目からJキーの状態を取得
    if (bytesRead == sizeof(rx_byte)) {
      // 5-8バイト目: 温度確認、アーム角度、キャッチ、オート走行
      isCheckingThermo = (rx_byte[4] != 0);
      arm_angle = constrain((int)rx_byte[5], 0, 180);
      catch_command = (rx_byte[6] != 0);
      autonomous_command = (rx_byte[7] != 0);
      Serial.println(arm_angle);
      arm.write(arm_angle);
      catcher.write(catch_command ? 180 : 90);
      if(rx_byte[6] == 0){
        catcher.write(0);
      } else if(rx_byte[6] == 1){
        catcher.write(45);
      }
    }
    // シリアルモニタへのデバッグ出力
    // Serial.print("Received axis -> X: ");
    // Serial.print(signal_x);
    // Serial.print(" | Y: ");
    // Serial.println(signal_y);

    // パケット内の残りのデータをクリア
    while (udp.available() > 0) {
      udp.read();
    }
  }
  // A0から読んだ値をProcessing(IP_2)へWiFi送信
  if (millis() - lastSendAt >= SEND_INTERVAL) {
    if (isCheckingThermo) {
      // Jキーが押されている間だけ温度チェックを実行し、LEDに表示
      thermoCheck();
      
      // 判定結果(tableTemp: 1=HOT, 0=COOL)をProcessing(IP_2, ポート6001)へ送信
      byte tx[1];
      tx[0] = (byte)tableTemp;
      udp.beginPacket(IP_2, PC_PORT);
      udp.write(tx, 1);
      udp.endPacket();
    } else {
      // Jキーが押されていない時は通常の進行方向をLEDに表示
      if (signal_y > 600) {
        LED_print(0, 1, "FWD", NO_SCROLL);
      } else if (signal_y < 400) {
        LED_print(0, 1, "REV", NO_SCROLL);
      } else if (signal_x > 600) {
        LED_print(0, 1, "RGT", NO_SCROLL);
      } else if (signal_x < 400) {
        LED_print(0, 1, "LFT", NO_SCROLL);
      } else {
        LED_print(0, 1, "STP", NO_SCROLL);
      }
    }
    lastSendAt = millis();
  }
  if (autonomous_command) {
    auto_control(auto_control_num);
  } else {
    MotorControl(signal_x, signal_y);
  }
  // Serial.print("R_count:");
  // Serial.println(R_count);
  // Serial.print("L_count");
  // Serial.println(L_count);
  // Serial.println(ultrasonicDistance());
}

void R_encord() {
  if (R_Msignal > 0) {
    auto_R_count = auto_R_count + 1;
    R_count = R_count + 1;
  }
  if (R_Msignal < 0) {
    auto_R_count = auto_R_count - 1;
    R_count = R_count - 1;
  }
}

void L_encord() {
  if (L_Msignal > 0) {
    auto_L_count = auto_L_count + 1;
    L_count = L_count + 1;
  }
  if (L_Msignal < 0) {
    auto_L_count = auto_L_count - 1;
    L_count = L_count - 1;
  }
}

void MotorControl(int signal_x, int signal_y) {
  int Msignal_x = (int)map(signal_x, 0, 1023, -turn_lv, turn_lv);
  int Msignal_y = (int)map(signal_y, 0, 1023, -255, 255);

  R_Msignal = -Msignal_x + Msignal_y;
  L_Msignal = Msignal_x + Msignal_y;

  // 出力が255を超える場合に正規化
  int maxVal = max(abs(R_Msignal), abs(L_Msignal));

  if (maxVal > 255) {
    R_Msignal = R_Msignal * 255 / maxVal;
    L_Msignal = L_Msignal * 255 / maxVal;
  }

  MotorDrive(R_Msignal, L_Msignal);
}

//Msignalは-255~255//
void MotorDrive(int R_Msignal, int L_Msignal) {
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
  }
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


// サーミスタ　リングバッファ
// 値を追加する関数（満杯なら一番古い値を上書き）
void addValue(int newValue) {
  buffer[writeIndex] = newValue; // 書き込み位置を1つ進め、5になったら0に戻る（剰余演算）
  writeIndex = (writeIndex + 1) % SIZE; // まだ5個埋まっていない場合のみカウントを増やす
  if (dataCount < SIZE) {
    dataCount++;
  }
}

// デバッグ用print関数
void printFIFO() {
  Serial.print("現在のリスト（古い順）: ");
  int oldestIndex = (dataCount < SIZE) ? 0 : writeIndex; // 一番古いデータの位置を計算
  for (int i = 0; i < dataCount; i++) {
    int index = (oldestIndex + i) % SIZE;
    Serial.print(buffer[index]);
    Serial.print(" ");
  }
  Serial.println();
}

float getAverage(){
  if(dataCount == 0) return 0.0; // 0除算防止
  long sum = 0;  // 合計値が大きくなってもオーバーフローしないようlong型にする
  for (int i = 0; i < dataCount; i++) {
    sum += buffer[i];
  }
  return (float)sum / dataCount; // 小数点以下まで正確に計算するためfloatにキャストして割る
}

// サーミスタ用温度チェック関数
void thermoCheck(){
  addValue(analogRead(thermo));
  printFIFO();
  thermoAverage = getAverage();
  Serial.println(thermoAverage);
  if(thermoAverage <= 850){
    LED_print(0, 1, "HOT", NO_SCROLL);
    tableTemp = 1;
    Serial.println("======HOT======");
  } else{
    LED_print(0,1," 0 ",NO_SCROLL);
    tableTemp = 0;
  }
}

// 超音波センサで距離取得
long ultrasonicDistance(){
  distance = sr04.Distance();
  return distance;
}

void auto_control(int auto_control_num) {
  switch (auto_control_num) {
    case 0:{
      auto_straight(100);
      break;
    }
    case 1:{
      auto_straight(-100);
      break;
    }
    default:{
  
    }
  }
}

void auto_count_reset() {
  auto_R_count = 0;
  auto_L_count = 0;
}

void auto_straight(int pulse_num) {
  //前進
  if (pulse_num > 0) {
    //目標値前
    if (pulse_num > auto_R_count && pulse_num > auto_L_count) {
      R_Msignal = constrain(kP * (pulse_num - auto_R_count), auto_motor_min, auto_motor_max);
      L_Msignal = constrain(kP * (pulse_num - auto_L_count), auto_motor_min, auto_motor_max);
      MotorDrive(R_Msignal, L_Msignal);
    }
    //目標付近
    {
      if (pulse_num <= auto_R_count && pulse_num > auto_L_count) {
        L_Msignal = constrain(kP * (pulse_num - auto_L_count), auto_motor_min, auto_motor_max);
        MotorDrive(0, L_Msignal);
      }
      if (pulse_num > auto_R_count && pulse_num <= auto_L_count) {
        R_Msignal = constrain(kP * (pulse_num - auto_R_count), auto_motor_min, auto_motor_max);
        MotorDrive(L_Msignal, 0);
      }
    }
    //目標値
    if (pulse_num <= auto_R_count && pulse_num <= auto_L_count) {
      R_Msignal = 0;
      L_Msignal = 0;
      MotorDrive(0, 0);
      auto_count_reset();
      auto_control_num = auto_control_num + 1;
    }
  }
  //後進
  if (pulse_num < 0) {
    //目標値前
    if (pulse_num < auto_R_count && pulse_num < auto_L_count) {
      R_Msignal = constrain(kP * (pulse_num - auto_R_count), -auto_motor_min, -auto_motor_max);
      L_Msignal = constrain(kP * (pulse_num - auto_L_count), -auto_motor_min, -auto_motor_max);
      MotorDrive(R_Msignal, L_Msignal);
    }
    //目標付近
    {
      if (pulse_num >= auto_R_count && pulse_num < auto_L_count) {
        L_Msignal = constrain(kP * (pulse_num - auto_L_count), -auto_motor_min, -auto_motor_max);
        MotorDrive(0, L_Msignal);
      }
      if (pulse_num < auto_R_count && pulse_num >= auto_L_count) {
        R_Msignal = constrain(kP * (pulse_num - auto_R_count), -auto_motor_min, -auto_motor_max);
        MotorDrive(L_Msignal, 0);
      }
    }
    //目標値
    if (pulse_num >= auto_R_count && pulse_num >= auto_L_count) {
      R_Msignal = 0;
      L_Msignal = 0;
      MotorDrive(0, 0);
      auto_count_reset();
      auto_control_num = auto_control_num + 1;
    }
  }
}


