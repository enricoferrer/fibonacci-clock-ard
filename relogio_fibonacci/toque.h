// Toque da tela (controlador XPT2046).
// Ele fica num barramento SPI separado da tela: o objeto SPI padrao ja e da tela,
// entao o toque usa o HSPI nos pinos SCK 25, MISO 39, MOSI 32, CS 33 e IRQ 36.
#pragma once

const int PINO_TOQUE_SCK = 25;
const int PINO_TOQUE_MISO = 39;
const int PINO_TOQUE_MOSI = 32;
const int PINO_TOQUE_CS = 33;
const int PINO_TOQUE_IRQ = 36;

SPIClass toqueSPI(HSPI);
XPT2046_Touchscreen toqueTela(PINO_TOQUE_CS, PINO_TOQUE_IRQ);

void iniciarToque() {
  toqueSPI.begin(PINO_TOQUE_SCK, PINO_TOQUE_MISO, PINO_TOQUE_MOSI, PINO_TOQUE_CS);
  toqueTela.begin(toqueSPI);
}

// Le o dedo na tela e converte para pixels usando a calibracao.
bool lerToque(int& x, int& y) {
  if (!toqueTela.touched()) return false;
  TS_Point p = toqueTela.getPoint();
  if (p.z < TOQUE_PRESSAO_MIN) return false;
  int brutoX = TOQUE_TROCAR_EIXOS ? p.y : p.x;
  int brutoY = TOQUE_TROCAR_EIXOS ? p.x : p.y;
  x = constrain(map(brutoX, TOQUE_X_ESQ, TOQUE_X_DIR, 0, 319), 0, 319);
  y = constrain(map(brutoY, TOQUE_Y_TOPO, TOQUE_Y_BASE, 0, 239), 0, 239);
  return true;
}

// Avisa so quando o dedo encosta (nao repete enquanto ele continua na tela).
// O toque resistivo "falha" por instantes durante o aperto; soltar por menos
// de 150 ms nao conta como um toque novo.
bool toqueNovo(int& x, int& y) {
  static bool estavaTocando = false;
  static unsigned long ultimoToque = 0;
  bool tocando = lerToque(x, y);
  bool novo = false;
  if (tocando) {
    novo = !estavaTocando && millis() - ultimoToque > 150;
    ultimoToque = millis();
  }
  estavaTocando = tocando;
  return novo;
}
