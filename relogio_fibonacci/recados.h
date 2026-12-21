// Recados pelo Telegram: fila de recados, memoria permanente e conversa com o bot.
#pragma once

WiFiClientSecure clienteSeguro;
UniversalTelegramBot bot(TELEGRAM_TOKEN, clienteSeguro);
Preferences memoria;

String fila[MAX_RECADOS];  // fila[0] e o recado mais antigo
int quantidadeFila = 0;

String chaveRecado(int i) {
  return "r" + String(i);
}

// Grava a fila na memoria flash (sobrevive a desligar a placa)
void salvarFila() {
  memoria.putInt("qtd", quantidadeFila);
  for (int i = 0; i < MAX_RECADOS; i++) {
    String chave = chaveRecado(i);
    if (i < quantidadeFila) {
      memoria.putString(chave.c_str(), fila[i]);
    } else if (memoria.isKey(chave.c_str())) {
      memoria.remove(chave.c_str());
    }
  }
}

void iniciarRecados() {
  memoria.begin("recados", false);
  quantidadeFila = constrain(memoria.getInt("qtd", 0), 0, MAX_RECADOS);
  for (int i = 0; i < quantidadeFila; i++) {
    fila[i] = memoria.getString(chaveRecado(i).c_str(), "");
  }
  // Continua de onde parou, para nao receber de novo um recado ja recebido
  bot.last_message_received = memoria.getLong("ultimo_id", 0);
  clienteSeguro.setCACert(TELEGRAM_CERTIFICATE_ROOT);
  Serial.printf("Recados guardados na memoria: %d\n", quantidadeFila);
}

void responder(const String& texto) {
  if (WiFi.status() != WL_CONNECTED) return;
  if (!bot.sendMessage(TELEGRAM_CHAT_ID_AUTORIZADO, texto, "")) {
    Serial.println("Nao consegui responder no Telegram");
  }
}

String horaAtual() {
  struct tm agora;
  char texto[6] = "--:--";
  if (getLocalTime(&agora, 10)) strftime(texto, sizeof(texto), "%H:%M", &agora);
  return String(texto);
}

void tratarMensagem(const telegramMessage& m) {
  if (m.chat_id != String(TELEGRAM_CHAT_ID_AUTORIZADO)) {
    Serial.println("Mensagem de outra pessoa ignorada (chat " + m.chat_id + ")");
    return;
  }
  String texto = m.text;
  texto.trim();

  if (texto.length() == 0) {
    responder("Por enquanto eu só consigo mostrar texto 🙂");
  } else if (texto == "/start") {
    responder("Oi! Tudo que você escrever aqui vira um recado no relógio. "
              "Use /status para ver a hora do relógio e quantos recados estão esperando.");
  } else if (texto == "/status") {
    responder("🕰️ Relógio ligado, " + horaAtual() + ". Recados esperando: " + String(quantidadeFila));
  } else if (texto.length() > TAMANHO_MAX_RECADO) {
    responder("✂️ Esse recado é grande demais para a tela (" + String(texto.length()) +
              " de " + String(TAMANHO_MAX_RECADO) + "). Tente encurtar ou dividir em dois.");
  } else if (quantidadeFila >= MAX_RECADOS) {
    responder("📪 A caixa está cheia (" + String(MAX_RECADOS) +
              " recados não lidos). Espere ela ler algum e mande de novo.");
  } else {
    fila[quantidadeFila++] = texto;
    salvarFila();
    responder("📬 Entregue! Recados esperando: " + String(quantidadeFila));
  }
}

// Busca mensagens novas. Devolve true se chegou recado novo na fila.
bool verificarTelegram() {
  int antes = quantidadeFila;
  int novas = bot.getUpdates(bot.last_message_received + 1);
  while (novas > 0) {
    for (int i = 0; i < novas; i++) {
      tratarMensagem(bot.messages[i]);
    }
    memoria.putLong("ultimo_id", bot.last_message_received);
    novas = bot.getUpdates(bot.last_message_received + 1);
  }
  return quantidadeFila > antes;
}

// Tira o recado mais antigo da fila (depois de lido) e avisa no Telegram
void marcarPrimeiroComoLido() {
  if (quantidadeFila == 0) return;
  for (int i = 1; i < quantidadeFila; i++) fila[i - 1] = fila[i];
  quantidadeFila--;
  fila[quantidadeFila] = "";
  salvarFila();
  String aviso = "❤️ Lida às " + horaAtual();
  if (quantidadeFila > 0) aviso += ". Ainda faltam " + String(quantidadeFila);
  responder(aviso);
}
