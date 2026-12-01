//WiFI関連のライブラリ
#include "WiFiS3.h"
#include "WiFiUdp.h"
#include "ArduinoGraphics.h"
#include "Arduino_LED_Matrix.h"

ArduinoLEDMatrix matrix;
char message[10];


const int thermo = A0;
int thermo_list[5];
const int SIZE = 5; // 要素数
int buffer[SIZE]; // 値を格納する配列
int writeIndex = 0; // 次に書き込む位置
int dataCount = 0;  // 現在入っているデータの数（最大5)
float thermoAverage = 0.0;
int tableTemp = 0; // テーブル温度（0:cool,1:hot）



void setup() {
  Serial.begin(115200);
  matrix.begin();
}

void loop() {
  // while(true){
  //   addValue(analogRead(thermo));
  //   printFIFO();
  //   thermoAverage = getAverage();
  //   if(thermoAverage <= 900){
  //     Serial.println("======HOT======");
  //     delay(100000);
  //     break;
  //   }
  //   delay(500);
  // }

  thermoCheck();
  delay(500);
}

// 値を追加する関数（満杯なら一番古い値を上書き）
void addValue(int newValue) {
  buffer[writeIndex] = newValue;
  // 書き込み位置を1つ進め、5になったら0に戻る（剰余演算）
  writeIndex = (writeIndex + 1) % SIZE;
  // まだ5個埋まっていない場合のみカウントを増やす
  if (dataCount < SIZE) {
    dataCount++;
  }
}

// 配列の中身を古い順に表示する関数
void printFIFO() {
  Serial.print("現在のリスト（古い順）: ");
  // 一番古いデータの位置を計算
  int oldestIndex = (dataCount < SIZE) ? 0 : writeIndex;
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
  // 小数点以下まで正確に計算するためfloatにキャストして割る
  return (float)sum / dataCount;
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

void thermoCheck(){
  addValue(analogRead(thermo));
  printFIFO();
  thermoAverage = getAverage();
  Serial.println(thermoAverage);
  if(thermoAverage <= 900){
    LED_print(0, 1, "HOT", NO_SCROLL);
    tableTemp = 1;
    Serial.println("======HOT======");
  } else{
    LED_print(0,1," 0 ",NO_SCROLL);
    tableTemp = 0;
  }
}