#include "ArduinoGraphics.h"
#include "Arduino_LED_Matrix.h"
#include "SR04.h"
#include <Servo.h>
#include "WiFiS3.h"
#include "WiFiUdp.h"

//region グローバル変数

  // LEDマトリクス
  ArduinoLEDMatrix matrix;
  char message[10];

  // 超音波センサ
  const int TRIG = 5;
  const int ECHO = 4;
  SR04 sr04 = SR04(ECHO, TRIG);
  long distance;

  // サーミスタ・リングバッファ
  const int thermo = A0;
  const int SIZE = 3;
  int buffer[SIZE];
  int writeIndex = 0;
  int dataCount = 0;
  float thermoAverage = 0.0;
  int tableTemp = 0;
  int displayedTemp = -1;

  // サーボモータ
  Servo arm;
  Servo catcher;

  // ロータリーエンコーダ
  const int R_ENC = 2;
  const int L_ENC = 3;
  volatile unsigned long R_count = 0;
  volatile unsigned long L_count = 0;
  volatile unsigned long R_lastTime = 0;
  volatile unsigned long L_lastTime = 0;
  const unsigned long DEBOUNCE_TIME = 70000; // 1ms

  // モータードライバ
  const int R_Motor_pwm = 6;
  const int R_Motor_f = 7;
  const int R_Motor_b = 8;
  const int L_Motor_pwm = 9;
  const int L_Motor_f = 10;
  const int L_Motor_b = 11;
  int R_Msignal = 0;
  int L_Msignal = 0;

  // 手動制御
  const int turn_lv = 150;

  // 自律制御
  int auto_R_count = 0;
  int auto_L_count = 0;
  int auto_control_num = 0;
  const int kP = 20;
  const int auto_motor_min = 30;
  const int auto_motor_max = 150;
  const int auto_thermo_time = 50000;    // 温度チェックの待機時間
  int auto_tableTemp = 0;    // 自動制御の際の温度判定結果

  // Wi-Fi・UDP通信
  char SSID[] = "cafe_20";
  char PASS[] = "123456789";
  IPAddress IP_1(192, 48, 56, 1);
  IPAddress IP_2(192, 48, 56, 2);
  IPAddress IP_3(192, 48, 56, 3);
  int PORT = 80;
  int status = WL_IDLE_STATUS;
  WiFiUDP udp;

  unsigned long lastSendAt = 0;
  const unsigned long SEND_INTERVAL = 100;
  unsigned long lastThermoAt = 0;
  const unsigned long THERMO_INTERVAL = 20;

  int signal_x = 512;
  int signal_y = 512;
  int arm_angle = 0;
  bool catch_command = false;
  bool autonomous_command = false;
  int PC_PORT = 6001;
  bool isCheckingThermo = false;

//endregion

//region 関数型宣言

  //LEDマトリクス
  void LED_print(int x, int y, const char text[], int scroll);

  //数学的処理
  void addValue(int newValue);
  float getAverage();

  // 超音波センサ
  long ultrasonicDistance();

  //サーミスタ
  void thermoCheck();

  //サーボ
  void Servo_setup();

  //ロータリーエンコーダ
  void encorder_setup();
  void R_encord();
  void L_encord();

  //モータードライバ
  void Moter_driver_setup();
  void MotorDrive(int R_Msignal, int L_Msignal);

  //手動制御
  void Manual_Control_loop(int signal_x, int signal_y);

  //自律制御
  void auto_control_loop();
  void auto_count_reset();
  void auto_straight(int pulse_num);
  int auto_thermocheck();

  //通信・コントローラ
  void wifi_setup();
  void communication_and_LED_loop();
  void printFIFO();

//endregion

//region LEDマトリクス

  //LEDマトリクス
  void LED_print(int x, int y, const char text[], int scroll){
    matrix.beginDraw();
    matrix.textScrollSpeed(80);
    matrix.stroke(0xFFFFFFFF);
    matrix.textFont(Font_4x6);
    matrix.beginText(x, y, 0xFFFFFF);
    matrix.println(text);
    matrix.endText(scroll);
    matrix.endDraw();
  }

//endregion

//region 数学的処理

  //リングバッファ
  // 値を追加する関数（満杯なら一番古い値を上書き）
  void addValue(int newValue) {
    buffer[writeIndex] = newValue;         // 書き込み位置を1つ進め、5になったら0に戻る（剰余演算）
    writeIndex = (writeIndex + 1) % SIZE;  // まだ5個埋まっていない場合のみカウントを増やす
    if (dataCount < SIZE) {
      dataCount++;
    }
  }

  float getAverage() {
    if (dataCount == 0) return 0.0;  // 0除算防止
    long sum = 0;                    // 合計値が大きくなってもオーバーフローしないようlong型にする
    for (int i = 0; i < dataCount; i++) {
      sum += buffer[i];
    }
    return (float)sum / dataCount;  // 小数点以下まで正確に計算するためfloatにキャストして割る
  }

//endregion

//region 超音波センサ

  // 超音波センサで距離取得
  long ultrasonicDistance() {
    distance = sr04.Distance();
    return distance;
  }

//endregion

//region サーミスタ

  // サーミスタ用温度チェック関数
  void thermoCheck() {
    addValue(analogRead(thermo));
    thermoAverage = getAverage();
    if (thermoAverage <= 850) {
      tableTemp = 1;
    } else {
      tableTemp = 0;
    }
    if (tableTemp != displayedTemp) {
      LED_print(0, 1, tableTemp ? "HOT" : " 0 ", NO_SCROLL);
      displayedTemp = tableTemp;
    }
  }

//endregion

//region サーボモータ

  //サーボの設定
  void Servo_setup() {
    arm.attach(12);
    catcher.attach(13);
    arm.write(0);
    catcher.write(0);
  }

//endregion

//region ロータリーエンコーダ

  //割り込み処理の定義
  void encorder_setup() {
    attachInterrupt(digitalPinToInterrupt(R_ENC), R_encord, CHANGE);
    attachInterrupt(digitalPinToInterrupt(L_ENC), L_encord, CHANGE);
  }

  void R_encord() {
  unsigned long now = micros();

    if (now - R_lastTime >= DEBOUNCE_TIME) {
      if (R_Msignal > 0) {
        auto_R_count = auto_R_count + 1;
        R_count = R_count + 1;
      }
      if (R_Msignal < 0) {
        auto_R_count = auto_R_count - 1;
        R_count = R_count - 1;
      }

      R_lastTime = now;
    }
  }

  void L_encord() {
    unsigned long now = micros();

    if (now - L_lastTime >= DEBOUNCE_TIME) {
      if (L_Msignal > 0) {
        auto_L_count = auto_L_count + 1;
        L_count = L_count + 1;
      }
      if (L_Msignal < 0) {
        auto_L_count = auto_L_count - 1;
        L_count = L_count - 1;
      }

      L_lastTime = now;
    }
  }



//endregion

//region モータードライバ

  //ピンモードのセット
  void Moter_driver_setup() {
    pinMode(R_Motor_pwm, OUTPUT);
    pinMode(R_Motor_f, OUTPUT);
    pinMode(R_Motor_b, OUTPUT);
    pinMode(L_Motor_pwm, OUTPUT);
    pinMode(L_Motor_f, OUTPUT);
    pinMode(L_Motor_b, OUTPUT);
  }

  //Msignalの値でモーターを動かす
  //Msignalは-255~255
  void MotorDrive(int R_Msignal, int L_Msignal) {
    //右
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

    //左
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

//endregion

//region 手動制御

  void Manual_Control_loop(int signal_x, int signal_y){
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

//endregion

//region 自律制御

  void auto_control_loop() {
    switch (auto_control_num) {
      case 0:
        auto_straight(100);
        break;
      case 1:
        auto_straight(-100);
        // Serial.print("left:");
        // Serial.print(auto_L_count);
        // Serial.print(" , right:");
        // Serial.println(auto_R_count);
        break;
      default:
        auto_control_num = 0;
        break;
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
      if (pulse_num <= auto_R_count && pulse_num > auto_L_count) {
        L_Msignal = constrain(kP * (pulse_num - auto_L_count), auto_motor_min, auto_motor_max);
        MotorDrive(0, L_Msignal);
      }
      if (pulse_num > auto_R_count && pulse_num <= auto_L_count) {
        R_Msignal = constrain(kP * (pulse_num - auto_R_count), auto_motor_min, auto_motor_max);
        MotorDrive(R_Msignal, 0);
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
        R_Msignal = constrain(kP * (pulse_num - auto_R_count), -auto_motor_max, -auto_motor_min);
        L_Msignal = constrain(kP * (pulse_num - auto_L_count), -auto_motor_max, -auto_motor_min);
        MotorDrive(R_Msignal, L_Msignal);
      }
      //目標付近
      if (pulse_num >= auto_R_count && pulse_num < auto_L_count) {
        L_Msignal = constrain(kP * (pulse_num - auto_L_count), -auto_motor_max, -auto_motor_min);
        MotorDrive(0, L_Msignal);
      }
      if (pulse_num < auto_R_count && pulse_num >= auto_L_count) {
        R_Msignal = constrain(kP * (pulse_num - auto_R_count), -auto_motor_max, -auto_motor_min);
        MotorDrive(R_Msignal, 0);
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

//endregion

//region 通信・コントローラ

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

  void communication_and_LED_loop() {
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
        bool newCheckingThermo = (rx_byte[4] != 0);
        if (newCheckingThermo && !isCheckingThermo) {
          // 前回の測定値を使わず、押した直後に最初の測定を行う。
          dataCount = 0;
          writeIndex = 0;
          lastThermoAt = millis() - THERMO_INTERVAL;
          displayedTemp = -1;
        }
        isCheckingThermo = newCheckingThermo;
        arm_angle = constrain((int)rx_byte[5], 0, 180);
        catch_command = (rx_byte[6] != 0);
        autonomous_command = (rx_byte[7] != 0);
        // Serial.println(arm_angle);
        arm.write(arm_angle);
        catcher.write(catch_command ? 180 : 90);
        if (rx_byte[6] == 0) {
          catcher.write(60);
        } else if (rx_byte[6] == 1) {
          catcher.write(150);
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
    // 温度測定はUDP送信周期とは独立して行う。
    if (isCheckingThermo && millis() - lastThermoAt >= THERMO_INTERVAL) {
      lastThermoAt = millis();
      thermoCheck();
    }
    // 判定結果をProcessing(IP_2)へWiFi送信
    if (millis() - lastSendAt >= SEND_INTERVAL) {
      if (isCheckingThermo) {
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
  }

  // デバッグ用print関数
  void printFIFO() {
   Serial.print("現在のリスト（古い順）: ");
    int oldestIndex = (dataCount < SIZE) ? 0 : writeIndex;  // 一番古いデータの位置を計算
    for (int i = 0; i < dataCount; i++) {
      int index = (oldestIndex + i) % SIZE;
      Serial.print(buffer[index]);
      Serial.print(" ");
    }
    Serial.println();
  }

//endregion



void setup() {
  //デバッグ用のシリアル通信・マトリックス表示
  Serial.begin(115200);
  matrix.begin();
  pinMode(A0, INPUT);
  wifi_setup();

  encorder_setup();
  Moter_driver_setup();
  Servo_setup();
}

void loop() {
  communication_and_LED_loop();

  if (autonomous_command) {
    auto_control_loop();
    Serial.println(auto_R_count);
  } else {
    Manual_Control_loop(signal_x, signal_y);
  }
  // Serial.print("R_count:");
  // Serial.println(R_count);
  // Serial.print("L_count");
  // Serial.println(L_count);
  // Serial.println(ultrasonicDistance());
}

// region 自動制御関数
int auto_thermocheck(){
  auto_tableTemp = 0;
  dataCount = 0;
  writeIndex = 0;
  auto_wait(auto_thermo_time);
  for (int i = 0; i < 3;i++){
    addValue(analogRead(thermo));
    auto_wait(200);
  }
  thermoAverage = getAverage();
  if (thermoAverage <= 850) {
    auto_tableTemp = 1;   // HOT
  } else {
    auto_tableTemp = 0;   // COOL
  }
  if (auto_tableTemp != displayedTemp) {
    LED_print(0, 1, auto_tableTemp ? "HOT" : " 0 ", NO_SCROLL);
    displayedTemp = auto_tableTemp;
  } 
  return auto_tableTemp;
}

