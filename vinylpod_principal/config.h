// =====================================================================
//  VINYL POD - PLACA PRINCIPAL (Waveshare ESP32-S3-LCD-1.9)
//
//  Wi-Fi, Spotify, fuso e ajustes da roda são configurados PELO CELULAR:
//  na primeira vez o aparelho cria a rede "VinylPod-XXXX" e mostra um
//  QR code na tela. Não precisa mexer neste arquivo.
//
//  Aqui ficam só os pinos e os valores de fábrica.
// =====================================================================
#pragma once

// ---------- Opcional, para quem programa: valores já preenchidos ----------
// Se deixar vazio (""), o aparelho pede tudo pelo celular. Se preencher,
// ele já liga usando estes dados (dá para trocar depois pela página).
#define WIFI_NOME_PADRAO       ""
#define WIFI_SENHA_PADRAO      ""
#define SPOTIFY_ID_PADRAO      ""
#define SPOTIFY_SECRET_PADRAO  ""

// Endereço de retorno do Spotify. Tem que ser IGUAL ao cadastrado no app
// do Spotify (developer.spotify.com > seu app > Settings > Redirect URIs).
#define SPOTIFY_REDIRECT_PADRAO "http://127.0.0.1:8888/callback"

// Nome na rede: a página abre em http://vinylpod.local
#define NOME_NA_REDE "vinylpod"

// Fuso horário de fábrica (Brasília = UTC-3). Dá para trocar pela página.
#define FUSO_PADRAO "<-03>3"

// ---------- Pinos (mude só se ligar fios em outros pinos) ----------
// Tela 1,9" (já soldada na placa, NÃO mexa)
#define PIN_LCD_SCLK 10
#define PIN_LCD_MOSI 13
#define PIN_LCD_DC   11
#define PIN_LCD_CS   12
#define PIN_LCD_RST   9
#define PIN_LCD_BL   14

// OLED 0,91" (I2C)
#define PIN_OLED_SDA  1
#define PIN_OLED_SCL  2

// Botões touch TTP223 (pino I/O de cada plaquinha)
#define PIN_BOTAO_A  16   // Play/Pause: toque = tocar/pausar | segurar = modo noite
#define PIN_BOTAO_B  21   // Próxima: toque = próxima | 2 toques = anterior | segurar = curtir
#define PIN_BOTAO_C   7   // Menu: toque = próxima página | segurar = vinil | segurar 5 s = configurar

// Roda (motor de HD usado como sensor de giro). Precisam ser pinos com ADC1 (GPIO1 a GPIO10)
#define PIN_RODA_FASE_A 5
#define PIN_RODA_FASE_B 6

// Leitura da bateria (já existe na placa, ligado ao conector de bateria)
#define PIN_BATERIA 4

// ---------- Valores de fábrica dos ajustes (todos mudam pela página) ----------
#define BATERIA_DIVISOR_PADRAO  3.0f
#define RODA_SENSIBILIDADE_PADRAO 25
#define RODA_GRAUS_PADRAO         90
#define RODA_PASSO_VOLUME_PADRAO   2
#define RODA_CLIQUES_ACAO_PADRAO   4

#define RODA_DEBUG false   // true mostra os valores da roda no Monitor Serial
