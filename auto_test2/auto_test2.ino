

//region グローバル変数

  // ロータリーエンコーダ
  const int R_ENC = 2;
  const int L_ENC = 3;
  volatile unsigned long R_count = 0;
  volatile unsigned long L_count = 0;
  volatile unsigned long R_lastTime = 0;
  volatile unsigned long L_lastTime = 0;
  const unsigned long R_DEBOUNCE = 30000;
  const unsigned long L_DEBOUNCE = 30000; // micro_s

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
  volatile int auto_R_count = 0;
  volatile int auto_L_count = 0;
  int auto_control_num = 0;
  const float k1 = 20.0;
  const float k2 = 2.0;
  const int auto_motor_min = 30;
  const int auto_motor_max = 255;
  const float distance_tires = 104; //[mm]
  const int encorder_N = 24; //[pulse/rot]
  const float radius_tires = 18.0; //[mm]
  int auto_wait_time_rec = 0;

  int signal_x = 512;
  int signal_y = 512;
  int arm_angle = 0;
  bool autonomous_command = false;


//endregion

//region 関数型宣言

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
  void auto_move(int target_R, int target_L);
  void auto_straight(int pulse_num);
  void auto_turn(int turn_deg);
  bool auto_wait(int auto_wait_time);

//endregion


//region ロータリーエンコーダ

  //割り込み処理の定義
  void encorder_setup() {
    attachInterrupt(digitalPinToInterrupt(R_ENC), R_encord, CHANGE);
    attachInterrupt(digitalPinToInterrupt(L_ENC), L_encord, CHANGE);
  }

  void R_encord() {
  unsigned long now = micros();

    if (now - R_lastTime >= R_DEBOUNCE) {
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

    if (now - L_lastTime >= L_DEBOUNCE) {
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
  void MotorDrive(int R, int L) {
    R_Msignal = R;
    L_Msignal = L;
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
        auto_straight(70);
        break;
      case 1:
        auto_straight(-70);
        break;
      case 2:
        auto_straight(70);
        break;
      case 3:
        auto_turn(90);
        break;
      case 4:
        auto_straight(70);
        break;
      case 5:
        auto_turn(90);
        break;
      case 6:
        auto_straight(70);
        break;
      case 7:
        auto_turn(90);
        break;
      case 8:
        auto_straight(70);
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

  void auto_move(int target_R, int target_L) {

    //両方とも目標値が0なら停止
    if (target_R == 0 && target_L == 0) {
      MotorDrive(0, 0);
      auto_count_reset();
      auto_control_num++;
      return;
    }

    //偏差
    float error_R = target_R - auto_R_count;
    float error_L = target_L - auto_L_count;

    //両方に目標移動量がある場合のみ同期補正
    float progress_error = 0;
    if (target_R != 0 && target_L != 0) {

      float progress_R = (float)auto_R_count / target_R;
      float progress_L = (float)auto_L_count / target_L;

      progress_error = progress_R - progress_L;

    }

    //入力信号(仮)
    float u_R = k1 * error_R - k2 * progress_error;
    float u_L = k1 * error_L + k2 * progress_error;

    //入力信号の修正

    //目標方向と逆向きの出力にならないよう制限
    if (target_R > 0) u_R = max(0.0, u_R);
    if (target_R < 0) u_R = min(0.0, u_R);

    if (target_L > 0) u_L = max(0.0, u_L);
    if (target_L < 0) u_L = min(0.0, u_L);

    //スケーリング
    if ( max(fabs(u_R), fabs(u_L)) > auto_motor_max) {
      float scale = auto_motor_max / max(fabs(u_R), fabs(u_L));
      u_R = u_R * scale;
      u_L = u_L * scale;
    }

    //入力の最低値を適用
    if (fabs(u_R) < auto_motor_min) {
      if (u_R >= 0) {
        u_R = auto_motor_min;
      }
      if (u_R < 0) {
        u_R = -auto_motor_min;
      }
    }

    if (fabs(u_L) < auto_motor_min) {
      if (u_L >= 0) {
        u_L = auto_motor_min;
      }
      if (u_L < 0) {
        u_L = -auto_motor_min;
      }
    }

    //目標に到達したタイヤは停止
    //到達判定は目標値の符号を考慮
    bool reached_R =
      (target_R == 0) ||
      (target_R > 0 && auto_R_count >= target_R) ||
      (target_R < 0 && auto_R_count <= target_R);

    bool reached_L =
      (target_L == 0) ||
      (target_L > 0 && auto_L_count >= target_L) ||
      (target_L < 0 && auto_L_count <= target_L);

    if (reached_R) u_R = 0;
    if (reached_L) u_L = 0;

    //両輪が目標に到達したら終了
    if (reached_R && reached_L) {
        MotorDrive(0, 0);
        auto_count_reset();
        auto_control_num++;
        return;
      }

    MotorDrive((int)u_R, (int)u_L);
  }


  //直進
  void auto_straight(int pulse_num) {
    auto_move(pulse_num, pulse_num);
  }


  // その場旋回
  void auto_turn(int turn_deg) {

    if (turn_deg == 0) return;

    float target_count =
      -(float)turn_deg * distance_tires * encorder_N
      / (720.0 * radius_tires);

    int target_L = (int)target_count;
    int target_R = -target_L;

    auto_move(target_R, target_L);
  }

  bool auto_wait(int auto_wait_time) {
    if(auto_wait_time_rec == 0){
      auto_wait_time_rec = millis();
    }
    if(auto_wait_time_rec != 0){
      if(millis() - auto_wait_time_rec < auto_wait_time){
        return 0;
      }
      if(millis() - auto_wait_time_rec >= auto_wait_time){
        auto_wait_time_rec = 0;
        return 1;
      }
    }
  }


//試作中
void auto_reach_by_ultrasonic(long target_dis) {
  long d = ultrasonicDistance();
  long d_error = target_dis - d;
  if (fabs(d_error) == 0) {
    MotorDrive(0, 0);
    auto_control_num++;
    return;
  }

  int target_pulse = (int)(encoder_N * 10*d_error / (2*pi()*radius_tires))
  auto_straight(target_pulse);
  //Serial.print("Distance: ");
  //Serial.println(d);

}


const int arm_wait_time = 1500;

void auto_arm (state) {
  if(state == arm_UP){
    arm.write(arm_UP_angle);
  }
  if(state == arm_DOWN){
    arm.write(arm_DOWN_angle);
  }
  if(auto_wait(arm_wait_time)){
    auto_control_num++;
  }
}

void auto_catcher (state) {
  if(state == catcher_grab){
    catcher.write(catcgergr_grab_angle);
  }
  if(state == catcher_release){
    arm.write(catcher_release_angle);
  }
  if(auto_wait(arm_wait_time)){
    auto_control_num++;
  }
}


//endregion


void setup() {
  Serial.begin(115200);
  encorder_setup();
  Moter_driver_setup();
}

void loop() {
  auto_control_loop();
}

