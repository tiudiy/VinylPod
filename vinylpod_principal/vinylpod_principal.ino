// =====================================================================
//  VINYL POD - PLACA PRINCIPAL (Waveshare ESP32-S3-LCD-1.9)
//
//  É o "cérebro" do aparelho:
//   - conecta no Wi-Fi e no Spotify
//   - tela 1,9": capa, música, artista, tempo e avisos
//   - OLED 0,91": hora, Wi-Fi, bateria e página do menu
//   - lê os 3 botões touch e a roda (motor de HD)
//   - comanda a tela redonda sem fio (ESP-NOW): página do menu, dados,
//     hora certa e até a imagem da capa (a redonda não precisa de Wi-Fi)
//   - página de configuração pelo celular (Wi-Fi, Spotify, ajustes)
//
//  CONFIGURAÇÃO
//   Na primeira vez (ou segurando o botão C por 5 s) ele cria a rede
//   "VinylPod-XXXX" e mostra um QR code. Leia com a câmera do celular,
//   e a página de configuração abre sozinha.
//   Depois de configurado, a página fica em http://vinylpod.local
//
//  BOTÕES
//   A (Play/Pause)  toque = tocar/pausar        segurar = modo noite
//   B (Próxima)     toque = próxima música      2 toques = anterior   segurar = curtir
//   C (Menu)        toque = próxima página      segurar = vinil       segurar 5 s = configurar
//  RODA: muda o que a página atual mostra (volume, timer, brilho...)
//
//  Bibliotecas: LovyanGFX (lovyan03), ArduinoJson 7 (Benoit Blanchon), U8g2 (oliver)
//  Placa: "ESP32S3 Dev Module", USB CDC On Boot "Enabled", Flash "16MB",
//  PSRAM "OPI PSRAM", Partition "16M Flash (3MB APP/9.9MB FATFS)"
// =====================================================================
#include <WiFi.h>
#include <esp_now.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <base64.h>
#include <U8g2lib.h>
#include <time.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"
#include "pagina_web.h"

#define VERSAO "2.3"
const char *ESCOPOS = "user-read-playback-state user-modify-playback-state user-read-currently-playing user-library-modify";

// ---------------------------------------------------------------------
//  Tela 1,9" (ST7789, 170x320)
// ---------------------------------------------------------------------
class TelaRetangular : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
public:
  TelaRetangular() {
    auto b = _bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.pin_sclk = PIN_LCD_SCLK;
    b.pin_mosi = PIN_LCD_MOSI;
    b.pin_miso = -1;
    b.pin_dc = PIN_LCD_DC;
    _bus.config(b);
    _panel.setBus(&_bus);

    auto p = _panel.config();
    p.pin_cs = PIN_LCD_CS;
    p.pin_rst = PIN_LCD_RST;
    p.pin_busy = -1;
    p.panel_width = 170;
    p.panel_height = 320;
    p.memory_width = 240;
    p.memory_height = 320;
    p.offset_x = 35;
    p.offset_y = 0;
    p.invert = true;
    p.rgb_order = false;
    p.readable = false;
    _panel.config(p);

    auto l = _light.config();
    l.pin_bl = PIN_LCD_BL;
    l.invert = false;
    l.freq = 12000;
    l.pwm_channel = 7;
    _light.config(l);
    _panel.setLight(&_light);
    setPanel(&_panel);
  }
};

TelaRetangular tela;
LGFX_Sprite painel(&tela);
LGFX_Sprite selo;   // capa em 120x120 que vai para a tela redonda
U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, PIN_OLED_SCL, PIN_OLED_SDA);
Preferences memoria;
WebServer servidor(80);
DNSServer dns;

// =====================================================================
//  TEMAS: cores e disposição da tela grande. A tela redonda tem a mesma
//  lista (vinil, CD, vitrola, vinil colorido, anel high-tech).
//  Troca: página Sistema + roda, ou na página de configuração.
// =====================================================================
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
enum Disposicao { D_SIMPLES, D_MOLDURA, D_TECH, D_ARREDONDADO };
struct Tema {
  const char *nome;
  uint16_t fundo, texto, sec, dest, trilha, apagado, alerta;
  Disposicao disp;
};
const Tema TEMAS[] = {
  {"Escuro",    rgb(8, 8, 10),     rgb(255, 255, 255), rgb(155, 155, 155), rgb(30, 215, 96),  rgb(56, 60, 64),  rgb(64, 64, 64),   TFT_ORANGE,         D_SIMPLES},
  {"Claro",     rgb(242, 242, 238), rgb(25, 25, 30),   rgb(105, 105, 115), rgb(0, 110, 240),  rgb(212, 212, 218), rgb(190, 190, 196), rgb(220, 90, 0),  D_SIMPLES},
  {"Vintage",   rgb(43, 30, 22),   rgb(245, 230, 200), rgb(190, 160, 120), rgb(230, 160, 60), rgb(84, 62, 46),  rgb(100, 80, 60),  rgb(240, 110, 70),  D_MOLDURA},
  {"Divertido", rgb(60, 20, 110),  rgb(255, 255, 255), rgb(205, 175, 255), rgb(255, 214, 0),  rgb(96, 50, 150), rgb(110, 70, 160), rgb(255, 80, 140),  D_ARREDONDADO},
  {"High-tech", rgb(2, 6, 12),     rgb(200, 255, 255), rgb(60, 150, 170),  rgb(0, 240, 255),  rgb(10, 40, 55),  rgb(20, 60, 75),   rgb(255, 40, 80),   D_TECH},
};
const int TOTAL_TEMAS = sizeof(TEMAS) / sizeof(TEMAS[0]);
int temaAtual = 0;
#define TM TEMAS[temaAtual]   // tema em uso
#define COR_FUNDO TM.fundo
#define COR_TEXTO TM.texto
#define COR_CINZA TM.sec
#define COR_VERDE TM.dest

// ---------------------------------------------------------------------
//  Configuração (guardada na memória da placa, muda pela página web)
// ---------------------------------------------------------------------
struct Config {
  String ssid, senha, clientId, clientSecret, redirect, fuso;
  int sens, graus, passoVol, cliquesAcao, tema;
  bool inverter;
  float divBat;
} cfg;

// ---------------------------------------------------------------------
//  Estado
// ---------------------------------------------------------------------
struct Musica {
  String id, titulo, artista, album, capaUrl, aparelho;
  int capaLargura = 300;
  bool tocando = false, temMusica = false, aleatorio = false;
  int repetir = 0;  // 0 não, 1 playlist, 2 música
  uint32_t duracaoMs = 0;
  int volume = -1;
} musica;

uint32_t progressoBaseMs = 0, momentoLeitura = 0;
String accessToken, refreshToken;
uint32_t tokenValidoAte = 0;
bool spotifyOk = false;
String spotifyErro;
String capaDesenhada;
String filaTitulo, filaArtista;

bool modoConfig = false;           // true = rede própria "VinylPod-XXXX" ligada
String apNome, apSenha;
uint32_t reiniciarEm = 0;          // millis() para reiniciar (0 = não)
bool telaAvisoSpotify = false;     // a tela grande está mostrando "falta o Spotify"
uint32_t pareandoAte = 0;          // enquanto > millis(), avisa a tela redonda para parear
uint32_t discoVistoEm = 0;         // última mensagem recebida da tela redonda

// Menu da tela redonda
enum Pagina { P_VINIL, P_VOLUME, P_FILA, P_RELOGIO, P_TIMER, P_MODOS, P_SISTEMA, TOTAL_PAGINAS };
const char *NOMES_PAGINAS[] = {"VINIL", "VOLUME", "A SEGUIR", "RELOGIO", "TIMER", "MODOS", "SISTEMA"};
int pagina = P_VINIL;

// Comandos (dos botões e da roda), executados no loop
enum Comando { NADA, ALTERNAR, PROXIMA, ANTERIOR, CURTIR, ALT_ALEATORIO, ALT_REPETIR };
Comando comandoPendente = NADA;

volatile int cliquesRoda = 0;
volatile int cliquesTotal = 0;     // só para mostrar na página de ajustes
volatile float forcaRoda = 0;      // idem
bool volumePendente = false;
uint32_t ultimoGiro = 0;
int brilho = 200;
bool modoNoite = false;
uint32_t timerFim = 0;          // millis() em que o timer acaba (0 = desligado)
String aviso;                   // mensagem curta na tela grande
uint32_t avisoAte = 0;

struct Botao {
  int pino;
  bool apertado = false, longo = false, muitoLongo = false;
  uint32_t inicio = 0, ultimoToque = 0;
  int toques = 0;
};
Botao botaoA{PIN_BOTAO_A}, botaoB{PIN_BOTAO_B}, botaoC{PIN_BOTAO_C};

// Funções usadas antes de aparecerem no arquivo
uint32_t progressoAtual();
int pedidoSpotify(const char *metodo, const String &caminho, String *resposta);
void desenhaOled();
void desenhaPainel();
void enviaPagina();
void mostraAviso(const String &txt);
void paraDisco(const String &msg);
void enviaSelo();
void telaFaltaSpotify();
void aplicaTema(int n);

// =====================================================================
//  CONFIGURAÇÃO GUARDADA
// =====================================================================
void carregaConfig() {
  cfg.ssid = memoria.getString("ssid", WIFI_NOME_PADRAO);
  cfg.senha = memoria.getString("senha", WIFI_SENHA_PADRAO);
  cfg.clientId = memoria.getString("cid", SPOTIFY_ID_PADRAO);
  cfg.clientSecret = memoria.getString("csec", SPOTIFY_SECRET_PADRAO);
  cfg.redirect = memoria.getString("redir", SPOTIFY_REDIRECT_PADRAO);
  cfg.fuso = memoria.getString("fuso", FUSO_PADRAO);
  cfg.sens = memoria.getInt("sens", RODA_SENSIBILIDADE_PADRAO);
  cfg.graus = memoria.getInt("graus", RODA_GRAUS_PADRAO);
  cfg.passoVol = memoria.getInt("passo", RODA_PASSO_VOLUME_PADRAO);
  cfg.cliquesAcao = memoria.getInt("acao", RODA_CLIQUES_ACAO_PADRAO);
  cfg.inverter = memoria.getBool("inv", false);
  cfg.divBat = memoria.getFloat("divbat", BATERIA_DIVISOR_PADRAO);
  cfg.tema = memoria.getInt("tema", 0);
  temaAtual = constrain(cfg.tema, 0, TOTAL_TEMAS - 1);
  refreshToken = memoria.getString("refresh", "");
}

// =====================================================================
//  RODA (motor de HD usado como gerador)
//  Quando você gira o prato, cada bobina gera uma onda. Lendo 2 fases
//  dá para calcular o ângulo e saber para que lado girou.
// =====================================================================
void tarefaRoda(void *) {
  analogReadResolution(12);
  // Mede o "zero" de cada fase com o prato parado
  float zeroA = 0, zeroB = 0;
  for (int i = 0; i < 400; i++) {
    zeroA += analogRead(PIN_RODA_FASE_A);
    zeroB += analogRead(PIN_RODA_FASE_B);
    vTaskDelay(pdMS_TO_TICKS(1));
  }
  zeroA /= 400; zeroB /= 400;

  float anguloAnterior = 0, acumulado = 0, forcaMedia = 0;
  bool temAngulo = false;
  uint32_t ultimoDebug = 0;
  for (;;) {
    float a = analogRead(PIN_RODA_FASE_A) - zeroA;
    float b = analogRead(PIN_RODA_FASE_B) - zeroB;
    // Transforma 2 fases (120 graus de diferença) em seno e cosseno
    float alfa = a;
    float beta = (a + 2.0f * b) / 1.7320508f;
    float forca = sqrtf(alfa * alfa + beta * beta);
    forcaMedia = forcaMedia * 0.95f + forca * 0.05f;
    forcaRoda = forcaMedia;

    if (forca > cfg.sens) {
      float ang = atan2f(beta, alfa) * 57.29578f;  // em graus
      if (temAngulo) {
        float d = ang - anguloAnterior;
        if (d > 180) d -= 360;
        if (d < -180) d += 360;
        acumulado += cfg.inverter ? -d : d;
        while (acumulado >= cfg.graus) { cliquesRoda = cliquesRoda + 1; cliquesTotal = cliquesTotal + 1; acumulado -= cfg.graus; }
        while (acumulado <= -cfg.graus) { cliquesRoda = cliquesRoda - 1; cliquesTotal = cliquesTotal - 1; acumulado += cfg.graus; }
      }
      anguloAnterior = ang;
      temAngulo = true;
    } else {
      temAngulo = false;
      acumulado *= 0.98f;
      // Corrige o "zero" bem devagar enquanto o prato está parado
      zeroA += a * 0.001f;
      zeroB += b * 0.001f;
    }
    if (RODA_DEBUG && millis() - ultimoDebug > 100) {
      ultimoDebug = millis();
      Serial.printf("[Roda] a=%6.1f b=%6.1f forca=%6.1f cliques=%d\n", a, b, forca, cliquesTotal);
    }
    vTaskDelay(pdMS_TO_TICKS(1));  // ~1000 leituras por segundo
  }
}

uint32_t timerRestante() {
  if (!timerFim) return 0;
  int32_t r = (int32_t)(timerFim - millis());
  return r > 0 ? r / 1000 : 0;
}

// Usa os cliques da roda conforme a página do menu
void trataRoda() {
  int n = cliquesRoda;
  if (n == 0) return;
  cliquesRoda = cliquesRoda - n;
  if (modoConfig) return;
  ultimoGiro = millis();
  static int soma = 0;
  static uint32_t ultimaAcao = 0;
  switch (pagina) {
    case P_VINIL:
    case P_VOLUME:
      if (musica.volume < 0) musica.volume = 50;
      musica.volume = constrain(musica.volume + n * cfg.passoVol, 0, 100);
      volumePendente = true;
      paraDisco("V," + String(musica.volume));
      break;
    case P_FILA:
    case P_MODOS:
    case P_SISTEMA:
      soma += n;
      if (abs(soma) >= cfg.cliquesAcao && millis() - ultimaAcao > 800) {
        if (pagina == P_FILA) comandoPendente = soma > 0 ? PROXIMA : ANTERIOR;
        else if (pagina == P_MODOS) comandoPendente = soma > 0 ? ALT_ALEATORIO : ALT_REPETIR;
        else aplicaTema((temaAtual + (soma > 0 ? 1 : TOTAL_TEMAS - 1)) % TOTAL_TEMAS);
        ultimaAcao = millis();
        soma = 0;
      }
      break;
    case P_RELOGIO:
      brilho = constrain(brilho + n * 10, 20, 255);
      tela.setBrightness(brilho);
      oled.setContrast(brilho);
      break;
    case P_TIMER: {
      int minutos = (timerRestante() + 59) / 60;
      minutos = constrain((minutos / 5) * 5 + n * 5, 0, 120);
      timerFim = minutos ? millis() + minutos * 60000UL : 0;
      paraDisco("Z," + String(timerRestante()));
      break;
    }
    default: break;
  }
  desenhaOled();
}

// =====================================================================
//  SPOTIFY
// =====================================================================
uint32_t progressoAtual() {
  if (!musica.tocando) return progressoBaseMs;
  uint32_t p = progressoBaseMs + (millis() - momentoLeitura);
  return min(p, musica.duracaoMs);
}

String codificaUrl(const String &s) {
  String r;
  const char *hex = "0123456789ABCDEF";
  for (int i = 0; i < (int)s.length(); i++) {
    uint8_t c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') r += (char)c;
    else { r += '%'; r += hex[c >> 4]; r += hex[c & 15]; }
  }
  return r;
}

String urlLoginSpotify() {
  return "https://accounts.spotify.com/authorize?response_type=code&client_id=" + codificaUrl(cfg.clientId) +
         "&scope=" + codificaUrl(ESCOPOS) + "&redirect_uri=" + codificaUrl(cfg.redirect) + "&show_dialog=true";
}

// Faz um POST no endereço de tokens do Spotify. Devolve "" se deu certo, ou a mensagem de erro.
String pedidoToken(const String &corpo) {
  if (cfg.clientId.isEmpty() || cfg.clientSecret.isEmpty()) return "Falta o Client ID ou o Client secret";
  WiFiClientSecure cliente;
  cliente.setInsecure();  // simplifica: não confere o certificado
  HTTPClient http;
  http.begin(cliente, "https://accounts.spotify.com/api/token");
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  http.addHeader("Authorization", "Basic " + base64::encode(cfg.clientId + ":" + cfg.clientSecret));
  int codigo = http.POST(corpo);
  String resposta = http.getString();
  http.end();
  JsonDocument doc;
  deserializeJson(doc, resposta);
  if (codigo != 200) {
    Serial.printf("[Spotify] token: %d %s\n", codigo, resposta.c_str());
    String erro = doc["error_description"] | "";
    if (erro.isEmpty()) erro = doc["error"] | "";
    if (codigo == 400 && erro.indexOf("redirect") >= 0) return "O Redirect URI cadastrado no Spotify é diferente: " + cfg.redirect;
    if (codigo == 400 && erro.indexOf("code") >= 0) return "Código vencido ou já usado. Entre no Spotify de novo.";
    if (codigo == 401 || erro.indexOf("client") >= 0) return "Client ID ou Client secret errado";
    return "Spotify respondeu " + String(codigo) + (erro.length() ? ": " + erro : "");
  }
  accessToken = doc["access_token"].as<String>();
  int validade = doc["expires_in"] | 3600;
  tokenValidoAte = millis() + (validade - 120) * 1000UL;
  // Às vezes o Spotify manda um refresh token novo: guardamos na memória
  if (doc["refresh_token"].is<const char *>()) {
    refreshToken = doc["refresh_token"].as<String>();
    memoria.putString("refresh", refreshToken);
  }
  return "";
}

bool renovaToken() {
  if (refreshToken.isEmpty()) { spotifyOk = false; return false; }
  spotifyErro = pedidoToken("grant_type=refresh_token&refresh_token=" + codificaUrl(refreshToken));
  spotifyOk = spotifyErro.isEmpty();
  if (spotifyOk) Serial.println("[Spotify] Token renovado");
  return spotifyOk;
}

// Troca o "code" do login pelo refresh token (passo 4 da página)
String trocaCodigo(const String &code) {
  String erro = pedidoToken("grant_type=authorization_code&code=" + codificaUrl(code) +
                            "&redirect_uri=" + codificaUrl(cfg.redirect));
  spotifyOk = erro.isEmpty();
  spotifyErro = erro;
  return erro;
}

bool garanteToken() {
  if (accessToken.length() && (int32_t)(tokenValidoAte - millis()) > 0) return true;
  return renovaToken();
}

// Faz um pedido à API do Spotify. Devolve o código HTTP.
int pedidoSpotify(const char *metodo, const String &caminho, String *resposta) {
  if (!garanteToken()) return -1;
  for (int tentativa = 0; tentativa < 2; tentativa++) {
    WiFiClientSecure cliente;
    cliente.setInsecure();
    HTTPClient http;
    http.begin(cliente, "https://api.spotify.com/v1" + caminho);
    http.addHeader("Authorization", "Bearer " + accessToken);
    int codigo;
    if (strcmp(metodo, "GET") == 0) {
      codigo = http.GET();
    } else {
      http.addHeader("Content-Length", "0");
      codigo = http.sendRequest(metodo, (uint8_t *)nullptr, 0);
    }
    if (resposta && codigo == 200) *resposta = http.getString();
    else if (codigo >= 400) Serial.printf("[Spotify] %s %s -> %d %s\n", metodo, caminho.c_str(), codigo, http.getString().c_str());
    http.end();
    if (codigo == 401 && tentativa == 0) { accessToken = ""; if (!renovaToken()) return 401; continue; }
    return codigo;
  }
  return -1;
}

// Tira acentos e vírgulas: a tela redonda usa fontes só com letras simples
String simples(const String &s) {
  String r;
  for (int i = 0; i < (int)s.length(); i++) {
    uint8_t c = s[i];
    if (c == ',' || c == '|') { r += ' '; continue; }
    if (c < 0x80) { r += (char)c; continue; }
    if (c == 0xC3 && i + 1 < (int)s.length()) {
      uint8_t d = s[++i];
      const char *de = "\x80\x81\x82\x83\x84\x87\x88\x89\x8a\x8d\x93\x94\x95\x9a\x9c\xa0\xa1\xa2\xa3\xa4\xa7\xa8\xa9\xaa\xad\xb3\xb4\xb5\xba\xbc\xb1\x91";
      const char *para = "AAAAACEEEIOOOUUaaaaaceeeiooouunN";
      const char *p = strchr(de, d);
      if (p) r += para[p - de];
      continue;
    }
    // outros caracteres especiais: pula os bytes de continuação
    while (i + 1 < (int)s.length() && ((uint8_t)s[i + 1] & 0xC0) == 0x80) i++;
  }
  return r;
}

bool leEstadoSpotify() {
  String corpo;
  int codigo = pedidoSpotify("GET", "/me/player", &corpo);
  if (codigo == 204) { musica.temMusica = false; musica.tocando = false; return true; }
  if (codigo != 200) return false;

  JsonDocument filtro;
  filtro["is_playing"] = true;
  filtro["progress_ms"] = true;
  filtro["shuffle_state"] = true;
  filtro["repeat_state"] = true;
  filtro["device"]["volume_percent"] = true;
  filtro["device"]["name"] = true;
  filtro["item"]["id"] = true;
  filtro["item"]["name"] = true;
  filtro["item"]["duration_ms"] = true;
  filtro["item"]["artists"][0]["name"] = true;
  filtro["item"]["album"]["name"] = true;
  filtro["item"]["album"]["images"][0]["url"] = true;
  filtro["item"]["album"]["images"][0]["width"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, corpo, DeserializationOption::Filter(filtro))) return false;

  musica.aleatorio = doc["shuffle_state"] | false;
  String rep = doc["repeat_state"] | "off";
  musica.repetir = rep == "context" ? 1 : rep == "track" ? 2 : 0;
  musica.aparelho = doc["device"]["name"] | "";
  if (!volumePendente && millis() - ultimoGiro > 4000)
    musica.volume = doc["device"]["volume_percent"] | -1;

  JsonObject item = doc["item"];
  if (item.isNull()) { musica.temMusica = false; musica.tocando = false; return true; }
  musica.temMusica = true;
  musica.tocando = doc["is_playing"] | false;
  musica.id = item["id"].as<String>();
  musica.titulo = item["name"].as<String>();
  musica.album = item["album"]["name"] | "";
  musica.duracaoMs = item["duration_ms"] | 0;
  musica.artista = "";
  for (JsonObject a : item["artists"].as<JsonArray>()) {
    if (musica.artista.length()) musica.artista += ", ";
    musica.artista += a["name"].as<String>();
  }
  musica.capaUrl = "";
  for (JsonObject img : item["album"]["images"].as<JsonArray>())
    if ((int)(img["width"] | 0) == 300) { musica.capaUrl = img["url"].as<String>(); musica.capaLargura = 300; }
  if (musica.capaUrl.isEmpty() && item["album"]["images"].size() > 0) {
    musica.capaUrl = item["album"]["images"][0]["url"].as<String>();
    musica.capaLargura = item["album"]["images"][0]["width"] | 640;
  }

  progressoBaseMs = doc["progress_ms"] | 0;
  momentoLeitura = millis();
  return true;
}

// Próxima música da fila (para a página "A seguir")
void leFila() {
  String corpo;
  if (pedidoSpotify("GET", "/me/player/queue", &corpo) != 200) return;
  JsonDocument filtro;
  filtro["queue"][0]["name"] = true;
  filtro["queue"][0]["artists"][0]["name"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, corpo, DeserializationOption::Filter(filtro))) return;
  JsonArray fila = doc["queue"];
  if (fila.size() == 0) { filaTitulo = ""; filaArtista = ""; return; }
  filaTitulo = fila[0]["name"].as<String>();
  filaArtista = fila[0]["artists"][0]["name"].as<String>();
}

void executaComando(Comando c) {
  int codigo = 0;
  switch (c) {
    case ALTERNAR:
      progressoBaseMs = progressoAtual();
      momentoLeitura = millis();
      musica.tocando = !musica.tocando;
      enviaPagina();
      codigo = pedidoSpotify("PUT", musica.tocando ? "/me/player/play" : "/me/player/pause", nullptr);
      break;
    case PROXIMA:  codigo = pedidoSpotify("POST", "/me/player/next", nullptr); break;
    case ANTERIOR: codigo = pedidoSpotify("POST", "/me/player/previous", nullptr); break;
    case CURTIR:
      if (!musica.temMusica) return;
      codigo = pedidoSpotify("PUT", "/me/library?uris=spotify:track:" + musica.id, nullptr);
      if (codigo == 200 || codigo == 201 || codigo == 204) { paraDisco("K"); mostraAviso("Curtida!"); }
      break;
    case ALT_ALEATORIO:
      musica.aleatorio = !musica.aleatorio;
      codigo = pedidoSpotify("PUT", String("/me/player/shuffle?state=") + (musica.aleatorio ? "true" : "false"), nullptr);
      mostraAviso(musica.aleatorio ? "Aleatorio ligado" : "Aleatorio desligado");
      break;
    case ALT_REPETIR: {
      musica.repetir = (musica.repetir + 1) % 3;
      const char *estados[] = {"off", "context", "track"};
      const char *nomes[] = {"Repetir: nao", "Repetir: playlist", "Repetir: musica"};
      codigo = pedidoSpotify("PUT", String("/me/player/repeat?state=") + estados[musica.repetir], nullptr);
      mostraAviso(nomes[musica.repetir]);
      break;
    }
    default: return;
  }
  if (codigo == 404) mostraAviso("Abra o Spotify no celular");
  else if (codigo == 403) mostraAviso("Spotify recusou (Premium?)");
  else if (codigo == 401 || codigo == -1) mostraAviso("Conecte o Spotify de novo");
  enviaPagina();
}

// =====================================================================
//  TELA REDONDA SEM FIO (ESP-NOW)
//  Mensagens de texto curtas. A primeira letra diz o que é:
//   M página | S estado da música | X nada tocando | V volume | Q fila
//   Z timer | R aleatório/repetir | Y sistema | N modo noite | K curtiu
//   T hora certa | I número da capa atual | G modo configuração | P parear
//  A capa vai em pedaços binários: 'J', número da capa, número do pedaço,
//  e 116 pixels (232 bytes). 120x120 pixels = 125 pedaços.
//  A tela redonda responde: "O" (estou aqui) e "W,capa,pedaços" (faltou).
// =====================================================================
const uint8_t TODOS[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
const int TAM_SELO = 120, PIXELS_POR_PEDACO = 116;
const int TOTAL_PEDACOS = (TAM_SELO * TAM_SELO + PIXELS_POR_PEDACO - 1) / PIXELS_POR_PEDACO;
bool espNowPronto = false;
uint8_t idSelo = 0;           // muda a cada capa nova (0 = sem capa)
uint32_t ultimoEnvioSelo = 0;

struct Pedido { char texto[251]; };
QueueHandle_t filaPedidos;

void paraDisco(const String &msg) {
  if (!espNowPronto) return;
  esp_now_send(TODOS, (const uint8_t *)msg.c_str(), min((size_t)msg.length(), (size_t)249));
  delay(2);  // pequena pausa entre mensagens
}

void enviaPedacoSelo(int i) {
  if (!idSelo || i < 0 || i >= TOTAL_PEDACOS) return;
  uint8_t pacote[3 + PIXELS_POR_PEDACO * 2];
  int inicio = i * PIXELS_POR_PEDACO;
  int qtd = min(PIXELS_POR_PEDACO, TAM_SELO * TAM_SELO - inicio);
  pacote[0] = 'J';
  pacote[1] = idSelo;
  pacote[2] = i;
  memcpy(pacote + 3, (uint16_t *)selo.getBuffer() + inicio, qtd * 2);
  esp_now_send(TODOS, pacote, 3 + qtd * 2);
  delay(3);
}

void enviaSelo() {
  if (!idSelo) return;
  ultimoEnvioSelo = millis();
  for (int i = 0; i < TOTAL_PEDACOS; i++) enviaPedacoSelo(i);
}

// Chega da tela redonda (roda dentro do Wi-Fi: só guarda numa fila)
void recebeuDoDisco(const esp_now_recv_info_t *info, const uint8_t *dados, int tam) {
  if (tam < 1 || (dados[0] != 'O' && dados[0] != 'W')) return;
  Pedido p;
  int n = min(tam, 250);
  memcpy(p.texto, dados, n);
  p.texto[n] = 0;
  xQueueSend(filaPedidos, &p, 0);
}

void trataPedidosDoDisco() {
  Pedido p;
  while (xQueueReceive(filaPedidos, &p, 0) == pdTRUE) {
    discoVistoEm = millis();
    if (p.texto[0] != 'W') continue;
    // "W,id,*" = manda a capa toda | "W,id,3,17,90" = só esses pedaços
    String s = p.texto;
    int c1 = s.indexOf(',');
    int c2 = s.indexOf(',', c1 + 1);
    if (c1 < 0 || c2 < 0) continue;
    if (s.substring(c1 + 1, c2).toInt() != idSelo) continue;
    String resto = s.substring(c2 + 1);
    if (resto == "*") {
      if (millis() - ultimoEnvioSelo > 1500) enviaSelo();
    } else {
      int ini = 0;
      while (ini < (int)resto.length()) {
        int fim = resto.indexOf(',', ini);
        if (fim < 0) fim = resto.length();
        enviaPedacoSelo(resto.substring(ini, fim).toInt());
        ini = fim + 1;
      }
    }
  }
}

void iniciaEspNow() {
  if (esp_now_init() != ESP_OK) { Serial.println("[ESP-NOW] falhou ao iniciar"); return; }
  esp_now_register_recv_cb(recebeuDoDisco);
  esp_now_peer_info_t par = {};
  memcpy(par.peer_addr, TODOS, 6);
  par.channel = 0;          // 0 = mesmo canal do Wi-Fi atual
  par.ifidx = WIFI_IF_STA;
  par.encrypt = false;
  esp_now_add_peer(&par);
  espNowPronto = true;
  Serial.println("[ESP-NOW] pronto");
}

float bateriaVolts() { return analogReadMilliVolts(PIN_BATERIA) * cfg.divBat / 1000.0f; }
int bateriaPorcento() { return constrain((int)((bateriaVolts() - 3.3f) / (4.15f - 3.3f) * 100), 0, 100); }

String ipAtual() { return modoConfig ? WiFi.softAPIP().toString() : WiFi.localIP().toString(); }

// Manda a página atual e os dados dela (chamado a cada segundo e a cada mudança)
void enviaPagina() {
  struct tm agora;
  if (getLocalTime(&agora, 0)) {
    char h[32];
    snprintf(h, sizeof(h), "T,%d,%d,%d,%d,%d", agora.tm_hour, agora.tm_min, agora.tm_sec, agora.tm_mday, agora.tm_mon + 1);
    paraDisco(h);
  }
  if (millis() < pareandoAte) paraDisco("P");
  if (modoConfig) { paraDisco("G," + apNome + "," + apSenha); return; }
  paraDisco("M," + String(pagina));
  paraDisco("H," + String(temaAtual));
  paraDisco("N," + String(modoNoite ? 1 : 0));
  paraDisco("I," + String(idSelo));
  if (musica.temMusica) {
    char linha[48];
    snprintf(linha, sizeof(linha), "S,%d,%lu,%lu", musica.tocando ? 1 : 0,
             (unsigned long)progressoAtual(), (unsigned long)musica.duracaoMs);
    paraDisco(linha);
  } else {
    paraDisco("X");
  }
  switch (pagina) {
    case P_VOLUME:  paraDisco("V," + String(musica.volume)); break;
    case P_FILA:    paraDisco("Q," + simples(filaTitulo) + "|" + simples(filaArtista)); break;
    case P_TIMER:   paraDisco("Z," + String(timerRestante())); break;
    case P_MODOS:   paraDisco("R," + String(musica.aleatorio ? 1 : 0) + "," + String(musica.repetir)); break;
    case P_SISTEMA: paraDisco("Y," + String(bateriaPorcento()) + "," + String(WiFi.RSSI()) + "," + simples(musica.aparelho) + "," + ipAtual()); break;
    default: break;
  }
}

// =====================================================================
//  BOTÕES TOUCH (TTP223: o pino fica em 1 quando você encosta o dedo)
// =====================================================================
// Devolve: 0 nada, 1 toque, 2 dois toques, 3 segurou, 4 segurou 5 segundos
int leBotao(Botao &b, bool aceitaDuplo) {
  bool agora = digitalRead(b.pino) == HIGH;
  uint32_t t = millis();
  int evento = 0;
  if (agora && !b.apertado) { b.apertado = true; b.inicio = t; b.longo = false; b.muitoLongo = false; }
  if (agora && b.apertado && !b.longo && t - b.inicio > 700) { b.longo = true; evento = 3; }
  if (agora && b.apertado && b.longo && !b.muitoLongo && t - b.inicio > 5000) { b.muitoLongo = true; evento = 4; }
  if (!agora && b.apertado) {
    b.apertado = false;
    if (!b.longo) {
      if (aceitaDuplo) { b.toques++; b.ultimoToque = t; }
      else evento = 1;
    }
  }
  if (aceitaDuplo && b.toques > 0 && !b.apertado && t - b.ultimoToque > 350) {
    evento = b.toques >= 2 ? 2 : 1;
    b.toques = 0;
  }
  return evento;
}

void alternaModoNoite() {
  modoNoite = !modoNoite;
  tela.setBrightness(modoNoite ? 0 : brilho);
  oled.setPowerSave(modoNoite ? 1 : 0);
  enviaPagina();
}

// Reinicia direto no modo de configuração
void entraNaConfiguracao() {
  memoria.putBool("forcaCfg", true);
  tela.fillScreen(COR_FUNDO);
  tela.setFont(&fonts::efontJA_16);
  tela.setTextColor(COR_TEXTO, COR_FUNDO);
  tela.drawString("Abrindo a configuracao...", 20, 75);
  delay(500);
  ESP.restart();
}

void trataBotoes() {
  int a = leBotao(botaoA, false);
  int b = leBotao(botaoB, true);
  int c = leBotao(botaoC, false);
  if (c == 4) { entraNaConfiguracao(); return; }
  if (modoConfig) return;
  // Com as telas apagadas, qualquer toque só acende de novo
  if (modoNoite && (a || b || c)) { alternaModoNoite(); return; }
  if (a == 1) comandoPendente = ALTERNAR;
  if (a == 3) alternaModoNoite();
  if (b == 1) comandoPendente = PROXIMA;
  if (b == 2) comandoPendente = ANTERIOR;
  if (b == 3) comandoPendente = CURTIR;
  if (c == 1 || c == 3) {
    pagina = (c == 1) ? (pagina + 1) % TOTAL_PAGINAS : P_VINIL;
    if (pagina == P_FILA) leFila();
    enviaPagina();
    desenhaOled();
    desenhaPainel();
  }
}

// =====================================================================
//  TELA GRANDE (1,9")
// =====================================================================
uint8_t *bufferCapa = nullptr;
const size_t TAM_MAX_CAPA = 200 * 1024;
size_t tamCapa = 0;

uint16_t corCapa = 0;   // cor média da capa (faixa colorida no topo da tela grande)

size_t baixaImagem(const String &url, uint8_t *destino, size_t maximo) {
  WiFiClientSecure cliente;
  cliente.setInsecure();
  HTTPClient http;
  http.begin(cliente, url);
  if (http.GET() != 200) { http.end(); return 0; }
  WiFiClient *fluxo = http.getStreamPtr();
  int restante = http.getSize();  // -1 se o tamanho não vier
  size_t total = 0;
  uint32_t limite = millis() + 8000;
  while (http.connected() && (restante > 0 || restante == -1) && total < maximo && millis() < limite) {
    size_t disponivel = fluxo->available();
    if (disponivel) {
      int lidos = fluxo->readBytes(destino + total, min(disponivel, maximo - total));
      total += lidos;
      if (restante > 0) restante -= lidos;
    } else {
      delay(2);
    }
  }
  http.end();
  return total;
}

void desenhaCapa() {
  if (musica.capaUrl == capaDesenhada) return;
  capaDesenhada = musica.capaUrl;
  tamCapa = musica.capaUrl.isEmpty() ? 0 : baixaImagem(musica.capaUrl, bufferCapa, TAM_MAX_CAPA);
  if (tamCapa == 0) { idSelo = 0; corCapa = 0; return; }
  size_t tam = tamCapa;
  float largura = musica.capaLargura > 0 ? musica.capaLargura : 300;
  // Versão 120x120 para o selo do disco na tela redonda
  selo.fillSprite(TFT_BLACK);
  selo.drawJpg(bufferCapa, tam, 0, 0, TAM_SELO, TAM_SELO, 0, 0, TAM_SELO / largura);
  // Cor média da capa (o sprite guarda as cores com os bytes trocados)
  uint32_t r = 0, g = 0, b = 0;
  uint16_t *px = (uint16_t *)selo.getBuffer();
  for (int i = 0; i < TAM_SELO * TAM_SELO; i += 7) {
    uint16_t c = (px[i] >> 8) | (px[i] << 8);
    r += (c >> 11) & 31; g += (c >> 5) & 63; b += c & 31;
  }
  int n = (TAM_SELO * TAM_SELO + 6) / 7;
  corCapa = ((r / n) << 11) | ((g / n) << 5) | (b / n);
  idSelo = idSelo % 255 + 1;
  enviaSelo();
  desenhaPainel();
}

// Corta o texto (respeitando acentos) para caber na largura
String cabe(LGFX_Sprite &s, String txt, int largura) {
  if (s.textWidth(txt) <= largura) return txt;
  while (txt.length() && s.textWidth(txt + "...") > largura) {
    int i = txt.length() - 1;
    while (i > 0 && (txt[i] & 0xC0) == 0x80) i--;  // volta até o início do caractere
    txt.remove(i);
  }
  return txt + "...";
}

String mmss(uint32_t ms) {
  char b[8];
  snprintf(b, sizeof(b), "%lu:%02lu", (unsigned long)(ms / 60000), (unsigned long)((ms / 1000) % 60));
  return b;
}

void mostraAviso(const String &txt) {
  aviso = txt;
  avisoAte = millis() + 2000;
  desenhaPainel();
}

// Quebra o texto em até 2 linhas que caibam na largura
int quebra(LGFX_Sprite &s, const String &t, int largura, String &l1, String &l2) {
  if (s.textWidth(t) <= largura) { l1 = t; l2 = ""; return 1; }
  int corte = -1;
  for (int i = 0; i < (int)t.length(); i++)
    if (t[i] == ' ' && s.textWidth(t.substring(0, i)) <= largura) corte = i;
  if (corte <= 0) { l1 = cabe(s, t, largura); l2 = ""; return 1; }
  l1 = t.substring(0, corte);
  l2 = cabe(s, t.substring(corte + 1), largura);
  return 2;
}

// Selo pequeno no cabeçalho (ALEAT, REP, VOL)
int pilula(int xDireita, const String &txt, bool ligado) {
  painel.setFont(&fonts::efontJA_10);
  int w = painel.textWidth(txt) + 10, x = xDireita - w;
  uint16_t cor = ligado ? COR_VERDE : TM.apagado;
  if (TM.disp == D_ARREDONDADO) {
    painel.fillRoundRect(x, 8, w, 14, 7, ligado ? COR_VERDE : TM.trilha);
    painel.setTextColor(ligado ? COR_FUNDO : COR_CINZA);
  } else {
    painel.drawRoundRect(x, 8, w, 14, TM.disp == D_TECH ? 0 : 4, cor);
    painel.setTextColor(cor);
  }
  painel.drawString(txt, x + 5, 10);
  return x - 6;
}

// TELA GRANDE: a capa já aparece no disco da tela redonda, então aqui
// ficam as informações: música em letra grande, artista, álbum, tempo,
// onde está tocando, aleatório/repetir/volume e a próxima da fila.
void desenhaPainel() {
  if (modoConfig || telaAvisoSpotify) return;
  const int M = 12, W = 320 - 2 * M;
  painel.fillSprite(COR_FUNDO);
  painel.setTextDatum(textdatum_t::top_left);

  // Enfeites de cada tema
  if (TM.disp == D_MOLDURA) {
    painel.drawRect(2, 2, 316, 166, TM.sec);
    painel.drawRect(5, 5, 310, 160, TM.trilha);
  } else if (TM.disp == D_TECH) {
    const int L = 14;
    uint16_t c = TM.dest;
    painel.fillRect(0, 0, L, 2, c);   painel.fillRect(0, 0, 2, L, c);
    painel.fillRect(320 - L, 0, L, 2, c); painel.fillRect(318, 0, 2, L, c);
    painel.fillRect(0, 168, L, 2, c); painel.fillRect(0, 170 - L, 2, L, c);
    painel.fillRect(320 - L, 168, L, 2, c); painel.fillRect(318, 170 - L, 2, L, c);
  }
  // Faixa com a cor da capa
  if (TM.disp != D_TECH && TM.disp != D_MOLDURA) painel.fillRect(0, 0, 320, 4, corCapa ? corCapa : COR_VERDE);

  if (!musica.temMusica) {
    painel.setFont(&fonts::efontJA_24_b);
    painel.setTextColor(COR_TEXTO);
    painel.drawString("Nada tocando", M, 40);
    painel.setFont(&fonts::efontJA_14);
    painel.setTextColor(COR_CINZA);
    painel.drawString("Abra o Spotify no celular ou no", M, 78);
    painel.drawString("computador e toque uma musica.", M, 96);
    painel.drawString("Depois o Vinyl Pod assume.", M, 114);
  } else {
    // Cabeçalho: onde está tocando + pílulas
    int x = pilula(320 - M, "VOL " + String(max(musica.volume, 0)), true);
    x = pilula(x, musica.repetir == 2 ? "REP 1" : "REP", musica.repetir);
    x = pilula(x, "ALEAT", musica.aleatorio);
    painel.setFont(&fonts::efontJA_12);
    painel.setTextColor(COR_CINZA);
    String onde = String(musica.tocando ? "TOCANDO EM " : "PAUSADO EM ") + musica.aparelho;
    painel.drawString(cabe(painel, onde, x - M - 4), M, 9);

    // Título: grande se couber, senão em 2 linhas
    String l1, l2;
    int y = 30;
    painel.setFont(&fonts::efontJA_24_b);
    painel.setTextColor(COR_TEXTO);
    if (painel.textWidth(musica.titulo) <= W) {
      painel.drawString(musica.titulo, M, y);
      y += 30;
    } else {
      painel.setFont(&fonts::efontJA_16_b);
      quebra(painel, musica.titulo, W, l1, l2);
      painel.drawString(l1, M, y);
      if (l2.length()) { painel.drawString(l2, M, y + 19); y += 19; }
      y += 22;
    }
    painel.setFont(&fonts::efontJA_16);
    painel.setTextColor(COR_VERDE);
    painel.drawString(cabe(painel, musica.artista, W), M, y);
    painel.setFont(&fonts::efontJA_12);
    painel.setTextColor(COR_CINZA);
    if (musica.album.length() && y + 20 < 100) painel.drawString(cabe(painel, musica.album, W), M, y + 20);

    // Barra de tempo no estilo do tema
    uint32_t p = progressoAtual();
    int larg = musica.duracaoMs ? (int)((uint64_t)W * p / musica.duracaoMs) : 0;
    const int yb = 108;
    if (TM.disp == D_TECH) {
      for (int i = 0; i < 30; i++) {
        int bx = M + i * W / 30;
        painel.fillRect(bx, yb - 3, W / 30 - 2, 8, i * W / 30 < larg ? COR_VERDE : TM.trilha);
      }
    } else if (TM.disp == D_MOLDURA) {
      painel.drawFastHLine(M, yb, W, TM.trilha);
      painel.drawFastHLine(M, yb, larg, COR_VERDE);
      painel.fillCircle(M + min(larg, W - 4), yb, 4, COR_VERDE);
    } else if (TM.disp == D_ARREDONDADO) {
      painel.fillRoundRect(M, yb - 4, W, 10, 5, TM.trilha);
      if (larg > 10) painel.fillRoundRect(M, yb - 4, larg, 10, 5, COR_VERDE);
    } else {
      painel.fillRoundRect(M, yb - 2, W, 4, 2, TM.trilha);
      painel.fillRoundRect(M, yb - 2, larg, 4, 2, COR_VERDE);
    }
    painel.setFont(&fonts::efontJA_10);
    painel.setTextColor(COR_CINZA);
    painel.drawString(mmss(p), M, yb + 8);
    painel.setTextDatum(textdatum_t::top_right);
    painel.drawString("-" + mmss(musica.duracaoMs > p ? musica.duracaoMs - p : 0), 320 - M, yb + 8);
    painel.setTextDatum(textdatum_t::top_left);
  }

  // Rodapé: aviso, ou a próxima música da fila (e o timer)
  const int yr = 136;
  if (TM.disp == D_TECH) painel.drawRect(M, yr, W, 26, TM.trilha);
  else painel.fillRoundRect(M, yr, W, 26, TM.disp == D_ARREDONDADO ? 13 : 4, TM.trilha);
  int xr = M + 8, limite = 320 - M - 8;
  uint32_t tr = timerRestante();
  if (tr && millis() >= avisoAte) {
    painel.setFont(&fonts::efontJA_12);
    painel.setTextColor(COR_VERDE);
    painel.setTextDatum(textdatum_t::top_right);
    painel.drawString("Zz " + String((tr + 59) / 60) + "m", limite, yr + 7);
    painel.setTextDatum(textdatum_t::top_left);
    limite -= 46;
  }
  painel.setFont(&fonts::efontJA_12);
  if (millis() < avisoAte) {
    painel.setTextColor(TM.alerta);
    painel.drawString(cabe(painel, aviso, limite - xr), xr, yr + 7);
  } else if (filaTitulo.length()) {
    painel.setTextColor(COR_VERDE);
    painel.drawString("A SEGUIR", xr, yr + 7);
    int xt = xr + painel.textWidth("A SEGUIR") + 8;
    painel.setTextColor(COR_TEXTO);
    painel.drawString(cabe(painel, filaTitulo + " - " + filaArtista, limite - xt), xt, yr + 7);
  } else {
    painel.setTextColor(COR_CINZA);
    painel.drawString(String("MENU: ") + NOMES_PAGINAS[pagina], xr, yr + 7);
  }
  painel.pushSprite(0, 0);
}

// Tela com QR code à esquerda e até 6 linhas de texto à direita
void telaQr(const String &qr, const char *titulo, const String &l1, const String &l2,
            const String &l3, const String &l4, const String &l5) {
  tela.fillScreen(COR_FUNDO);
  tela.fillRoundRect(4, 4, 162, 162, 8, TFT_WHITE);
  tela.qrcode(qr.c_str(), 11, 11, 148, 2);
  tela.setTextColor(COR_VERDE, COR_FUNDO);
  tela.setFont(&fonts::efontJA_16_b);
  tela.drawString(titulo, 176, 10);
  tela.setFont(&fonts::efontJA_14);
  const String *linhas[] = {&l1, &l2, &l3, &l4, &l5};
  for (int i = 0; i < 5; i++) {
    tela.setTextColor(i % 2 == 0 ? COR_CINZA : COR_TEXTO, COR_FUNDO);
    tela.drawString(*linhas[i], 176, 40 + i * 24);
  }
}

void telaConfiguracao() {
  if (WiFi.softAPgetStationNum() == 0) {
    telaQr("WIFI:T:WPA;S:" + apNome + ";P:" + apSenha + ";;", "CONFIGURAR",
           "1. Leia o QR com", "a camera do celular", "Rede: " + apNome, "Senha: " + apSenha, "");
  } else {
    telaQr("http://192.168.4.1/", "QUASE LA",
           "2. A pagina abre", "sozinha. Se nao,", "leia este QR ou", "abra 192.168.4.1", "");
  }
}

void telaFaltaSpotify() {
  telaAvisoSpotify = true;
  String ip = WiFi.localIP().toString();
  telaQr("http://" + ip + "/", "FALTA O SPOTIFY",
         "Leia o QR ou abra", "no celular:", ip, "ou", String(NOME_NA_REDE) + ".local");
}

// Troca o tema: guarda, redesenha a tela grande e avisa a redonda
void aplicaTema(int n) {
  temaAtual = constrain(n, 0, TOTAL_TEMAS - 1);
  cfg.tema = temaAtual;
  memoria.putInt("tema", temaAtual);
  if (modoConfig) return;
  if (telaAvisoSpotify) { telaFaltaSpotify(); return; }
  mostraAviso(String("Tema: ") + TM.nome);
  enviaPagina();
}

// =====================================================================
//  OLED 0,91"
//  Cada tema tem um jeito próprio de mostrar as informações na telinha:
//    Escuro    -> clássico: hora grande, Wi-Fi, bateria e menu
//    Claro     -> invertido (fundo aceso), hora, data e bateria em texto
//    Vintage   -> rádio antigo: hora com serifa, letreiro da música e
//                 um dial com agulha que anda com a música
//    Divertido -> equalizador dançando, carinha que dorme no pause e
//                 letreiro rolando
//    High-tech -> HUD: cantoneiras, números, sinal em dBm e barra em blocos
//  Girar a roda e o modo de configuração também seguem o tema.
// =====================================================================
const char *DIAS_SEMANA[] = {"dom", "seg", "ter", "qua", "qui", "sex", "sab"};
const char *MESES[] = {"jan", "fev", "mar", "abr", "mai", "jun", "jul", "ago", "set", "out", "nov", "dez"};

int oledBarrasWifi() {
  if (WiFi.status() != WL_CONNECTED) return 0;
  int rssi = WiFi.RSSI();
  return rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : 1;
}
uint32_t oledMinutosTimer() { return (timerRestante() + 59) / 60; }
int oledProgresso() {   // 0 a 100
  if (!musica.temMusica || !musica.duracaoMs) return 0;
  return (int)((uint64_t)progressoAtual() * 100 / musica.duracaoMs);
}
String oledTextoMusica() {
  if (!musica.temMusica) return "nada tocando";
  return musica.titulo + " - " + musica.artista;
}

// Texto que rola sozinho (letreiro) dentro de uma janela de largura w.
// Usa a fonte que estiver selecionada. y é a linha de base do texto.
void oledLetreiro(const String &txt, int x, int y, int w, int alturaFonte) {
  int tw = oled.getUTF8Width(txt.c_str());
  oled.setClipWindow(x, max(0, y - alturaFonte), x + w, min(32, y + 2));
  if (tw <= w) {
    oled.drawUTF8(x, y, txt.c_str());
  } else {
    int ciclo = tw + 24;                         // 24 px de espaço entre as voltas
    int desloc = (millis() / 45) % ciclo;        // ~22 px por segundo
    oled.drawUTF8(x - desloc, y, txt.c_str());
    oled.drawUTF8(x - desloc + ciclo, y, txt.c_str());
  }
  oled.setMaxClipWindow();
}

void oledCantoneiras() {   // os "cantinhos de mira" do tema High-tech
  oled.drawHLine(0, 0, 6);   oled.drawVLine(0, 0, 6);
  oled.drawHLine(122, 0, 6); oled.drawVLine(127, 0, 6);
  oled.drawHLine(0, 31, 6);  oled.drawVLine(0, 26, 6);
  oled.drawHLine(122, 31, 6); oled.drawVLine(127, 26, 6);
}

// Dial de rádio do tema Vintage: régua com tracinhos e uma agulha
void oledDial(int x, int y, int w, int porcento) {
  oled.drawHLine(x, y, w);
  for (int i = 0; i <= 20; i++) {
    int tx = x + i * (w - 1) / 20;
    int h = (i % 5 == 0) ? 5 : 2;
    oled.drawVLine(tx, y - h, h);
  }
  int ax = x + porcento * (w - 1) / 100;
  oled.drawVLine(ax, y - 10, 13);
  oled.drawVLine(ax + 1, y - 10, 13);
  oled.drawTriangle(ax - 2, y - 11, ax + 3, y - 11, ax + 0, y - 8);
}

// Tela de "girando a roda": mostra o valor que está mudando no estilo do tema.
// valor = 0 a 100, ou -1 quando a página não tem valor (só mostra o nome)
void oledGiro(int valor, const char *txt) {
  const char *nome = NOMES_PAGINAS[pagina];
  switch (temaAtual) {
    case 1:  // Claro: fundo aceso, barra escura
      oled.drawBox(0, 0, 128, 32);
      oled.setDrawColor(0);
      oled.setFont(u8g2_font_6x12_tf);
      oled.drawStr(4, 11, nome);
      if (valor >= 0) {
        oled.drawStr(124 - oled.getStrWidth(txt), 11, txt);
        oled.drawFrame(4, 16, 120, 12);
        oled.drawBox(6, 18, valor * 116 / 100, 8);
      }
      oled.setDrawColor(1);
      break;
    case 2:  // Vintage: a agulha do dial mostra o valor
      oled.drawRFrame(0, 0, 128, 32, 3);
      oled.setFont(u8g2_font_ncenR08_tr);
      oled.drawStr(5, 10, nome);
      if (valor >= 0) {
        oled.drawStr(123 - oled.getStrWidth(txt), 10, txt);
        oledDial(6, 27, 116, valor);
      }
      break;
    case 3:  // Divertido: pílula gorda com cantos redondos
      oled.setFont(u8g2_font_helvB08_tr);
      oled.drawStr(2, 9, nome);
      if (valor >= 0) {
        oled.drawStr(126 - oled.getStrWidth(txt), 9, txt);
        oled.drawRFrame(0, 13, 128, 19, 8);
        oled.drawRBox(3, 16, max(12, valor * 122 / 100), 13, 5);
      }
      break;
    case 4:  // High-tech: 20 blocos
      oledCantoneiras();
      oled.setFont(u8g2_font_5x7_tf);
      {
        char t[16];
        snprintf(t, sizeof(t), "[%s]", nome);
        oled.drawStr(4, 9, t);
      }
      if (valor >= 0) {
        oled.drawStr(124 - oled.getStrWidth(txt), 9, txt);
        int cheios = valor * 20 / 100;
        for (int i = 0; i < 20; i++) {
          int bx = 4 + i * 6;
          if (i < cheios) oled.drawBox(bx, 15, 5, 12);
          else { oled.drawPixel(bx + 2, 21); }
        }
      }
      break;
    default:  // Escuro: a barra clássica
      oled.setFont(u8g2_font_6x12_tf);
      oled.drawStr(0, 10, nome);
      if (valor >= 0) {
        oled.drawFrame(0, 16, 100, 14);
        oled.drawBox(2, 18, valor * 96 / 100, 10);
        oled.drawStr(104, 27, txt);
      }
  }
}

void oledConfig() {
  if (temaAtual == 1) { oled.drawBox(0, 0, 128, 32); oled.setDrawColor(0); }
  if (temaAtual == 4) oledCantoneiras();
  if (temaAtual == 2) oled.drawRFrame(0, 0, 128, 32, 3);
  int x = (temaAtual == 2 || temaAtual == 4) ? 4 : 0;
  oled.setFont(temaAtual == 2 ? u8g2_font_ncenB08_tr : u8g2_font_6x12_tf);
  oled.drawStr(x, 11, "CONFIGURAR");
  oled.setFont(u8g2_font_5x7_tf);
  oled.drawStr(x, 21, apNome.c_str());
  oled.drawStr(x, 30, ("senha " + apSenha).c_str());
  oled.setDrawColor(1);
}

// ---- Telas normais, uma por tema ----
void oledEscuro(const char *hora, int bat) {
  oled.setFont(u8g2_font_logisoso16_tn);
  oled.drawStr(0, 18, hora);
  int barras = oledBarrasWifi();
  for (int i = 0; i < 4; i++) {
    int h = 3 + i * 3;
    if (i < barras) oled.drawBox(62 + i * 4, 14 - h, 3, h);
    else oled.drawFrame(62 + i * 4, 14 - h, 3, h);
  }
  oled.drawFrame(100, 2, 24, 11);
  oled.drawBox(124, 5, 2, 5);
  oled.drawBox(102, 4, bat * 20 / 100, 7);
  oled.setFont(u8g2_font_5x7_tf);
  char linha[32];
  snprintf(linha, sizeof(linha), "MENU:%s", NOMES_PAGINAS[pagina]);
  oled.drawStr(0, 32, linha);
  if (timerRestante()) snprintf(linha, sizeof(linha), "Zz%lum", (unsigned long)oledMinutosTimer());
  else snprintf(linha, sizeof(linha), "%d%%", bat);
  oled.drawStr(128 - oled.getStrWidth(linha), 32, linha);
}

void oledClaro(const char *hora, const struct tm *agora, int bat) {
  oled.drawBox(0, 0, 128, 32);
  oled.setDrawColor(0);
  oled.setFont(u8g2_font_logisoso16_tn);
  oled.drawStr(3, 19, hora);
  oled.setFont(u8g2_font_5x7_tf);
  char t[24];
  if (agora) snprintf(t, sizeof(t), "%s %02d %s", DIAS_SEMANA[agora->tm_wday], agora->tm_mday, MESES[agora->tm_mon]);
  else snprintf(t, sizeof(t), "sem hora");
  oled.drawStr(125 - oled.getStrWidth(t), 9, t);
  snprintf(t, sizeof(t), "wi-fi %s", oledBarrasWifi() >= 3 ? "bom" : oledBarrasWifi() ? "fraco" : "off");
  oled.drawStr(125 - oled.getStrWidth(t), 18, t);
  oled.drawHLine(3, 23, 122);
  oled.drawStr(3, 31, NOMES_PAGINAS[pagina]);
  if (timerRestante()) snprintf(t, sizeof(t), "Zz %lum  %d%%", (unsigned long)oledMinutosTimer(), bat);
  else snprintf(t, sizeof(t), "bat %d%%", bat);
  oled.drawStr(114 - oled.getStrWidth(t), 31, t);
  // tocando = triângulo, pausado = dois tracinhos
  if (musica.tocando) oled.drawTriangle(119, 25, 119, 31, 124, 28);
  else { oled.drawBox(119, 25, 2, 7); oled.drawBox(123, 25, 2, 7); }
  oled.setDrawColor(1);
}

void oledVintage(const char *hora) {
  oled.drawRFrame(0, 0, 128, 32, 3);
  oled.setFont(u8g2_font_ncenB10_tr);
  oled.drawStr(5, 14, hora);
  int xl = 5 + oled.getStrWidth(hora) + 6;
  oled.drawVLine(xl - 3, 4, 11);
  oled.setFont(u8g2_font_ncenR08_tr);
  int wl = 123 - xl;
  if (timerRestante()) {
    char t[10];
    snprintf(t, sizeof(t), "Zz%lu", (unsigned long)oledMinutosTimer());
    oled.drawStr(123 - oled.getStrWidth(t), 13, t);
    wl -= oled.getStrWidth(t) + 4;
  }
  oledLetreiro(oledTextoMusica(), xl, 13, wl, 9);
  oledDial(6, 28, 116, oledProgresso());
}

void oledDivertido(const char *hora) {
  // equalizador: 6 barrinhas que dançam enquanto toca
  float t = millis() / 1000.0f;
  for (int i = 0; i < 6; i++) {
    int h = 2;
    if (musica.tocando) {
      float v = fabsf(sinf(t * 5.3f + i * 1.7f)) * 0.6f + fabsf(sinf(t * 2.1f + i * 0.9f)) * 0.4f;
      h = 3 + (int)(v * 17);
    }
    if (h >= 4) oled.drawRBox(1 + i * 5, 21 - h, 4, h, 1);
    else oled.drawBox(1 + i * 5, 21 - h, 4, h);
  }
  // carinha: olhos abertos e sorriso tocando; olhos fechados e "z" no pause
  int cx = 52, cy = 11;
  oled.drawCircle(cx, cy, 9);
  if (musica.tocando) {
    oled.drawDisc(cx - 3, cy - 2, 1);
    oled.drawDisc(cx + 3, cy - 2, 1);
    for (int dx = -4; dx <= 4; dx++) oled.drawPixel(cx + dx, cy + 3 + (16 - dx * dx) / 8);
  } else {
    oled.drawHLine(cx - 5, cy - 2, 4);
    oled.drawHLine(cx + 2, cy - 2, 4);
    oled.drawCircle(cx, cy + 4, 1);
    oled.setFont(u8g2_font_5x7_tf);
    oled.drawStr(cx + 9, cy - 5, "z");
  }
  // hora num balão de cantos redondos
  oled.drawRFrame(74, 0, 54, 21, 7);
  oled.setFont(u8g2_font_helvB12_tn);
  int hw = oled.getStrWidth(hora);
  oled.drawStr(101 - hw / 2, 16, hora);
  // letreiro rolando com a música
  oled.setFont(u8g2_font_5x7_tf);
  String txt = oledTextoMusica();
  if (timerRestante()) txt = "Zz " + String((unsigned long)oledMinutosTimer()) + "min  *  " + txt;
  oledLetreiro(txt, 0, 31, 128, 7);
}

void oledTech(const char *hora, int bat) {
  oledCantoneiras();
  oled.setFont(u8g2_font_logisoso16_tn);
  oled.drawStr(4, 19, hora);
  oled.setFont(u8g2_font_4x6_tf);
  char t[20];
  snprintf(t, sizeof(t), "BAT %03d%%", bat);
  oled.drawStr(76, 7, t);
  if (timerRestante()) snprintf(t, sizeof(t), "TMR %03lum", (unsigned long)oledMinutosTimer());
  else if (WiFi.status() == WL_CONNECTED) snprintf(t, sizeof(t), "RSSI %d", (int)WiFi.RSSI());
  else snprintf(t, sizeof(t), "RSSI ---");
  oled.drawStr(76, 14, t);
  snprintf(t, sizeof(t), "[%s]", NOMES_PAGINAS[pagina]);
  oled.drawStr(76, 21, t);
  // progresso da música em 30 blocos
  int cheios = oledProgresso() * 30 / 100;
  for (int i = 0; i < 30; i++) {
    int bx = 4 + i * 4;
    if (i < cheios) oled.drawBox(bx, 25, 3, 4);
    else oled.drawPixel(bx + 1, 27);
  }
}

void desenhaOled() {
  if (modoNoite) return;
  oled.clearBuffer();
  if (modoConfig) { oledConfig(); oled.sendBuffer(); return; }

  // Logo depois de girar a roda: mostra o valor que está mudando
  if (millis() - ultimoGiro < 1500) {
    int valor = -1;
    if (pagina == P_VINIL || pagina == P_VOLUME) valor = max(musica.volume, 0);
    else if (pagina == P_RELOGIO) valor = brilho * 100 / 255;
    else if (pagina == P_TIMER) valor = min(100, (int)(oledMinutosTimer() * 100 / 120));
    char v[10];
    if (pagina == P_TIMER) snprintf(v, sizeof(v), "%lum", (unsigned long)oledMinutosTimer());
    else snprintf(v, sizeof(v), "%d%%", valor);
    oledGiro(valor, v);
    oled.sendBuffer();
    return;
  }

  struct tm agora;
  char hora[6] = "--:--";
  bool temHora = getLocalTime(&agora, 0);
  if (temHora) strftime(hora, sizeof(hora), "%H:%M", &agora);
  int bat = bateriaPorcento();
  switch (temaAtual) {
    case 1:  oledClaro(hora, temHora ? &agora : nullptr, bat); break;
    case 2:  oledVintage(hora); break;
    case 3:  oledDivertido(hora); break;
    case 4:  oledTech(hora, bat); break;
    default: oledEscuro(hora, bat);
  }
  oled.sendBuffer();
}

// =====================================================================
//  PÁGINA DE CONFIGURAÇÃO (servidor web na própria placa)
// =====================================================================
void respondeOk() { servidor.send(200, "application/json", "{\"ok\":true}"); }
void respondeErro(const String &erro) {
  JsonDocument d;
  d["ok"] = false;
  d["erro"] = erro;
  String s;
  serializeJson(d, s);
  servidor.send(400, "application/json", s);
}

void webStatus() {
  JsonDocument d;
  d["versao"] = VERSAO;
  d["modo"] = modoConfig ? "config" : "normal";
  d["rede"] = cfg.ssid;
  d["conectado"] = !modoConfig && WiFi.status() == WL_CONNECTED;
  d["ip"] = ipAtual();
  d["rssi"] = WiFi.RSSI();
  d["disco"] = discoVistoEm ? (int)((millis() - discoVistoEm) / 1000) : -1;
  JsonObject sp = d["spotify"].to<JsonObject>();
  sp["id"] = cfg.clientId;            // o Client ID não é segredo; o secret nunca sai da placa
  sp["temSecret"] = cfg.clientSecret.length() > 0;
  sp["temToken"] = refreshToken.length() > 0;
  sp["redirect"] = cfg.redirect;
  sp["ok"] = spotifyOk;
  sp["erro"] = spotifyErro;
  JsonObject mu = d["musica"].to<JsonObject>();
  mu["titulo"] = musica.temMusica ? musica.titulo : "";
  mu["artista"] = musica.artista;
  JsonObject ro = d["roda"].to<JsonObject>();
  ro["forca"] = (float)forcaRoda;
  ro["cliques"] = (int)cliquesTotal;
  JsonObject ba = d["bateria"].to<JsonObject>();
  ba["volts"] = bateriaVolts();
  ba["pct"] = bateriaPorcento();
  JsonObject aj = d["ajustes"].to<JsonObject>();
  aj["fuso"] = cfg.fuso;
  aj["sens"] = cfg.sens;
  aj["graus"] = cfg.graus;
  aj["passo"] = cfg.passoVol;
  aj["acao"] = cfg.cliquesAcao;
  aj["inv"] = cfg.inverter;
  aj["tema"] = temaAtual;
  String s;
  serializeJson(d, s);
  servidor.send(200, "application/json", s);
}

void webRedes() {
  int n = WiFi.scanNetworks();
  JsonDocument d;
  JsonArray lista = d.to<JsonArray>();
  for (int i = 0; i < n && lista.size() < 20; i++) {
    String nome = WiFi.SSID(i);
    if (nome.isEmpty()) continue;
    bool repetida = false;
    for (JsonObject r : lista) if (r["ssid"] == nome) repetida = true;
    if (repetida) continue;
    JsonObject r = lista.add<JsonObject>();
    r["ssid"] = nome;
    r["rssi"] = WiFi.RSSI(i);
    r["aberta"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  String s;
  serializeJson(d, s);
  servidor.send(200, "application/json", s);
}

void webWifi() {
  String ssid = servidor.arg("ssid");
  String senha = servidor.arg("senha");
  if (ssid.isEmpty()) { respondeErro("Escolha uma rede"); return; }
  if (senha.isEmpty() && ssid == cfg.ssid) senha = cfg.senha;  // vazio = mantém a senha atual
  if (senha.length() > 0 && senha.length() < 8) { respondeErro("Senha de Wi-Fi tem pelo menos 8 caracteres"); return; }
  memoria.putString("ssid", ssid);
  memoria.putString("senha", senha);
  respondeOk();
  reiniciarEm = millis() + 1500;
}

void webSpotify() {
  String id = servidor.arg("id"), secret = servidor.arg("secret"), redir = servidor.arg("redirect");
  id.trim(); secret.trim(); redir.trim();
  if (id.length() < 20) { respondeErro("Client ID parece incompleto (tem 32 letras e números)"); return; }
  if (secret.isEmpty() && cfg.clientSecret.isEmpty()) { respondeErro("Cole o Client secret"); return; }
  cfg.clientId = id;
  memoria.putString("cid", id);
  if (secret.length()) { cfg.clientSecret = secret; memoria.putString("csec", secret); }
  if (redir.length()) { cfg.redirect = redir; memoria.putString("redir", redir); }
  JsonDocument d;
  d["ok"] = true;
  d["url"] = urlLoginSpotify();
  String s;
  serializeJson(d, s);
  servidor.send(200, "application/json", s);
}

void depoisDeConectarSpotify() {
  spotifyOk = true;
  spotifyErro = "";
  if (telaAvisoSpotify) {
    telaAvisoSpotify = false;
    tela.fillScreen(COR_FUNDO);
    capaDesenhada = "-";  // força redesenhar a capa
  }
}

void webCodigo() {
  if (modoConfig || WiFi.status() != WL_CONNECTED) { respondeErro("Conecte o Wi-Fi primeiro"); return; }
  String erro = trocaCodigo(servidor.arg("codigo"));
  if (erro.length()) { respondeErro(erro); return; }
  depoisDeConectarSpotify();
  respondeOk();
}

void webToken() {
  String t = servidor.arg("refresh");
  t.trim();
  if (t.length() < 20) { respondeErro("Token muito curto"); return; }
  refreshToken = t;
  memoria.putString("refresh", t);
  accessToken = "";
  if (!modoConfig && renovaToken()) depoisDeConectarSpotify();
  respondeOk();
}

void webAjustes() {
  if (servidor.hasArg("fuso") && servidor.arg("fuso").length()) {
    cfg.fuso = servidor.arg("fuso");
    memoria.putString("fuso", cfg.fuso);
    setenv("TZ", cfg.fuso.c_str(), 1);
    tzset();
  }
  cfg.sens = constrain(servidor.arg("sens").toInt(), 5, 400);
  cfg.graus = constrain(servidor.arg("graus").toInt(), 20, 360);
  cfg.passoVol = constrain(servidor.arg("passo").toInt(), 1, 10);
  cfg.cliquesAcao = constrain(servidor.arg("acao").toInt(), 1, 20);
  cfg.inverter = servidor.arg("inv") == "1";
  if (servidor.hasArg("tema") && servidor.arg("tema").toInt() != temaAtual) aplicaTema(servidor.arg("tema").toInt());
  memoria.putInt("sens", cfg.sens);
  memoria.putInt("graus", cfg.graus);
  memoria.putInt("passo", cfg.passoVol);
  memoria.putInt("acao", cfg.cliquesAcao);
  memoria.putBool("inv", cfg.inverter);
  // Calibra a bateria: tensão do multímetro / tensão que a placa lê no pino
  float medido = servidor.arg("vmed").toFloat();
  if (medido > 2.5f && medido < 4.5f) {
    float pino = analogReadMilliVolts(PIN_BATERIA) / 1000.0f;
    if (pino > 0.3f) { cfg.divBat = medido / pino; memoria.putFloat("divbat", cfg.divBat); }
  }
  respondeOk();
}

void webAtualizarFim() {
  bool ok = !Update.hasError();
  servidor.send(ok ? 200 : 500, "text/plain", ok ? "OK" : "Falhou: arquivo errado?");
  if (ok) reiniciarEm = millis() + 1000;
}

void webAtualizarDados() {
  HTTPUpload &up = servidor.upload();
  if (up.status == UPLOAD_FILE_START) {
    Serial.printf("[Atualizar] %s\n", up.filename.c_str());
    tela.fillScreen(COR_FUNDO);
    tela.setFont(&fonts::efontJA_16);
    tela.setTextColor(COR_TEXTO, COR_FUNDO);
    tela.drawString("Atualizando... nao desligue", 20, 75);
    Update.begin(UPDATE_SIZE_UNKNOWN);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    Update.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    Update.end(true);
  }
}

void iniciaWeb() {
  servidor.on("/", HTTP_GET, []() { servidor.send_P(200, "text/html", PAGINA_WEB); });
  servidor.on("/api/status", HTTP_GET, webStatus);
  servidor.on("/api/redes", HTTP_GET, webRedes);
  servidor.on("/api/wifi", HTTP_POST, webWifi);
  servidor.on("/api/spotify", HTTP_POST, webSpotify);
  servidor.on("/api/codigo", HTTP_POST, webCodigo);
  servidor.on("/api/token", HTTP_POST, webToken);
  servidor.on("/api/ajustes", HTTP_POST, webAjustes);
  servidor.on("/api/parear", HTTP_POST, []() { pareandoAte = millis() + 60000; respondeOk(); });
  servidor.on("/api/reiniciar", HTTP_POST, []() { respondeOk(); reiniciarEm = millis() + 1000; });
  servidor.on("/api/apagar", HTTP_POST, []() { memoria.clear(); respondeOk(); reiniciarEm = millis() + 1000; });
  servidor.on("/atualizar", HTTP_POST, webAtualizarFim, webAtualizarDados);
  servidor.onNotFound([]() {
    // No modo configuração, qualquer endereço leva para a página (o celular abre ela sozinho)
    if (modoConfig) {
      servidor.sendHeader("Location", "http://192.168.4.1/");
      servidor.send(302, "text/plain", "");
    } else {
      servidor.send(404, "text/plain", "Nao encontrado");
    }
  });
  servidor.begin();
}

// =====================================================================
//  WI-FI: modo normal ou modo configuração
// =====================================================================
void iniciaModoConfig(const String &motivo) {
  modoConfig = true;
  uint8_t mac[6];
  WiFi.mode(WIFI_AP_STA);
  WiFi.macAddress(mac);
  char nome[20], senha[12];
  snprintf(nome, sizeof(nome), "VinylPod-%02X%02X", mac[4], mac[5]);
  uint32_t s = (mac[2] << 24 | mac[3] << 16 | mac[4] << 8 | mac[5]) * 2654435761UL;
  snprintf(senha, sizeof(senha), "%08lu", (unsigned long)(s % 100000000UL));
  apNome = nome;
  apSenha = senha;
  WiFi.softAP(apNome.c_str(), apSenha.c_str(), 1);
  delay(200);
  dns.start(53, "*", WiFi.softAPIP());
  Serial.printf("[Config] %s | rede %s senha %s\n", motivo.c_str(), nome, senha);
  telaConfiguracao();
  if (motivo.length()) {
    tela.setFont(&fonts::efontJA_12);
    tela.setTextColor(TFT_ORANGE, COR_FUNDO);
    tela.drawString(motivo, 176, 150);
  }
  desenhaOled();
}

bool conectaWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(NOME_NA_REDE);
  WiFi.begin(cfg.ssid.c_str(), cfg.senha.c_str());
  tela.setFont(&fonts::efontJA_16);
  tela.setTextColor(COR_TEXTO, COR_FUNDO);
  tela.drawString("Conectando no Wi-Fi...", 20, 66);
  tela.setTextColor(COR_CINZA, COR_FUNDO);
  tela.drawString(cfg.ssid, 20, 90);
  uint32_t inicio = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 20000) delay(250);
  tela.fillScreen(COR_FUNDO);
  return WiFi.status() == WL_CONNECTED;
}

// =====================================================================
//  SETUP e LOOP
// =====================================================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOTAO_A, INPUT);
  pinMode(PIN_BOTAO_B, INPUT);
  pinMode(PIN_BOTAO_C, INPUT);
  filaPedidos = xQueueCreate(10, sizeof(Pedido));

  tela.init();
  tela.setRotation(1);  // deitada: 320 x 170
  tela.setBrightness(brilho);
  tela.fillScreen(COR_FUNDO);
  painel.setPsram(true);
  painel.createSprite(320, 170);
  selo.setPsram(true);
  selo.setColorDepth(16);
  selo.createSprite(TAM_SELO, TAM_SELO);
  bufferCapa = (uint8_t *)ps_malloc(TAM_MAX_CAPA);

  oled.setBusClock(400000);   // I2C rápido: o OLED redesenha ~8x por segundo sem travar
  oled.begin();
  oled.clearBuffer();
  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(0, 20, "Vinyl Pod ligando...");
  oled.sendBuffer();

  memoria.begin("vinylpod", false);
  carregaConfig();
  tela.fillScreen(COR_FUNDO);
  bool forcaConfig = memoria.getBool("forcaCfg", false);
  if (forcaConfig) memoria.remove("forcaCfg");

  xTaskCreatePinnedToCore(tarefaRoda, "roda", 4096, nullptr, 2, nullptr, 0);

  if (forcaConfig) iniciaModoConfig("");
  else if (cfg.ssid.isEmpty()) iniciaModoConfig("");
  else if (!conectaWifi()) iniciaModoConfig("Nao conectou em " + cfg.ssid);

  WiFi.setSleep(false);  // sem isso o Wi-Fi "cochila" e perde mensagens do ESP-NOW
  iniciaEspNow();
  iniciaWeb();
  configTzTime(cfg.fuso.c_str(), "pool.ntp.org", "a.st1.ntp.br");
  if (!modoConfig) {
    MDNS.begin(NOME_NA_REDE);
    MDNS.addService("http", "tcp", 80);
    Serial.printf("[Web] http://%s ou http://%s.local\n", WiFi.localIP().toString().c_str(), NOME_NA_REDE);
    if (refreshToken.isEmpty()) telaFaltaSpotify();
    else renovaToken();
  }
}

// Loop do modo configuração: só página web, QR na tela e tela redonda avisada
void loopConfig() {
  static int clientesAntes = -1;
  static uint32_t ultimoEnvio = 0, semNinguemDesde = millis();
  dns.processNextRequest();
  servidor.handleClient();
  trataBotoes();
  int clientes = WiFi.softAPgetStationNum();
  if (clientes != clientesAntes) { clientesAntes = clientes; telaConfiguracao(); }
  if (clientes > 0) semNinguemDesde = millis();
  // Já tinha Wi-Fi salvo e ninguém apareceu em 5 minutos? Reinicia e tenta a rede de novo
  if (cfg.ssid.length() && millis() - semNinguemDesde > 300000) ESP.restart();
  if (millis() - ultimoEnvio > 1000) { ultimoEnvio = millis(); enviaPagina(); trataPedidosDoDisco(); }
}

void loop() {
  if (reiniciarEm && (int32_t)(millis() - reiniciarEm) > 0) ESP.restart();
  if (modoConfig) { loopConfig(); delay(5); return; }

  static uint32_t ultimaLeitura = 0, ultimoDesenho = 0, ultimaFila = 0, ultimoOled = 0;
  static String ultimaMusica;
  uint32_t t = millis();

  servidor.handleClient();
  trataPedidosDoDisco();
  trataBotoes();
  trataRoda();

  if (WiFi.status() != WL_CONNECTED) {
    static uint32_t ultimaTentativa = 0;
    if (t - ultimaTentativa > 10000) { WiFi.reconnect(); ultimaTentativa = t; }
  }

  bool spotifyPronto = refreshToken.length() > 0 && WiFi.status() == WL_CONNECTED;

  // Volume pela roda: manda para o Spotify quando você para de girar
  if (volumePendente && t - ultimoGiro > 300) {
    volumePendente = false;
    int codigo = pedidoSpotify("PUT", "/me/player/volume?volume_percent=" + String(musica.volume), nullptr);
    if (codigo == 403) mostraAviso("Aparelho nao deixa mudar volume");
  }

  // Timer para dormir: acabou? pausa a música
  if (timerFim && (int32_t)(timerFim - t) <= 0) {
    timerFim = 0;
    if (musica.tocando) comandoPendente = ALTERNAR;
    mostraAviso("Timer: boa noite!");
  }

  if (comandoPendente != NADA) {
    Comando c = comandoPendente;
    comandoPendente = NADA;
    if (spotifyPronto) executaComando(c);
    desenhaPainel();
    ultimaLeitura = (c == PROXIMA || c == ANTERIOR) ? t - 2500 : t;
  }

  // Lê o Spotify a cada 3 segundos
  if (spotifyPronto && !telaAvisoSpotify && t - ultimaLeitura > 3000) {
    ultimaLeitura = t;
    if (leEstadoSpotify() && (musica.id != ultimaMusica || capaDesenhada == "-")) {
      ultimaMusica = musica.id;
      leFila();
      enviaPagina();
      desenhaCapa();
    }
  }
  // Na página "A seguir", atualiza a fila a cada 15 s
  // A próxima da fila aparece no rodapé da tela grande: atualiza a cada 20 s
  if (spotifyPronto && t - ultimaFila > 20000) { ultimaFila = t; leFila(); }

  // O OLED atualiza ~8 vezes por segundo: letreiro, equalizador e agulha andam liso
  if (t - ultimoOled > 120) { ultimoOled = t; desenhaOled(); }

  if (t - ultimoDesenho > 1000) {
    ultimoDesenho = t;
    if (!modoNoite) desenhaPainel();
    enviaPagina();
  }
  delay(10);
}
