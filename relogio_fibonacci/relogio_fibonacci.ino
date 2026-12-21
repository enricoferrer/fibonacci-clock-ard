// Relogio Fibonacci para a placa ESP32-2432S028 (tela de 2,8")
// com recados enviados pelo Telegram.
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>
#include <UniversalTelegramBot.h>

// Dados privados ficam fora do Git:
#include "config_wifi.h"      // nome e senha do Wi-Fi
#include "config_telegram.h"  // token do bot, seu chat ID e seu nome

// ============ CONFIGURACAO: edite so esta parte ============
// Fuso horario. Brasilia = "<-03>3". Manaus = "<-04>4". Acre = "<-05>5".
const char* FUSO_HORARIO = "<-03>3";

const bool INVERTER_CORES = false;        // MODO A = false, MODO B = true
const bool TROCAR_VERMELHO_AZUL = false;  // true se vermelho e azul vierem trocados
const bool TELA_DEITADA_DE_FABRICA = true; // true na versao USB-C (TPM408-2.8): corrige tela em pe e cortada
const uint8_t ROTACAO_TELA = 1;           // 1 ou 3 (3 vira a imagem de ponta-cabeca)
const bool MOSTRAR_HORA_DIGITAL = true;   // false esconde a hora em texto

// Calibracao do toque: copie os valores que o teste_toque mostra
const bool TOQUE_TROCAR_EIXOS = false;
const int TOQUE_X_ESQ = 3831;   // valor bruto na borda esquerda
const int TOQUE_X_DIR = 159;    // valor bruto na borda direita
const int TOQUE_Y_TOPO = 3767;  // valor bruto na borda de cima
const int TOQUE_Y_BASE = 175;   // valor bruto na borda de baixo
const int TOQUE_PRESSAO_MIN = 200;  // ignora toques mais leves que isso

// Recados
const unsigned long TEMPO_RECADO_MS = 15000;       // tempo do recado na tela
const unsigned long INTERVALO_TELEGRAM_MS = 5000;  // de quanto em quanto tempo busca recados
const int MAX_RECADOS = 5;                         // tamanho da fila
const int TAMANHO_MAX_RECADO = 300;                // em bytes (letra com acento conta 2)
// ===========================================================

// Pinos da placa
const int PINO_LUZ_TELA = 21;
const int PINO_LED_VERMELHO = 4;
const int PINO_LED_VERDE = 16;
const int PINO_LED_AZUL = 17;

Adafruit_ILI9341 tft(&SPI, 2, 15, -1);  // DC = 2, CS = 15, sem pino de reset

// O que cada quadrado representa
enum Funcao : uint8_t { NENHUM = 0, HORA = 1, MINUTO = 2, AMBOS = 3 };

const int QUANTIDADE = 5;
const int VALORES[QUANTIDADE] = {1, 1, 2, 3, 5};

// Layout em retangulo de 8 x 5 unidades: coluna, linha e lado de cada quadrado
const int UNIDADE = 40;      // 40 pixels: o relogio ocupa 320 x 200
const int MARGEM_TOPO = 20;  // centraliza os 200 pixels na tela de 240
const int ESPACO = 2;        // separacao entre os quadrados
const int LAYOUT[QUANTIDADE][3] = {
  {2, 0, 1},  // quadrado de valor 1
  {2, 1, 1},  // quadrado de valor 1
  {0, 0, 2},  // quadrado de valor 2
  {0, 2, 3},  // quadrado de valor 3
  {3, 0, 5},  // quadrado de valor 5
};

// Guarda o que ja esta na tela, para redesenhar so o que mudou (evita piscar)
uint8_t naTela[QUANTIDADE] = {255, 255, 255, 255, 255};
int ultimoMinuto = -1;

// ---------- Logica do relogio ----------

// Testa as 4^5 = 1024 combinacoes e fica com a que usa menos quadrados azuis.
// A hora 12 e mostrada como soma 12. Os minutos sao truncados: 7:24 vira 7:20.
void calcularFuncoes(int hora24, int minuto, Funcao resultado[QUANTIDADE]) {
  int horaAlvo = hora24 % 12;
  if (horaAlvo == 0) horaAlvo = 12;
  int minutoAlvo = minuto / 5;

  int menosAzuis = QUANTIDADE + 1;
  for (int combinacao = 0; combinacao < 1024; combinacao++) {
    int somaHora = 0;
    int somaMinuto = 0;
    int azuis = 0;
    for (int i = 0; i < QUANTIDADE; i++) {
      int funcao = (combinacao >> (2 * i)) & 3;
      if (funcao & HORA) somaHora += VALORES[i];
      if (funcao & MINUTO) somaMinuto += VALORES[i];
      if (funcao == AMBOS) azuis++;
    }
    if (somaHora == horaAlvo && somaMinuto == minutoAlvo && azuis < menosAzuis) {
      menosAzuis = azuis;
      for (int i = 0; i < QUANTIDADE; i++) {
        resultado[i] = static_cast<Funcao>((combinacao >> (2 * i)) & 3);
      }
    }
  }
}

// ---------- Desenho na tela ----------

uint16_t corDaFuncao(uint8_t funcao) {
  uint16_t vermelho = TROCAR_VERMELHO_AZUL ? ILI9341_BLUE : ILI9341_RED;
  uint16_t azul = TROCAR_VERMELHO_AZUL ? ILI9341_RED : ILI9341_BLUE;
  switch (funcao) {
    case HORA: return vermelho;
    case MINUTO: return ILI9341_GREEN;
    case AMBOS: return azul;
    default: return ILI9341_WHITE;
  }
}

void desenharQuadrado(int i, uint8_t funcao) {
  int x = LAYOUT[i][0] * UNIDADE + ESPACO;
  int y = LAYOUT[i][1] * UNIDADE + MARGEM_TOPO + ESPACO;
  int lado = LAYOUT[i][2] * UNIDADE - 2 * ESPACO;
  tft.fillRect(x, y, lado, lado, corDaFuncao(funcao));
}

void mostrarMensagem(const char* linha1, const char* linha2) {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(10, 90);
  tft.print(linha1);
  tft.setCursor(10, 120);
  tft.print(linha2);
}

void atualizarRelogio(const struct tm& agora) {
  Funcao funcoes[QUANTIDADE];
  calcularFuncoes(agora.tm_hour, agora.tm_min, funcoes);
  for (int i = 0; i < QUANTIDADE; i++) {
    if (naTela[i] != funcoes[i]) {
      desenharQuadrado(i, funcoes[i]);
      naTela[i] = funcoes[i];
    }
  }

  char texto[16];
  snprintf(texto, sizeof(texto), "%02d:%02d", agora.tm_hour, agora.tm_min);
  Serial.printf("Hora: %s\n", texto);
  if (MOSTRAR_HORA_DIGITAL) {
    tft.setTextColor(ILI9341_WHITE, ILI9341_BLACK);  // o fundo apaga o texto anterior
    tft.setTextSize(2);
    tft.setCursor(130, 222);
    tft.print(texto);
  }
}

// ---------- Wi-Fi e hora da internet ----------

void conectarWiFi() {
  mostrarMensagem("Conectando ao Wi-Fi...", "");
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_NOME, WIFI_SENHA);

  unsigned long inicio = millis();
  bool avisou = false;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    if (!avisou && millis() - inicio > 30000) {
      mostrarMensagem("Sem Wi-Fi. Confira nome,", "senha e rede de 2,4 GHz");
      Serial.println("Wi-Fi nao conectou: confira nome, senha e rede de 2,4 GHz");
      avisou = true;
    }
  }
  Serial.println("Wi-Fi conectado");
}

void sincronizarHora() {
  mostrarMensagem("Buscando a hora...", "");
  configTzTime(FUSO_HORARIO, "a.st1.ntp.br", "pool.ntp.org");
  struct tm agora;
  while (!getLocalTime(&agora, 1000)) {
    Serial.println("Aguardando a hora da internet...");
  }
  Serial.println("Hora sincronizada");
}

// ---------- Toque, acentos e recados (abas separadas) ----------

#include "texto_cp437.h"
#include "toque.h"
#include "recados.h"

// Envelope no canto superior direito, por cima do quadrado de valor 5
const int ENVELOPE_X = 274;
const int ENVELOPE_Y = 30;
const int ENVELOPE_L = 36;
const int ENVELOPE_A = 26;
// Area onde o toque abre o recado (maior que o envelope, o toque e impreciso)
const int AREA_TOQUE_X_MIN = 230;
const int AREA_TOQUE_Y_MAX = 90;

enum Estado : uint8_t { RELOGIO, LENDO_RECADO };
Estado estado = RELOGIO;
unsigned long inicioLeitura = 0;
unsigned long ultimoRelogio = 0;
unsigned long ultimoTelegram = 0;
unsigned long ultimoPisca = 0;
bool piscaAceso = false;

void acenderLed(bool aceso) {
  // Rosa: vermelho + azul. O LED acende com nivel baixo.
  digitalWrite(PINO_LED_VERMELHO, aceso ? LOW : HIGH);
  digitalWrite(PINO_LED_AZUL, aceso ? LOW : HIGH);
  digitalWrite(PINO_LED_VERDE, HIGH);
}

void desenharEnvelope(bool aceso) {
  uint16_t cor = aceso ? ILI9341_RED : ILI9341_PINK;
  int x = ENVELOPE_X, y = ENVELOPE_Y, l = ENVELOPE_L, a = ENVELOPE_A;
  tft.fillRect(x, y, l, a, cor);
  tft.drawRect(x, y, l, a, ILI9341_BLACK);
  tft.drawLine(x, y, x + l / 2, y + a / 2, ILI9341_BLACK);  // aba do envelope
  tft.drawLine(x + l - 1, y, x + l / 2, y + a / 2, ILI9341_BLACK);
  if (quantidadeFila > 1) {
    // Bolinha com a quantidade de recados
    tft.fillCircle(x + l + 1, y, 8, ILI9341_BLACK);
    tft.drawChar(x + l - 1, y - 3, '0' + quantidadeFila, ILI9341_WHITE, ILI9341_BLACK, 1);
  }
}

void voltarAoRelogio() {
  estado = RELOGIO;
  tft.fillScreen(ILI9341_BLACK);
  for (int i = 0; i < QUANTIDADE; i++) naTela[i] = 255;  // forca redesenhar tudo
  ultimoMinuto = -1;
  ultimoRelogio = 0;
  ultimoPisca = 0;
  if (quantidadeFila == 0) acenderLed(false);
}

void abrirRecado() {
  estado = LENDO_RECADO;
  inicioLeitura = millis();
  acenderLed(false);

  const uint16_t FUNDO = ILI9341_BLACK;
  tft.fillScreen(FUNDO);
  String titulo = paraCP437(String("Recado de ") + NOME_REMETENTE);
  escreverQuebrado(titulo, 10, 8, 300, 2, true, ILI9341_PINK, FUNDO);
  tft.drawFastHLine(10, 30, 300, ILI9341_PINK);

  // Area do texto: de y = 40 ate y = 222. Se nao couber no tamanho 2, usa o 1.
  String texto = paraCP437(fila[0]);
  uint8_t tamanho = 2;
  if (escreverQuebrado(texto, 10, 40, 300, 2, false, ILI9341_WHITE, FUNDO) > 182) tamanho = 1;
  escreverQuebrado(texto, 10, 40, 300, tamanho, true, ILI9341_WHITE, FUNDO);

  String rodape = paraCP437(quantidadeFila > 1 ? "Toque para o próximo recado" : "Toque para fechar");
  escreverQuebrado(rodape, 10, 229, 300, 1, true, ILI9341_DARKGREY, FUNDO);
}

void fecharRecado() {
  voltarAoRelogio();             // desenha o relogio antes, para a tela responder rapido
  marcarPrimeiroComoLido();      // depois avisa no Telegram (leva ~1 s)
}

// ---------- Programa principal ----------

void setup() {
  Serial.begin(115200);

  // Apaga o LED colorido da parte de tras (ele acende com nivel baixo)
  pinMode(PINO_LED_VERMELHO, OUTPUT);
  pinMode(PINO_LED_VERDE, OUTPUT);
  pinMode(PINO_LED_AZUL, OUTPUT);
  acenderLed(false);

  pinMode(PINO_LUZ_TELA, OUTPUT);
  digitalWrite(PINO_LUZ_TELA, HIGH);

  SPI.begin(14, 12, 13, 15);  // SCK, MISO, MOSI, CS
  tft.begin(20000000);
  tft.setRotation(ROTACAO_TELA);
  if (TELA_DEITADA_DE_FABRICA) {
    // Nesta versao a tela ja e deitada de fabrica e usa cores na ordem RGB.
    // Reescreve a orientacao: 0x40 = espelha colunas (rotacao 1), 0x80 = espelha linhas (rotacao 3)
    uint8_t madctl = (ROTACAO_TELA == 3) ? 0x80 : 0x40;
    tft.sendCommand(ILI9341_MADCTL, &madctl, 1);
  }
  tft.invertDisplay(INVERTER_CORES);
  tft.cp437(true);  // tabela de caracteres com acentos

  iniciarToque();
  iniciarRecados();

  conectarWiFi();
  sincronizarHora();
  voltarAoRelogio();

  String aviso = "🕰️ Relógio ligado!";
  if (quantidadeFila > 0) aviso += " Recados esperando: " + String(quantidadeFila);
  responder(aviso);
}

void loop() {
  unsigned long agoraMs = millis();
  int toqueX, toqueY;
  bool tocou = toqueNovo(toqueX, toqueY);
  if (tocou) Serial.printf("Toque em x=%d y=%d\n", toqueX, toqueY);

  if (estado == LENDO_RECADO) {
    if (tocou || agoraMs - inicioLeitura >= TEMPO_RECADO_MS) fecharRecado();
    delay(20);
    return;
  }

  // Estado RELOGIO
  if (tocou && quantidadeFila > 0 && toqueX >= AREA_TOQUE_X_MIN && toqueY <= AREA_TOQUE_Y_MAX) {
    abrirRecado();
    return;
  }

  if (ultimoRelogio == 0 || agoraMs - ultimoRelogio >= 1000) {
    ultimoRelogio = agoraMs;
    struct tm agora;
    if (getLocalTime(&agora, 10) && agora.tm_min != ultimoMinuto) {
      ultimoMinuto = agora.tm_min;
      atualizarRelogio(agora);  // pode apagar o envelope; ele volta no proximo pisca
    }
  }

  if (quantidadeFila > 0 && agoraMs - ultimoPisca >= 500) {
    ultimoPisca = agoraMs;
    piscaAceso = !piscaAceso;
    desenharEnvelope(piscaAceso);
    acenderLed(piscaAceso);
  }

  if (WiFi.status() == WL_CONNECTED && agoraMs - ultimoTelegram >= INTERVALO_TELEGRAM_MS) {
    if (verificarTelegram()) {
      ultimoPisca = 0;  // mostra o envelope na hora
    }
    ultimoTelegram = millis();
  }

  delay(20);
}
