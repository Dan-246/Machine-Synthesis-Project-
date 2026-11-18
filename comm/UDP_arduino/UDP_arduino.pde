/*
 Wifi client sample (UDP/IP) by Masato ISHIKAWA 2026
 Arduino counterpart: wifi_simple_UDP.ino
 UDP library: Java native (DatagramSocket)

 手順：
 ・Arduino側のUDPプログラムを書き込んで電源ON
 ・WiFiでSSID cafe_00が見えるようになるので接続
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

void setup() {
  size(200, 200);
  pixelDensity(1); // ← ★この1行を追加！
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

  // Arduinoに送信元を覚えさせるため、起動時に1文字送る
  byte[] tx = {(byte)'S'};
  DatagramPacket packet = new DatagramPacket(tx, tx.length, remoteAddress, PORT);
  try {
    socket.send(packet);
  } catch (Exception e) {
    // 教材用簡略版: 送信失敗は無視
    println("Error");
  }

  println("UDP Connected.");
}

void draw() {
  // 毎フレーム受信を試す（データが無ければすぐ戻る）
  // Arduino側はセンサ値を2バイト（上位/下位）で送ってくる想定
  byte[] rx = new byte[2];
  DatagramPacket packet = new DatagramPacket(rx, rx.length);
  try {
    socket.receive(packet);
  } catch (SocketTimeoutException e) {
    return;
  } catch (Exception e) {
    // 教材用簡略版: 受信失敗は無視
    return;
  }

  if (packet.getLength() < 2) {
    return;
  }

  // byteはsignedなので、0xFFマスクしてunsignedとして扱う
  int high = rx[0] & 0xFF;
  int low = rx[1] & 0xFF;
  int value = (high << 8) | low;

  drawSensorValue(value);
}

void keyPressed() {
  // 1文字コマンドを1バイトUDPパケットとして送る
  byte[] tx = {(byte)key};
  DatagramPacket packet = new DatagramPacket(tx, tx.length, remoteAddress, PORT);
  try {
    socket.send(packet);
  } catch (Exception e) {
    // 教材用簡略版: 送信失敗は無視（なにもしない）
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
