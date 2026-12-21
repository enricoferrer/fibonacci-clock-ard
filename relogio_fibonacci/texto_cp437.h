// Texto com acentos na tela.
// A fonte da Adafruit GFX usa a tabela CP437, que tem a maioria dos acentos do
// portugues, mas nao tem ã, õ, Ã e Õ. Esses quatro viram codigos internos
// (0x10 a 0x13) e sao desenhados como a letra base com um til feito de pixels.
#pragma once

const uint8_t COD_A_TIL = 0x10;  // ã
const uint8_t COD_O_TIL = 0x11;  // õ
const uint8_t COD_A_TIL_MAI = 0x12;  // Ã
const uint8_t COD_O_TIL_MAI = 0x13;  // Õ
const uint8_t COD_CORACAO = 3;  // ♥ na CP437
const uint8_t COD_CARINHA = 1;  // ☺ na CP437

// Converte um caractere Unicode para a CP437. Devolve 0 se for para descartar.
uint8_t unicodeParaCP437(uint32_t cp) {
  if (cp == '\n') return '\n';
  if (cp < 0x20) return 0;      // controles (inclui os codigos internos)
  if (cp < 0x7F) return cp;     // ASCII normal
  switch (cp) {
    case 0xE1: return 0xA0;  // á
    case 0xE0: return 0x85;  // à
    case 0xE2: return 0x83;  // â
    case 0xE4: return 0x84;  // ä
    case 0xE3: return COD_A_TIL;  // ã
    case 0xE9: return 0x82;  // é
    case 0xE8: return 0x8A;  // è
    case 0xEA: return 0x88;  // ê
    case 0xED: return 0xA1;  // í
    case 0xF3: return 0xA2;  // ó
    case 0xF4: return 0x93;  // ô
    case 0xF5: return COD_O_TIL;  // õ
    case 0xFA: return 0xA3;  // ú
    case 0xFC: return 0x81;  // ü
    case 0xE7: return 0x87;  // ç
    case 0xF1: return 0xA4;  // ñ
    case 0xC7: return 0x80;  // Ç
    case 0xC9: return 0x90;  // É
    case 0xD1: return 0xA5;  // Ñ
    case 0xC3: return COD_A_TIL_MAI;  // Ã
    case 0xD5: return COD_O_TIL_MAI;  // Õ
    case 0xC1: case 0xC0: case 0xC2: return 'A';  // Á À Â (nao existem na CP437)
    case 0xCA: return 'E';  // Ê
    case 0xCD: return 'I';  // Í
    case 0xD3: case 0xD4: return 'O';  // Ó Ô
    case 0xDA: return 'U';  // Ú
    case 0xAA: return 0xA6;  // ª
    case 0xBA: return 0xA7;  // º
    case 0xB0: return 0xF8;  // °
    case 0x2764: case 0x2665: case 0x2763:  // ❤ ♥ ❣
    case 0x1F5A4: case 0x1F90D: case 0x1F90E: case 0x1F9E1:  // 🖤 🤍 🤎 🧡
    case 0x1F60D: case 0x1F618: case 0x1F970:  // 😍 😘 🥰
      return COD_CORACAO;
    case 0x263A: case 0x1F642: case 0x1F60A: case 0x1F600: case 0x1F601:
    case 0x1F603: case 0x1F604: case 0x1F606: case 0x1F609: case 0x1F917:
      return COD_CARINHA;  // ☺ 🙂 😊 😀 😁 😃 😄 😆 😉 🤗
  }
  if (cp >= 0x1F493 && cp <= 0x1F49F) return COD_CORACAO;  // 💓 a 💟 (coracoes)
  return 0;  // outros emojis e simbolos: descarta
}

// Converte um texto UTF-8 (como vem do Telegram) para CP437.
String paraCP437(const String& utf8) {
  String saida;
  saida.reserve(utf8.length());
  int n = utf8.length();
  int i = 0;
  while (i < n) {
    uint8_t b = utf8[i];
    uint32_t cp;
    int extras;
    if (b < 0x80) { cp = b; extras = 0; }
    else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; extras = 1; }
    else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; extras = 2; }
    else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; extras = 3; }
    else { i++; continue; }  // byte invalido
    if (i + extras >= n) break;  // texto cortado no meio de um caractere
    for (int k = 1; k <= extras; k++) {
      cp = (cp << 6) | (utf8[i + k] & 0x3F);
    }
    i += 1 + extras;
    uint8_t c = unicodeParaCP437(cp);
    if (c) saida += (char)c;
  }
  return saida;
}

// Til de 5 x 2 pixels (na escala do texto)
void desenharTil(int x, int y, uint8_t tam, uint16_t cor) {
  const char* linhas[2] = {".XX.X", "X.XX."};
  for (int l = 0; l < 2; l++) {
    for (int c = 0; c < 5; c++) {
      if (linhas[l][c] == 'X') tft.fillRect(x + c * tam, y + l * tam, tam, tam, cor);
    }
  }
}

void desenharCaractere(int x, int y, uint8_t c, uint8_t tam, uint16_t cor, uint16_t fundo) {
  if (c >= COD_A_TIL && c <= COD_O_TIL_MAI) {
    const char base[4] = {'a', 'o', 'A', 'O'};
    tft.drawChar(x, y, base[c - COD_A_TIL], cor, fundo, tam);
    bool maiuscula = c >= COD_A_TIL_MAI;
    // minusculas tem 2 linhas livres no topo; maiusculas usam o espaco entre linhas
    desenharTil(x, maiuscula ? y - 2 * tam : y, tam, cor);
  } else {
    tft.drawChar(x, y, c, cor, fundo, tam);
  }
}

// Escreve o texto (ja em CP437) quebrando as linhas entre palavras.
// Com desenhar = false so calcula. Devolve a altura usada em pixels.
int escreverQuebrado(const String& t, int x0, int y0, int largura, uint8_t tam,
                     bool desenhar, uint16_t cor, uint16_t fundo) {
  int porLinha = largura / (6 * tam);
  int alturaLinha = 10 * tam;  // 8 da letra + 2 de espaco (onde cabe o til de Ã/Õ)
  int linha = 0;
  int col = 0;
  int n = t.length();
  int i = 0;
  while (i < n) {
    char c = t[i];
    if (c == '\n') { linha++; col = 0; i++; continue; }
    if (c == ' ') {
      if (col > 0) col++;
      if (col >= porLinha) { linha++; col = 0; }
      i++;
      continue;
    }
    int j = i;
    while (j < n && t[j] != ' ' && t[j] != '\n') j++;
    if (col > 0 && col + (j - i) > porLinha) { linha++; col = 0; }
    for (int k = i; k < j; k++) {
      if (col >= porLinha) { linha++; col = 0; }  // palavra maior que a linha
      if (desenhar) {
        desenharCaractere(x0 + col * 6 * tam, y0 + linha * alturaLinha, (uint8_t)t[k], tam, cor, fundo);
      }
      col++;
    }
    i = j;
  }
  return (linha + 1) * alturaLinha;
}
