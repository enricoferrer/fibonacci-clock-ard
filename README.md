# fibonacci-clock-ard

Relógio Fibonacci para a placa **ESP32-2432S028R** ("Cheap Yellow Display", tela de 2,8"). A hora vem da internet por Wi-Fi, e dá para mandar **recados pelo Telegram** que aparecem na tela.

## Pastas

| Pasta | Conteúdo |
|---|---|
| `teste_tela/` | Teste das cores da tela. Rode primeiro. |
| `teste_toque/` | Calibração do toque. Rode antes do relógio. |
| `relogio_fibonacci/` | O relógio com os recados. |

## Bibliotecas

Instale pela Arduino IDE (**Tools → Manage Libraries**):

- Plataforma **esp32 by Espressif Systems**
- **Adafruit ILI9341**, com a dependência Adafruit GFX
- **XPT2046_Touchscreen**, de Paul Stoffregen
- **UniversalTelegramBot**, de Brian Lough
- **ArduinoJson**, de Benoit Blanchon

## Como usar

Na Arduino IDE, escolha a placa **ESP32 Dev Module** e a porta da placa. Se o upload parar em `Connecting...`, segure o botão **BOOT** até começar a gravar. No final, aperte **RST**.

1. **Teste da tela:** grave `teste_tela/teste_tela.ino` e anote em qual modo (A ou B) as cores ficam certas.
   - Na versão USB-C da placa (escrito **TPM408-2.8**), o relógio já corrige a tela com `TELA_DEITADA_DE_FABRICA = true` e `INVERTER_CORES = false`.
2. **Teste do toque:** grave `teste_toque/teste_toque.ino`.
   - Toque no centro dos 4 alvos que aparecerem, um de cada vez.
   - A tela e o Monitor Serial (115200) mostram 5 linhas `TOQUE_...`. Copie essas linhas para o bloco **CONFIGURACAO** do relógio.
   - Depois de calibrar, toque na tela para conferir: o ponto deve aparecer embaixo do dedo.
3. **Bot do Telegram:** veja a seção abaixo.
4. **Relógio:** abra `relogio_fibonacci/relogio_fibonacci.ino`.
   - Crie o `config_wifi.h` e o `config_telegram.h` a partir dos arquivos `.exemplo.h`.
   - Confira o bloco **CONFIGURACAO** e grave na placa.

## Criando o bot do Telegram

1. No Telegram, abra uma conversa com **@BotFather**, mande `/newbot` e escolha um nome e um usuário para o bot. O usuário precisa terminar em `bot`.
2. O BotFather responde com um **token**, parecido com `1234567890:AAH...`. Guarde ele.
3. Abra uma conversa com o seu bot novo e mande `/start`.
4. Descubra o seu **chat ID**: abra uma conversa com **@userinfobot**, que responde com o seu `Id`.
5. Copie `relogio_fibonacci/config_telegram.exemplo.h` como `config_telegram.h` e preencha:
   - `TELEGRAM_TOKEN`: o token do passo 2
   - `TELEGRAM_CHAT_ID_AUTORIZADO`: o ID do passo 4
   - `NOME_REMETENTE`: o nome que aparece no título do recado

## Como funcionam os recados

- Tudo o que você escrever para o bot vira um recado. A placa busca recados novos a cada 5 segundos e responde **📬 Entregue**.
- Quando há recado, aparece um **envelope piscando** no canto superior direito e o LED de trás pisca em rosa. Se houver mais de um, o envelope mostra quantos são.
- Tocar no envelope mostra o recado por **15 segundos**, ou até um novo toque. Depois o bot responde **❤️ Lida às HH:MM**.
- Cabem até **5 recados** na fila, mostrados do mais antigo para o mais novo. Cada recado pode ter até 300 bytes. Letras com acento contam 2.
- Os recados ficam salvos na memória da placa. Se ela desligar antes de alguém ler, o envelope continua lá quando ela ligar de novo.
- Acentos funcionam, inclusive ã e õ. ❤️ e os outros corações viram ♥, e as carinhas sorrindo viram ☺. Os outros emojis são removidos.
- Mensagens de qualquer outra conta são ignoradas.
- `/status` responde a hora do relógio e quantos recados estão esperando.
- Quando a placa liga, o bot avisa: **🕰️ Relógio ligado!**

## Wi-Fi, Telegram e Git

Os arquivos `relogio_fibonacci/config_wifi.h` e `relogio_fibonacci/config_telegram.h` estão no `.gitignore`. Assim a senha do Wi-Fi e o token do bot não vão para o Git. Em um clone novo, copie os arquivos `.exemplo.h` e preencha os dados.

Se o token vazar, qualquer pessoa pode usar o bot. Nesse caso, gere um token novo no @BotFather com `/revoke`.
