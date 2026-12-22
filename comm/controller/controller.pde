/*
 Wifi client sample (UDP/IP) by Masato ISHIKAWA 2026
 Arduino counterpart: wifi_simple_UDP.ino
 UDP library: Java native (DatagramSocket)

 手順：
 ・Arduino側のUDPプログラムを書き込んで電源ON
 ・WiFiでSSID cafe_20が見えるようになるので接続
 　PASSは 123456789
 ・Processingのプログラム実行
 ・キーを押すと，その文字をArduinoへ送る
 ・Arduinoから送られてくるA0値をそのまま表示する（垂れ流し）
*/

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.SocketTimeoutException;
import java.net.UnknownHostException;
import java.net.SocketException;

// 接続先（ArduinoのAP側）
String IP = "192.48.56.1";
int PORT = 80;
int LOCAL_PORT = 6001; // Processing側で受信待ちするUDPポート
DatagramSocket socket;
InetAddress remoteAddress;

int[] axis = {512,512}; //機体の速度情報[x,y]で0から1023までの値 

// 各キーが押されているかを記録するフラグ（斜め移動などの同時押し対策）
boolean wPressed = false;
boolean aPressed = false;
boolean sPressed = false;
boolean dPressed = false;
boolean first_Pressed = false;
boolean second_Pressed = false;
boolean third_Pressed = false;
boolean fourth_Pressed = false;
boolean up_Pressed = false;
boolean down_Pressed = false;
boolean enter_Pressed = false;  // アームキャッチコマンド
boolean space_Pressed = false; // 自立・遠隔切り替え
boolean jPressed = false; // 温度チェックコマンド
String thermoStatus = "---"; // 温度判定結果の表示用

// アーム
int arm_angle=10;  // 10-180の角度
int catch_flag=0;
int space_flag=0;
int arm_constant = 10; // アーム角度の変わり幅
int catch_state = 0;

// ギア（1~4)
int gear=1;
int gear_constant=128;

// 速度の定数設定
final int NEUTRAL = 512; // 停止
final int MIN_VAL = 0;   // 最小値（左・下）
final int MAX_VAL = 1023; // 最大値（右・上）

// 送信間隔の管理 (ms)
int lastSendAt = 0;
final int SEND_INTERVAL = 50; // 50msごとに定期送信 (1秒に20回)

void setup() {
  size(600, 600);
  background(0);
  textSize(40);
  textAlign(LEFT, TOP);

  println("connecting to " + IP + ":" + PORT + " (UDP)...");

  try {
    // 送信先IPの解決と、受信ポートのオープン
    remoteAddress = InetAddress.getByName(IP);
    socket = new DatagramSocket(LOCAL_PORT);
    // receive()で長時間ブロックしないように短いタイムアウトを設定
    socket.setSoTimeout(1);
  } catch (UnknownHostException e) {
    println("[ERROR] Unknown host: " + IP);
    exit();
    return;
  } catch (SocketException e) {
    println("[ERROR] UDP socket open failed: " + e.getMessage());
    exit();
    return;
  }

  // Arduinoに送信元を覚えさせるため、起動時に初期axis(停止状態 512, 512)を送る
  sendAxis();

  println("UDP Connected.");
}

void draw() {
  background(40); 
  
  // キーの入力状態から速度を計算して axis に格納
  updateAxis();
  
  // 一定間隔（SEND_INTERVAL ms）で現在のaxisを定期送信
  if (millis() - lastSendAt >= SEND_INTERVAL) {
    sendAxis();
    lastSendAt = millis();
  }
  
  // 画面に現在の数値を表示（動作確認用）
  fill(255);
  text("Gear : "+ gear,50,120);
  text("X axis (A / D): " + axis[0], 50, 160);
  text("Y axis (S / W): " + axis[1], 50, 200);  
  text("Arm degree : "+ arm_angle, 50, 300);
  text("Catch(Enter) : " + catch_flag, 50, 350);
  text("Auto(Space) : " + space_flag, 50, 400);

  
  
  // 毎フレーム受信を試す（データが無ければすぐ戻る）
  // Arduino側はセンサ値を2バイト（上位/下位）で送ってくる想定
  byte[] rx = new byte[1];
  DatagramPacket packet = new DatagramPacket(rx, rx.length);
  try {
    socket.receive(packet);
    if(packet.getLength()>=1){
      int status = rx[0] & 0xFF;
      if (status == 1){
        thermoStatus = "HOT";
      } else {
        thermoStatus = "COOL";
      }
    }
  } catch (SocketTimeoutException e) {

  } catch (Exception e) {

  }

// 画面に温度判定結果を表示（Jが押されていない時は "---" に戻す）
  if (!jPressed) {
    thermoStatus = "---";
  }
  fill(255);
  text("Thermo (J): " + thermoStatus, 50, 250);
}

void keyPressed() {
// 押される前の状態を保存（キーリピート判定用）
  boolean prevState = wPressed || aPressed || sPressed || dPressed ||
                      first_Pressed || second_Pressed || third_Pressed || fourth_Pressed || jPressed || up_Pressed || down_Pressed || space_Pressed || enter_Pressed ;
  boolean catchToggled = false;
  boolean spaceToggled = false;
  if (key == 'w' || key == 'W') wPressed = true;
  if (key == 'a' || key == 'A') aPressed = true;
  if (key == 's' || key == 'S') sPressed = true;
  if (key == 'd' || key == 'D') dPressed = true;
  if (key == '1') first_Pressed = true;
  if (key == '2') second_Pressed = true;
  if (key == '3') third_Pressed = true;
  if (key == '4') fourth_Pressed = true;  
  if (key == 'j' || key == 'J') jPressed = true;
  if (keyCode == UP) up_Pressed = true;
  if(keyCode == DOWN) down_Pressed = true;
  // Enterを押した瞬間だけキャッチ状態を反転する（押しっぱなし・キーリピートでは反転しない）
  if (key == ENTER && !enter_Pressed) {
    enter_Pressed = true;
    catch_flag = 1 - catch_flag;
    catchToggled = true;
  }
  // Spaceを押した瞬間だけ自動走行状態を反転する
  if (key == ' ' && !space_Pressed) {
    space_Pressed = true;
    space_flag = 1 - space_flag;
    spaceToggled = true;
  }

  
// どれかのキーが「新しく押された瞬間」だけ即座に送信（押しっぱなし中はdraw()の50ms間隔に任せる）
  boolean currState = wPressed || aPressed || sPressed || dPressed || 
                      first_Pressed || second_Pressed || third_Pressed || fourth_Pressed || jPressed || up_Pressed || down_Pressed || space_Pressed || enter_Pressed ;
  
  if (catchToggled || spaceToggled || (!prevState && currState)) {
    updateAxis();
    sendAxis();
    lastSendAt = millis(); // 定期送信タイマーをリセット
  }
  drawKeyValue(key);
}

void drawSensorValue(int value) {
  fill(0);
  rect(0, 100, 200, 100);
  fill(#ffffff);
  text(nfs(value, 4), 10, 110);
}

void drawKeyValue(char keyValue) {
  fill(0);
  rect(0, 0, 200, 100);
  fill(#ffffff);
  text(keyValue, 10, 10);
}

// キー状態に応じて axis の値を更新する関数
void updateAxis() {
  // ギアの段階
  if(first_Pressed){
    gear = 1;
  } else if(second_Pressed){
    gear = 2;
  } else if(third_Pressed){
    gear = 3;
  } else if(fourth_Pressed){
    gear = 4;
  }
  
  // X軸の計算（Aで左=0、Dで右=1023、両方押し・無操作で512）
  if (aPressed && !dPressed) {
    axis[0] = constrain(NEUTRAL - gear * gear_constant, MIN_VAL, MAX_VAL);
  } else if (dPressed && !aPressed) {
    axis[0] = constrain(NEUTRAL + gear * gear_constant, MIN_VAL, MAX_VAL);
  } else {
    axis[0] = NEUTRAL;
  }

  // Y軸の計算（Wで上=1023、Sで下=0、両方押し・無操作で512）
  if (wPressed && !sPressed) {
    axis[1] = constrain(NEUTRAL + gear * gear_constant, MIN_VAL, MAX_VAL);
  } else if (sPressed && !wPressed) {
    axis[1] = constrain(NEUTRAL - gear * gear_constant, MIN_VAL, MAX_VAL);
  } else {
    axis[1] = NEUTRAL;
  }
  
  // アーム角度・キャッチするかしないか
  if (up_Pressed && !down_Pressed){
    arm_angle = constrain(arm_angle + arm_constant,10,180);
  } else if(down_Pressed && !up_Pressed){
    arm_angle = constrain(arm_angle - arm_constant,10,180);
  }
}

// キーが離された瞬間に呼ばれる
void keyReleased() {
  if (key == 'w' || key == 'W') wPressed = false;
  if (key == 'a' || key == 'A') aPressed = false;
  if (key == 's' || key == 'S') sPressed = false;
  if (key == 'd' || key == 'D') dPressed = false;
  if (key == '1') first_Pressed = false;
  if (key == '2') second_Pressed = false;
  if (key == '3') third_Pressed = false;
  if (key == '4') fourth_Pressed = false;
  if (key == 'j' || key == 'J') jPressed = false;
  if (keyCode == UP) up_Pressed = false;
  if(keyCode == DOWN) down_Pressed = false;
  if(key == ENTER) enter_Pressed = false;
  if(key == ' ') space_Pressed = false;

  // キーを離した瞬間に即座に軸の値を更新して送信（停止などを即反映）
  updateAxis();
  sendAxis();
}

// axis (X, Y) と jPressed の状態を5バイトのUDPパケットとして送信する関数
void sendAxis() {
  if (socket == null || remoteAddress == null) return;

  byte[] tx = new byte[8];
  // X軸 (0〜1023)
  tx[0] = (byte)((axis[0] >> 8) & 0xFF); // X上位バイト
  tx[1] = (byte)(axis[0] & 0xFF);        // X下位バイト
  // Y軸 (0〜1023)
  tx[2] = (byte)((axis[1] >> 8) & 0xFF); // Y上位バイト
  tx[3] = (byte)(axis[1] & 0xFF);        // Y下位バイト
  // Jキーの状態 (押下中: 1, 非押下: 0)
  tx[4] = (byte)(jPressed ? 1 : 0);
  // アーム角度
  tx[5] = (byte)(arm_angle & 0xFF);
  tx[6] = (byte)(catch_flag); // キャッチ状態（1:キャッチ、0:解除）
  tx[7] = (byte)(space_flag); // 自動走行状態（1:オン、0:オフ）

  DatagramPacket packet = new DatagramPacket(tx, tx.length, remoteAddress, PORT);
  try {
    socket.send(packet);
  } catch (Exception e) {
    // 送信失敗は無視（なにもしない）
  }
}
