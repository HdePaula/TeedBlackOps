#include <VarSpeedServo.h>
#include "DFRobotDFPlayerMini.h"

DFRobotDFPlayerMini myDFPlayer;

VarSpeedServo month;
VarSpeedServo eyes;
VarSpeedServo neckL;
VarSpeedServo neckD;
VarSpeedServo headR;

void setup() {
  Serial.begin(9600);
  delay(1500);

  if (myDFPlayer.begin(Serial, true, false)) {
    myDFPlayer.volume(15);
    delay(200);
    myDFPlayer.next(); // Inicia tocando o primeiro audio disponivel
  }

  pinMode(2, OUTPUT); // vermelho
  pinMode(3, OUTPUT); // azul
  pinMode(4, OUTPUT); // azul

  month.write(64);  // boca fechada
  month.attach(5);
  delay(200);

  eyes.write(50);   // centro olho - max esquerda 25 - max direita 75
  eyes.attach(6);
  delay(200);

  neckL.write(70);  // neck left - meio = 80 - min 58 - max 150
  neckL.attach(9);
  delay(200);

  neckD.write(70);  // neck right - meio = 80 - min 58 - max 150
  neckD.attach(8);
  delay(200);

  headR.write(90);  // meio = 90 - min 65 - max 115
  headR.attach(7);
  delay(200);
}

void loop() {
  myDFPlayer.next(); // Toca um audio no inicio da sequencia (fase Angel)
  angelEyes();
  moveMonth(5);
  delay(1000);

  moveEyes('m');
  headdirection('m');
  moveMonth(5);
  delay(1000);

  myDFPlayer.next(); // Pula para o proximo audio (fase Devil)
  devilEyes();
  moveEyes('d');
  headdirection('d');
  moveMonth(5);
  delay(1000);

  devilEyes();
  moveEyes('l');
  headdirection('l');
  moveMonth(5);
  delay(1000);

  delay(1000);
}

void angelEyes() {
  digitalWrite(2, LOW);
  digitalWrite(3, HIGH);
  digitalWrite(4, HIGH);
}

void devilEyes() {
  digitalWrite(3, LOW);
  digitalWrite(4, LOW);
  digitalWrite(2, HIGH);
}

void moveMonth(int loops) {
  for (int count = 0; count < loops; count++) {
    month.write(54, 70, true);
    delay(100);
    month.write(64, 70, true);
    delay(100);
  }
}

void moveEyes(char angle) {
  if (angle == 'm') {
    eyes.write(50, 40, false);
  } else if (angle == 'd') {
    eyes.write(75, 70, false);
  } else if (angle == 'l') {
    eyes.write(25, 70, false);
  }
}

void headPosition(int angle) {
  int d = constrain(neckD.read() + angle, 65, 150);
  int l = constrain(neckL.read() + angle, 65, 150);

  neckD.write(d, 40, false);
  neckL.write(l, 40, false);
  delay(1000);
}

void headdirection(char angle) {
  if (angle == 'm') {
    headR.write(90, 40, false);
  } else if (angle == 'd') {
    headR.write(65, 40, false);
  } else if (angle == 'l') {
    headR.write(115, 40, false);
  }
}
