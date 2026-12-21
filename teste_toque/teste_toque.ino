// Teste e calibracao do toque.
// 1. Toque no centro de cada alvo (+) que aparecer, um de cada vez.
// 2. No fim a tela (e o Monitor Serial) mostra os valores para copiar no relogio.
// 3. Depois disso, toque em qualquer lugar: um ponto deve aparecer embaixo do dedo.
// Para calibrar de novo, aperte o botao RST.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

// Mesmos ajustes de tela do relogio
const uint8_t ROTACAO_TELA = 1;
const bool TELA_DEITADA_DE_FABRICA = true;

Adafruit_ILI9341 tft(&SPI, 2, 15, -1);  // DC = 2, CS = 15, sem pino de reset

// Toque em outro barramento SPI (o SPI padrao ja e da tela)
SPIClass toqueSPI(HSPI);
XPT2046_Touchscreen toqueTela(33, 36);  // CS = 33, IRQ = 36

// Alvos a 20 pixels das bordas: superior esquerdo, superior direito, inferior direito, inferior esquerdo
const int ALVO_X[4] = {20, 300, 300, 20};
const int ALVO_Y[4] = {20, 20, 220, 220};

bool trocarEixos;
float xEsq, xDir, yTopo, yBase;

// Media de varias leituras enquanto o dedo esta firme na tela
bool lerBruto(int& bx, int& by, int& bz) {
  if (!toqueTela.touched()) return false;
  long somaX = 0, somaY = 0, somaZ = 0;
  int n = 0;
  for (int i = 0; i < 10; i++) {
    TS_Point p = toqueTela.getPoint();
    if (p.z > 200) { somaX += p.x; somaY += p.y; somaZ += p.z; n++; }
    delay(5);
  }
  if (n < 6) return false;
  bx = somaX / n; by = somaY / n; bz = somaZ / n;
  return true;
}

void esperarSoltar() {
  while (toqueTela.touched()) delay(20);
  delay(300);
}

void desenharAlvo(int i) {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(40, 100);
  tft.printf("Toque no alvo %d de 4", i + 1);
  tft.drawFastHLine(ALVO_X[i] - 12, ALVO_Y[i], 25, ILI9341_RED);
  tft.drawFastVLine(ALVO_X[i], ALVO_Y[i] - 12, 25, ILI9341_RED);
  tft.drawCircle(ALVO_X[i], ALVO_Y[i], 6, ILI9341_RED);
}

void calibrar() {
  int bx[4], by[4], bz;
  for (int i = 0; i < 4; i++) {
    desenharAlvo(i);
    while (!lerBruto(bx[i], by[i], bz)) delay(10);
    Serial.printf("Alvo %d: bruto x=%d y=%d z=%d\n", i + 1, bx[i], by[i], bz);
    tft.fillCircle(ALVO_X[i], ALVO_Y[i], 6, ILI9341_GREEN);
    esperarSoltar();
  }

  // Media dos dois alvos de cada lado
  float esqBX = (bx[0] + bx[3]) / 2.0, dirBX = (bx[1] + bx[2]) / 2.0;
  float esqBY = (by[0] + by[3]) / 2.0, dirBY = (by[1] + by[2]) / 2.0;
  float topoBX = (bx[0] + bx[1]) / 2.0, baseBX = (bx[2] + bx[3]) / 2.0;
  float topoBY = (by[0] + by[1]) / 2.0, baseBY = (by[2] + by[3]) / 2.0;

  // Se o valor bruto que muda da esquerda para a direita e o "y", os eixos estao trocados
  trocarEixos = fabs(dirBY - esqBY) > fabs(dirBX - esqBX);
  float e = trocarEixos ? esqBY : esqBX;
  float d = trocarEixos ? dirBY : dirBX;
  float t = trocarEixos ? topoBX : topoBY;
  float b = trocarEixos ? baseBX : baseBY;

  // Os alvos ficam a 20 px das bordas: estende a conta ate as bordas da tela
  float porPixelX = (d - e) / (ALVO_X[1] - ALVO_X[0]);
  float porPixelY = (b - t) / (ALVO_Y[2] - ALVO_Y[1]);
  xEsq = e - ALVO_X[0] * porPixelX;
  xDir = e + (319 - ALVO_X[0]) * porPixelX;
  yTopo = t - ALVO_Y[0] * porPixelY;
  yBase = t + (239 - ALVO_Y[0]) * porPixelY;
}

void mostrarResultado() {
  char linhas[5][48];
  snprintf(linhas[0], 48, "const bool TOQUE_TROCAR_EIXOS = %s;", trocarEixos ? "true" : "false");
  snprintf(linhas[1], 48, "const int TOQUE_X_ESQ = %d;", (int)xEsq);
  snprintf(linhas[2], 48, "const int TOQUE_X_DIR = %d;", (int)xDir);
  snprintf(linhas[3], 48, "const int TOQUE_Y_TOPO = %d;", (int)yTopo);
  snprintf(linhas[4], 48, "const int TOQUE_Y_BASE = %d;", (int)yBase);

  Serial.println();
  Serial.println("===== Copie estas linhas para o relogio_fibonacci.ino =====");
  for (int i = 0; i < 5; i++) Serial.println(linhas[i]);
  Serial.println("===========================================================");

  tft.fillScreen(ILI9341_BLACK);
  tft.setTextColor(ILI9341_YELLOW);
  tft.setTextSize(1);
  tft.setCursor(4, 4);
  tft.println("Copie para o relogio_fibonacci.ino:");
  tft.setTextColor(ILI9341_WHITE);
  for (int i = 0; i < 5; i++) {
    tft.setCursor(4, 20 + i * 12);
    tft.println(linhas[i]);
  }
  tft.setTextColor(ILI9341_GREEN);
  tft.setCursor(4, 90);
  tft.println("Agora toque na tela: o ponto deve ficar");
  tft.setCursor(4, 102);
  tft.println("embaixo do dedo. RST calibra de novo.");
}

void setup() {
  Serial.begin(115200);
  pinMode(21, OUTPUT);
  digitalWrite(21, HIGH);  // luz de fundo

  SPI.begin(14, 12, 13, 15);  // SCK, MISO, MOSI, CS
  tft.begin(20000000);
  tft.setRotation(ROTACAO_TELA);
  if (TELA_DEITADA_DE_FABRICA) {
    uint8_t madctl = (ROTACAO_TELA == 3) ? 0x80 : 0x40;
    tft.sendCommand(ILI9341_MADCTL, &madctl, 1);
  }

  toqueSPI.begin(25, 39, 32, 33);  // SCK, MISO, MOSI, CS
  toqueTela.begin(toqueSPI);

  Serial.println("Teste do toque iniciado");
  calibrar();
  mostrarResultado();
}

void loop() {
  int bx, by, bz;
  if (lerBruto(bx, by, bz)) {
    int a = trocarEixos ? by : bx;
    int b = trocarEixos ? bx : by;
    int x = constrain(map(a, (long)xEsq, (long)xDir, 0, 319), 0, 319);
    int y = constrain(map(b, (long)yTopo, (long)yBase, 0, 239), 0, 239);
    tft.fillCircle(x, y, 3, ILI9341_RED);
    Serial.printf("bruto x=%d y=%d z=%d -> tela x=%d y=%d\n", bx, by, bz, x, y);
  }
  delay(20);
}
