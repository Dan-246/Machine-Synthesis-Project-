import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.SocketTimeoutException;
import java.io.IOException;

// Windows / Processing 4 Javaモード。既存の controller.pde は終了しておく。
// 起動時はプレビュー。左スティックを中央に戻して「送信開始」を押す。
// PS4モード想定。機種に合わせて下記を変更（ボタン番号は1から）。
final int PAD_ID = 0;
final int CATCH_BUTTON = 2; // ×
final int THERMO = 1;       // □
final int AUTO_BUTTON = 10; // OPTIONS
final int ARM_DOWN = 5, ARM_UP = 6; // L1, R1
final int GEAR_DOWN = 3, GEAR_UP = 4; // ○, △
final int DEAD_ZONE = 5000;
final String IP = "192.48.56.1";
final int PORT = 80, LOCAL_PORT = 6001;

WinPad pad;
DatagramSocket udp;
InetAddress target;
boolean live, connected, checking;
int savedArm, savedGrip;
PFont ui, strong, mincho, roman, digits;
int x = 512, y = 512, gear = 1, arm = 0, grip = 0, autoMode = 0;
int previous, lastSend, lastReply;
String temperature = "---", error = "";

void setup() {
  size(900, 600);
  ui = createFont("Meiryo", 16);
  strong = createFont("Meiryo Bold", 22);
  mincho = createFont("Yu Mincho Demibold", 148);
  roman = createFont("Times New Roman", 40);
  digits = createFont("Consolas Bold", 26);
  textAlign(LEFT, CENTER);
  noStroke();
  try {
    pad = new WinPad();

  } catch (Exception e) {
    error = e.toString();
  }
}

boolean held(int mask, int number) {
  return (mask & (1 << (number - 1))) != 0;
}

// 中心付近の遊びを除き、最大傾斜でキーボード版と同じ速度にする。
int axisValue(int delta) {
  if (abs(delta) <= DEAD_ZONE) return 512;
  float amount = (abs(delta) - DEAD_ZONE) / (32767.0f - DEAD_ZONE);
  return constrain(512 + round(amount * gear * 128 * (delta < 0 ? -1 : 1)), 0, 1023);
}

void updateControls(int buttons, int dx, int dy) {
  int pressed = buttons & ~previous;
  previous = buttons;
  if (held(pressed, GEAR_UP)) gear = min(4, gear + 1);
  if (held(pressed, GEAR_DOWN)) gear = max(1, gear - 1);
  if (held(pressed, CATCH_BUTTON)) grip ^= 1;
  if (held(pressed, AUTO_BUTTON)) autoMode ^= 1;
  checking = held(buttons, THERMO);
  if (!checking) temperature = "---";
  int step = (held(buttons, ARM_UP) ? 1 : 0) - (held(buttons, ARM_DOWN) ? 1 : 0);
  arm = constrain(arm + 10 * step, 0, 180);
  x = axisValue(dx);
  y = axisValue(dy);
}

void neutral() {
  x = y = 512;
  live = checking = false;
  autoMode = previous = 0;
  temperature = "---";
  // アームとキャッチは現在位置を保持
}

byte[] command() {
  return new byte[] { (byte)(x >> 8), (byte)x, (byte)(y >> 8), (byte)y,
    (byte)(checking ? 1 : 0), (byte)arm, (byte)grip, (byte)autoMode };
}

void sendCommand() {
  byte[] data = command();
  try {
    udp.send(new DatagramPacket(data, data.length, target, PORT));
  } catch (IOException e) {
    error = e.toString();
  }
  lastSend = millis();
}

void readTemperature() {
  byte[] data = new byte[1];
  DatagramPacket packet = new DatagramPacket(data, 1);
  try {
    udp.receive(packet);
    if (checking && target.equals(packet.getAddress()) && packet.getLength() == 1) {
      temperature = data[0] == 1 ? "HOT" : "COOL";
      lastReply = millis();
    }
  } catch (SocketTimeoutException ignored) {
    // 返信なし
  } catch (IOException e) {
    error = e.toString();
  }
  if (millis() - lastReply > 1000) temperature = "---";
}

boolean readyToStart() {
  return connected && focused && pad.buttons == 0 &&
    abs(pad.x - 32768) <= DEAD_ZONE && abs(pad.y - 32768) <= DEAD_ZONE;
}

void resetPreview() {
  neutral();
  gear = 1;
  arm = savedArm;
  grip = savedGrip;
}

void stopSending() {
  if (!live) return;
  savedArm = arm;
  savedGrip = grip;
  resetPreview();
  // 停止指令の取りこぼしに備えて再送し、プレビュー中は通信しない。
  for (int i = 0; i < 3; i++) sendCommand();
  udp.close();
  udp = null;
}

void mousePressed() {
  if (mouseButton != LEFT || mouseX < 688 || mouseX > 872 || mouseY < 24 || mouseY > 76) return;
  if (live) {
    stopSending();
  } else if (readyToStart()) {
    try {
      target = InetAddress.getByName(IP);
      udp = new DatagramSocket(LOCAL_PORT);
      udp.setSoTimeout(1);
    } catch (IOException e) {
      if (udp != null) udp.close();
      error = e.getMessage();
      return;
    }
    error = "";
    resetPreview();
    live = true;
    sendCommand();
    if (!error.isEmpty()) stopSending();
  }
}

void draw() {
  try {
    connected = pad != null && pad.read(PAD_ID);
  } catch (Exception e) {
    connected = false;
    error = e.toString();
  }
  int oldButtons = previous, oldX = x, oldY = y;
  if (!connected || !focused) {
    stopSending();
    resetPreview();
  } else {
    updateControls(pad.buttons, pad.x - 32768, 32768 - pad.y);
  }
  if (live) {
    boolean stopped = (oldX != 512 && x == 512) || (oldY != 512 && y == 512);
    if (previous != oldButtons || stopped || millis() - lastSend >= 50) sendCommand();
    readTemperature();
    if (!error.isEmpty()) stopSending();
  }
  dashboard();
}

final int black = 0xff050404;
int paper, signalColor, edge, tintColor;

void captionText(String s, float px, float py, PFont face, int sz, int tone, int align) {
  fill(tone);
  textFont(face, sz);
  textAlign(align, CENTER);
  text(s, px, py);
}

void rule(float x1, float y1, float x2, float y2, int tone) {
  stroke(tone);
  line(x1,y1,x2,y2);
  noStroke();
}

void frameBox(int px, int py, int w, int h, int tone) {
  noFill();
  stroke(tone);
  rect(px, py, w, h);
  noStroke();
}

void stripes(int px, int py, int w, int h) {
  fill(signalColor);
  for (int i=-h; i<w; i+=16) {
    beginShape();
    vertex(px+max(0,i),py+h-max(0,-i));
    if (i<0 && i+8>0) vertex(px,py+h);
    if (i+8>=w) {
      vertex(px+w,py+h);
    } else {
      vertex(px+max(0,i+8),py+h-max(0,-i-8));
      vertex(px+min(w,i+h+8),py+max(0,i+h+8-w));
    }
    if (i+h<w && i+h+8>w) vertex(px+w,py);
    vertex(px+min(w,i+h),py+max(0,i+h-w));
    endShape(CLOSE);
  }
}

void switchRow(int cy, String keyName, String title, String value, boolean active, int button) {
  boolean down = connected && held(pad.buttons, button);
  fill(down ? paper : tintColor);
  rect(30,cy-17,89,34);
  captionText(keyName,74,cy, digits,18,down ? black : paper,CENTER);
  captionText(title,132,cy-1,strong,17,paper,LEFT);
  captionText(value,318,cy-1,strong,18,active ? signalColor : paper,RIGHT);
}

void meter(int top, String title, String keys, String value, int count, int lit) {
  captionText(title,645,top,strong,19,paper,LEFT);
  captionText(value,858,top,digits,27,signalColor,RIGHT);
  float pitch = 214.0f/count;
  for (int i=0; i<count; i++) {
    fill(i<lit ? signalColor : tintColor);
    rect(645+i*pitch,top+23,pitch-3,26);
  }
  captionText(keys,645,top+70,ui,15,paper,LEFT);
}

void dashboard() {
  boolean automatic = autoMode == 1;
  paper = automatic ? 0xffffe9c7 : 0xffdeefff;
  signalColor = automatic ? 0xffff3025 : 0xff246aff;
  edge = automatic ? 0xffbf251e : 0xff204fc0;
  tintColor = automatic ? 0xff581310 : 0xff0c2050;
  background(black);
  stripes(20,18,310,32);
  stripes(348,18,315,9);
  stripes(20,564,860,20);

  // 走行モードは遠くからでも判別できる大きさにする。
  pushMatrix();
  translate(175,137);
  scale(1.03f,1.12f);
  String mode = automatic ? "自動" : "手動";
  for (int i=-1;i<=1;i++) captionText(mode,i,0,mincho,146,signalColor,CENTER);
  popMatrix();
  frameBox(20,229,310,54,signalColor);
  captionText(automatic ? "A U T O M A T I C" : "M A N U A L",175,255,roman,31,signalColor,CENTER);
  frameBox(20,288,310,40,edge);
  captionText("走 行 制 御   /   DRIVE MODE",175,307,ui,16,signalColor,CENTER);

  frameBox(20,342,310,158,edge);
  switchRow(370,"OPTIONS","走行切替",automatic ? "自動" : "手動",automatic,AUTO_BUTTON);
  rule(30,395,320,395,edge);
  switchRow(421,"×","キャッチ",grip==1 ? "つかむ" : "開く",grip==1,CATCH_BUTTON);
  rule(30,446,320,446,edge);
  String temp = !checking ? "待機" : !live ? "入力あり" : temperature.equals("---") ? "応答待ち" : temperature;
  switchRow(472,"□","温度確認",temp,checking,THERMO);

  captionText(live ? "UDP 送信中" : "プレビュー",348,54,strong,22,live ? paper : signalColor,LEFT);
  captionText(connected ? "パッド接続済" : "パッド未接続",663,55,ui,16,paper,RIGHT);
  boolean enabled = live || readyToStart();
  fill(enabled ? signalColor : tintColor);
  rect(688,24,184,52);
  frameBox(684,20,192,60,signalColor);
  captionText(live ? "送信停止" : "送信開始",780,49,strong,22,enabled ? black : paper,CENTER);

  frameBox(348,96,532,319,edge);
  rule(624,96,624,415,edge);
  rule(624,255,880,255,edge);
  captionText("左スティック",366,120,strong,17,paper,LEFT);
  captionText("AXIS",604,121,digits,17,signalColor,RIGHT);
  stroke(edge);
  noFill();
  circle(486,251,194);
  circle(486,251,122);
  circle(486,251,42);
  for (int i=0;i<48;i++) {
    float a=i*TWO_PI/48, r=i%6==0 ? 86 : 93;
    line(486+r*cos(a),251+r*sin(a),486+97*cos(a),251+97*sin(a));
  }
  noStroke();
  rule(375,251,597,251,edge);
  rule(486,145,486,357,edge);
  float dx=(x-512)/(128.0f*gear), dy=(512-y)/(128.0f*gear);
  float radius=89/max(1.0f,sqrt(dx*dx+dy*dy));
  fill(signalColor);
  circle(486+dx*radius,251+dy*radius,16);
  captionText("X "+x,369,386,digits,23,paper,LEFT);
  captionText("Y "+y,602,386,digits,23,paper,RIGHT);
  meter(133,"ギア","○ 下げる    △ 上げる",gear+" / 4",4,gear);
  meter(292,"アーム","L1 下げる   R1 上げる",arm+"°",18,arm/10);

  String ids="";
  if (connected) for (int i=1;i<=32;i++) if (held(pad.buttons,i)) ids+=" "+i;
  frameBox(348,428,532,72,edge);
  captionText(connected ? "RAW   X "+pad.x+"    Y "+pad.y : "RAW   --",366,448,digits,18,signalColor,LEFT);
  captionText("BUTTONS "+(ids.isEmpty() ? "--" : ids),366,478,digits,17,paper,LEFT);
  String hint = live ? "送信先  " + IP + "     ウィンドウを離れると停止指令を送ります" :
    !connected ? "コントローラを接続してください" : !focused ? "ウィンドウを選択すると入力を再開します" :
    !readyToStart() ? "送信なし    /    送信開始にはスティックを中央に戻し、ボタンを離してください" :
    "送信なし    /    送信開始時は手動・ギア 1 に戻り、プレビュー中の操作は引き継ぎません";
  captionText(error.isEmpty() ? hint : error,20,532,ui,16,error.isEmpty() ? paper : signalColor,LEFT);
}
public void exit() {
  stopSending();
  super.exit();
}

