#include <VarSpeedServo.h>
#include "DFRobotDFPlayerMini.h"

// =============================================================================================== PINOS
const int PINO_LED_VERMELHO = 2;
const int PINO_LED_AZUL_1   = 3;
const int PINO_LED_AZUL_2   = 4;
const int PINO_BOCA         = 5;
const int PINO_OLHOS        = 6;
const int PINO_GIRO_CABECA  = 7;
const int PINO_PESCOCO_D    = 8;
const int PINO_PESCOCO_E    = 9;
const int PINO_BUSY         = 12;   // Pino BUSY do DFPlayer (LOW = tocando)

// =============================================================================================== LIMITES DOS SERVOS
// Boca (ângulo menor = mais aberta)
const int BOCA_FECHADA    = 64;
const int BOCA_ABERTA_MAX = 54;

// Olhos
const int OLHOS_CENTRO   = 50;
const int OLHOS_ESQUERDA = 25;
const int OLHOS_DIREITA  = 75;

// Pescoço (os dois servos usam a mesma faixa)
const int PESCOCO_MIN     = 58;
const int PESCOCO_MEIO    = 80;
const int PESCOCO_MAX     = 150;
const int PESCOCO_INICIAL = 70;

// Giro da cabeça
const int GIRO_CENTRO   = 90;
const int GIRO_DIREITA  = 65;   // limite mínimo
const int GIRO_ESQUERDA = 115;  // limite máximo

// =============================================================================================== VELOCIDADES (1 = lento, 255 = rápido)
const int VEL_BOCA    = 100;
const int VEL_OLHOS   = 70;
const int VEL_CABECA  = 40;

// =============================================================================================== FALA
const int VOLUME = 20;
const unsigned long TIMEOUT_INICIO_AUDIO_MS = 1500; // espera máx. o BUSY ir para LOW após play()
const unsigned long TOLERANCIA_FIM_AUDIO_MS = 150;  // ignora "piscadas" curtas do BUSY
const unsigned long BOCA_INTERVALO_MIN_MS   = 80;   // ritmo da boca (aleatório entre min e max)
const unsigned long BOCA_INTERVALO_MAX_MS   = 170;

// =============================================================================================== ROTEIRO
// Cada cena: humor (LEDs), olhos, giro da cabeça, faixa de áudio (0 = sem áudio), pausa depois (ms)
// A faixa N corresponde ao arquivo /mp3/000N.mp3 no cartão SD.
enum Humor { ANJO, DIABO };

struct Cena {
  Humor humor;
  int olhos;
  int giro;
  int faixa;
  unsigned long pausaMs;
};

const Cena roteiro[] = {
  { ANJO,  OLHOS_CENTRO,   GIRO_CENTRO,   1, 1000 },
  { DIABO, OLHOS_DIREITA,  GIRO_DIREITA,  2, 1000 },
  { DIABO, OLHOS_ESQUERDA, GIRO_ESQUERDA, 0, 2000 },
};
const int NUM_CENAS = sizeof(roteiro) / sizeof(roteiro[0]);

// =============================================================================================== OBJETOS E ESTADO
DFRobotDFPlayerMini myDFPlayer;

VarSpeedServo boca;
VarSpeedServo olhos;
VarSpeedServo pescocoE;
VarSpeedServo pescocoD;
VarSpeedServo giroCabeca;

enum Estado { INICIAR_CENA, AGUARDANDO_AUDIO, FALANDO, PAUSA };
Estado        estado      = INICIAR_CENA;
int           cenaAtual   = 0;
unsigned long inicioEstado = 0;
unsigned long ultimoAudioAtivo = 0;

bool          dfPlayerOk  = false;
bool          bocaAberta  = false;
unsigned long proximaMudancaBoca = 0;

// =============================================================================================== FUNÇÕES DE MOVIMENTO
void definirHumor(Humor h) {
  digitalWrite(PINO_LED_VERMELHO, h == DIABO ? HIGH : LOW);
  digitalWrite(PINO_LED_AZUL_1,   h == ANJO  ? HIGH : LOW);
  digitalWrite(PINO_LED_AZUL_2,   h == ANJO  ? HIGH : LOW);
}

void moverOlhos(int angulo) {
  olhos.write(constrain(angulo, OLHOS_ESQUERDA, OLHOS_DIREITA), VEL_OLHOS, false);
}

void girarCabeca(int angulo) {
  giroCabeca.write(constrain(angulo, GIRO_DIREITA, GIRO_ESQUERDA), VEL_CABECA, false);
}

// Inclina o pescoço somando "delta" à posição atual (não bloqueia)
void inclinarPescoco(int delta) {
  pescocoD.write(constrain(pescocoD.read() + delta, PESCOCO_MIN, PESCOCO_MAX), VEL_CABECA, false);
  pescocoE.write(constrain(pescocoE.read() + delta, PESCOCO_MIN, PESCOCO_MAX), VEL_CABECA, false);
}

void fecharBoca() {
  boca.write(BOCA_FECHADA, VEL_BOCA, false);
  bocaAberta = false;
}

// Abre e fecha a boca com abertura e ritmo aleatórios, para parecer fala. Não bloqueia.
void animarBoca(unsigned long agora) {
  if ((long)(agora - proximaMudancaBoca) < 0) return;

  bocaAberta = !bocaAberta;
  if (bocaAberta) {
    boca.write(random(BOCA_ABERTA_MAX, BOCA_FECHADA - 3), VEL_BOCA, false); // 54..60
  } else {
    boca.write(BOCA_FECHADA, VEL_BOCA, false);
  }
  proximaMudancaBoca = agora + random(BOCA_INTERVALO_MIN_MS, BOCA_INTERVALO_MAX_MS + 1);
}

bool audioTocando() {
  return digitalRead(PINO_BUSY) == LOW;
}

void piscarErro() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(PINO_LED_VERMELHO, HIGH); delay(150);
    digitalWrite(PINO_LED_VERMELHO, LOW);  delay(150);
  }
}

// =============================================================================================== SETUP
void setup() {
  pinMode(PINO_LED_VERMELHO, OUTPUT);
  pinMode(PINO_LED_AZUL_1,   OUTPUT);
  pinMode(PINO_LED_AZUL_2,   OUTPUT);
  pinMode(PINO_BUSY, INPUT_PULLUP);
  randomSeed(analogRead(A0));  // A0 desconectado = semente aleatória

  Serial.begin(9600);
  delay(1500);                 // tempo para o DFPlayer inicializar
  dfPlayerOk = myDFPlayer.begin(Serial, true, false);
  if (dfPlayerOk) {
    myDFPlayer.volume(VOLUME);
    delay(200);
  } else {
    piscarErro();              // 3 piscadas vermelhas = DFPlayer não respondeu
  }

  // write() antes de attach() evita o "pulo" do servo ao ligar; os delays escalonam o pico de corrente
  boca.write(BOCA_FECHADA);           boca.attach(PINO_BOCA);              delay(200);
  olhos.write(OLHOS_CENTRO);          olhos.attach(PINO_OLHOS);            delay(200);
  pescocoE.write(PESCOCO_INICIAL);    pescocoE.attach(PINO_PESCOCO_E);     delay(200);
  pescocoD.write(PESCOCO_INICIAL);    pescocoD.attach(PINO_PESCOCO_D);     delay(200);
  giroCabeca.write(GIRO_CENTRO);      giroCabeca.attach(PINO_GIRO_CABECA); delay(200);
}

// =============================================================================================== LOOP (máquina de estados, sem delay)
void loop() {
  unsigned long agora = millis();

  switch (estado) {

    case INICIAR_CENA: {
      const Cena &c = roteiro[cenaAtual];
      definirHumor(c.humor);
      moverOlhos(c.olhos);
      girarCabeca(c.giro);

      if (c.faixa > 0 && dfPlayerOk) {
        myDFPlayer.next();
        estado = AGUARDANDO_AUDIO;
      } else {
        estado = PAUSA;
      }
      inicioEstado = agora;
      break;
    }

    case AGUARDANDO_AUDIO:
      if (audioTocando()) {
        ultimoAudioAtivo = agora;
        proximaMudancaBoca = agora;
        estado = FALANDO;
      } else if (agora - inicioEstado >= TIMEOUT_INICIO_AUDIO_MS) {
        estado = PAUSA;         // áudio não começou (arquivo faltando, fio do BUSY solto...)
        inicioEstado = agora;
      }
      break;

    case FALANDO:
      if (audioTocando()) {
        ultimoAudioAtivo = agora;
      }
      if (agora - ultimoAudioAtivo < TOLERANCIA_FIM_AUDIO_MS) {
        animarBoca(agora);      // a cabeça e os olhos continuam se movendo em paralelo
      } else {
        fecharBoca();
        estado = PAUSA;
        inicioEstado = agora;
      }
      break;

    case PAUSA:
      if (agora - inicioEstado >= roteiro[cenaAtual].pausaMs) {
        cenaAtual = (cenaAtual + 1) % NUM_CENAS;
        estado = INICIAR_CENA;
      }
      break;
  }
}
