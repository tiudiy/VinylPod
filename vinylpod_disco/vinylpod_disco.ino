// =====================================================================
//  VINYL POD - TELA REDONDA (placa ESP32-2424S012, ESP32-C3)
//
//  Esta placa só MOSTRA coisas e NÃO precisa de configuração nenhuma:
//  não usa Wi-Fi de casa nem senha. Ela procura sozinha a placa principal
//  (ESP-NOW) e recebe dela tudo, inclusive a hora certa e a imagem da capa.
//  O mesmo programa serve para qualquer Vinyl Pod.
//
//  Na primeira vez, ela "pareia" com a primeira placa principal que ouvir
//  e guarda isso. Para parear de novo: página de configuração > Sistema >
//  "Parear a tela redonda".
//
//  Páginas do menu (botão C troca):
//   0 Vinil    - disco girando com a capa e anel de progresso
//   1 Volume   - mostrador grande de volume
//   2 A seguir - próxima música da fila
//   3 Relógio  - relógio de ponteiros com a data
//   4 Timer    - timer para dormir (pausa a música no fim)
//   5 Modos    - aleatório e repetir
//   6 Sistema  - bateria, Wi-Fi e onde o Spotify está tocando
//
//  Bibliotecas: LovyanGFX (por lovyan03)
//  Placa na Arduino IDE: "ESP32C3 Dev Module", USB CDC On Boot "Enabled",
//  Flash Size "4MB", Partition Scheme "Default 4MB with spiffs"
// =====================================================================
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Preferences.h>
#include <time.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"

// ---------------------------------------------------------------------
//  Tela redonda GC9A01 240x240
// ---------------------------------------------------------------------
class TelaRedonda : public lgfx::LGFX_Device {
  lgfx::Panel_GC9A01 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
public:
  TelaRedonda() {
    auto b = _bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 80000000;
    b.pin_sclk = PIN_LCD_SCLK;
    b.pin_mosi = PIN_LCD_MOSI;
    b.pin_miso = -1;
    b.pin_dc = PIN_LCD_DC;
    _bus.config(b);
    _panel.setBus(&_bus);

    auto p = _panel.config();
    p.pin_cs = PIN_LCD_CS;
    p.pin_rst = -1;
    p.pin_busy = -1;
    p.panel_width = 240;
    p.panel_height = 240;
    p.invert = true;
    p.readable = false;
    _panel.config(p);

    auto l = _light.config();
    l.pin_bl = PIN_LCD_BL;
    l.invert = false;
    l.freq = 12000;
    l.pwm_channel = 0;
    _light.config(l);
    _panel.setLight(&_light);
    setPanel(&_panel);
  }
};

TelaRedonda tela;
LGFX_Sprite rotulo(&tela);   // o "selo" do disco, com a capa (gira)
Preferences memoria;

const int CX = 120, CY = 120;
const int R_ROTULO = 58;
const int TAM_ROTULO = 120;
const uint16_t TRANSPARENTE = 0x0821;

// =====================================================================
//  TEMAS (escolhidos na placa principal: página Sistema + roda, ou
//  pela página de configuração no celular)
// =====================================================================
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
enum Objeto { OBJ_VINIL, OBJ_CD, OBJ_HUD, OBJ_VITROLA };
struct Tema {
  const char *nome;
  uint16_t fundo, texto, sec, dest, trilha, alerta;      // cores das páginas
  Objeto objeto;                                          // o que gira na página Vinil
  uint16_t base, sulco1, sulco2, brilho, selo, seloTexto; // cores do disco
  const lgfx::IFont *fTitulo, *fTexto, *fNumero, *fGrande;
};
const Tema TEMAS[] = {
  {"ESCURO", rgb(0, 0, 0), rgb(255, 255, 255), rgb(140, 140, 140), rgb(30, 215, 96), rgb(40, 44, 48), rgb(230, 40, 40),
   OBJ_VINIL, rgb(18, 18, 18), rgb(42, 42, 42), rgb(26, 26, 26), rgb(48, 48, 48), rgb(170, 0, 0), rgb(255, 255, 255),
   TM.fTitulo, TM.fTexto, TM.fNumero, TM.fGrande},
  {"CLARO", rgb(242, 242, 238), rgb(25, 25, 30), rgb(110, 110, 120), rgb(0, 110, 240), rgb(212, 212, 218), rgb(220, 40, 40),
   OBJ_CD, rgb(196, 200, 208), rgb(214, 218, 226), rgb(182, 186, 194), rgb(255, 255, 255), rgb(0, 110, 240), rgb(255, 255, 255),
   TM.fTitulo, TM.fTexto, &fonts::FreeSansBold24pt7b, TM.fGrande},
  {"VINTAGE", rgb(43, 30, 22), rgb(245, 230, 200), rgb(190, 160, 120), rgb(230, 160, 60), rgb(84, 62, 46), rgb(200, 70, 50),
   OBJ_VITROLA, rgb(24, 19, 17), rgb(56, 46, 38), rgb(34, 27, 23), rgb(82, 66, 50), rgb(240, 225, 190), rgb(130, 30, 30),
   &fonts::FreeSerifBold12pt7b, &fonts::FreeSerif9pt7b, &fonts::FreeSerifBold24pt7b, &fonts::FreeSerifBold18pt7b},
  {"DIVERTIDO", rgb(60, 20, 110), rgb(255, 255, 255), rgb(205, 175, 255), rgb(255, 214, 0), rgb(96, 50, 150), rgb(255, 80, 140),
   OBJ_VINIL, rgb(255, 60, 150), rgb(255, 115, 185), rgb(228, 40, 128), rgb(255, 175, 215), rgb(255, 214, 0), rgb(60, 20, 110),
   TM.fTitulo, TM.fTexto, &fonts::FreeSansBold24pt7b, TM.fGrande},
  {"HIGH-TECH", rgb(2, 6, 12), rgb(200, 255, 255), rgb(60, 150, 170), rgb(0, 240, 255), rgb(10, 40, 55), rgb(255, 40, 80),
   OBJ_HUD, rgb(5, 15, 25), rgb(0, 90, 110), rgb(0, 50, 65), rgb(0, 240, 255), rgb(0, 40, 60), rgb(0, 240, 255),
   &fonts::Orbitron_Light_24, &fonts::FreeMono9pt7b, TM.fNumero, &fonts::Orbitron_Light_32},
};
const int TOTAL_TEMAS = sizeof(TEMAS) / sizeof(TEMAS[0]);
int temaAtual = 0;
#define TM TEMAS[temaAtual]   // tema em uso

enum Pagina { P_VINIL, P_VOLUME, P_FILA, P_RELOGIO, P_TIMER, P_MODOS, P_SISTEMA, TOTAL_PAGINAS };

// ----- Estado recebido da placa principal -----
int pagina = P_VINIL;
bool tocando = false, temMusica = false, modoNoite = false;
uint32_t progressoMs = 0, duracaoMs = 0, momentoRecebido = 0;
uint8_t capaAnunciada = 0, capaDesenhada = 0;   // número da capa (0 = sem capa)
bool modoConfig = false;
String cfgRede, cfgSenha;
// Hora recebida da principal
int horaH = -1, horaM = 0, horaS = 0, horaDia = 0, horaMes = 0;
uint32_t horaRecebidaEm = 0;
int volume = -1;
String filaTitulo, filaArtista;
uint32_t timerSegundos = 0;
bool aleatorio = false;
int repetir = 0;  // 0 não, 1 playlist, 2 música
int bateria = 0, rssi = -100;
String aparelho, ipPrincipal;
uint32_t curtiuAte = 0;

float angulo = 0;
bool precisaRedesenhar = true;
bool achouPrincipal = false;

// =====================================================================
//  AJUDANTES DE DESENHO
// =====================================================================
void titulo(const char *txt) {
  tela.setFont(&fonts::Font2);
  tela.setTextDatum(textdatum_t::middle_center);
  tela.setTextColor(TM.sec, TM.fundo);
  tela.drawString(txt, CX, 38);
}

// Texto centralizado, cortado para caber na largura máxima
void textoCentroL(const String &txt, int y, const lgfx::IFont *fonte, uint16_t cor, int largura) {
  tela.setFont(fonte);
  tela.setTextDatum(textdatum_t::middle_center);
  tela.setTextColor(cor, TM.fundo);
  String t = txt;
  while (t.length() > 1 && tela.textWidth(t) > largura) t.remove(t.length() - 1);
  tela.drawString(t, CX, y);
}

void textoCentro(const String &txt, int y, const lgfx::IFont *fonte, uint16_t cor) {
  textoCentroL(txt, y, fonte, cor, 196);
}

// Mostrador em arco (270 graus), usado em volume, timer e bateria
void mostrador(float fracao, uint16_t cor) {
  fracao = constrain(fracao, 0.0f, 1.0f);
  float fim = 135 + 270 * fracao;
  if (fracao > 0.003f) tela.fillArc(CX, CY, 112, 100, 135, fim, cor);
  if (fracao < 0.997f) tela.fillArc(CX, CY, 112, 100, fim, 405, TM.trilha);
}

// =====================================================================
//  PÁGINA 0: VINIL
// =====================================================================
void desenhaSulcos() {
  tela.fillScreen(TM.fundo);
  if (TM.objeto == OBJ_HUD) {
    // High-tech: aros finos, marcas de 10 em 10 graus; os anéis giram em desenhaDisco
    tela.drawCircle(CX, CY, 112, TM.sulco1);
    tela.drawCircle(CX, CY, 86, TM.sulco2);
    for (int a = 0; a < 360; a += 10) {
      float r = a * DEG_TO_RAD;
      int r1 = (a % 30 == 0) ? 102 : 106;
      tela.drawLine(CX + sinf(r) * r1, CY - cosf(r) * r1, CX + sinf(r) * 110, CY - cosf(r) * 110, a % 30 == 0 ? TM.dest : TM.sulco1);
    }
    return;
  }
  tela.fillCircle(CX, CY, 112, TM.base);
  for (int r = 110; r > R_ROTULO + 2; r -= 2)
    tela.drawCircle(CX, CY, r, (r % 6 == 0) ? TM.sulco1 : TM.sulco2);
  if (TM.objeto == OBJ_CD) {
    // CD: reflexos de arco-íris que ficam parados enquanto o disco gira
    const uint16_t cores[] = {rgb(150, 230, 255), rgb(255, 170, 230), rgb(255, 240, 160), rgb(170, 255, 200)};
    for (int k = 0; k < 4; k++) {
      tela.fillArc(CX, CY, 110 - k * 10, 101 - k * 10, 25 + k * 4, 60 + k * 4, cores[k]);
      tela.fillArc(CX, CY, 110 - k * 10, 101 - k * 10, 205 + k * 4, 240 + k * 4, cores[(k + 2) % 4]);
    }
    tela.drawCircle(CX, CY, 112, TM.sec);
  } else {
    // Vinil: reflexos de luz
    tela.fillArc(CX, CY, 108, 70, 200, 230, TM.brilho);
    tela.fillArc(CX, CY, 108, 70, 20, 50, TM.brilho);
  }
  if (TM.objeto == OBJ_VITROLA) {
    // Braço da agulha, como numa vitrola antiga
    tela.fillCircle(194, 46, 13, TM.sec);
    tela.fillCircle(194, 46, 6, TM.trilha);
    tela.drawWedgeLine(194, 46, 188, 104, 4, 3, TM.sec);
    tela.fillRoundRect(181, 102, 14, 20, 3, TM.texto);
  }
}

void finalizaSelo() {
  const int c = TAM_ROTULO / 2;
  for (int y = 0; y < TAM_ROTULO; y++)
    for (int x = 0; x < TAM_ROTULO; x++) {
      int dx = x - c, dy = y - c;
      if (dx * dx + dy * dy > R_ROTULO * R_ROTULO) rotulo.drawPixel(x, y, TRANSPARENTE);
    }
  if (TM.objeto == OBJ_HUD) {
    rotulo.drawCircle(c, c, R_ROTULO, TM.dest);
    rotulo.drawCircle(c, c, R_ROTULO - 3, TM.sulco1);
    return;
  }
  if (TM.objeto == OBJ_CD) {
    rotulo.fillCircle(c, c, 20, rgb(225, 230, 236));  // anel de plástico transparente
    rotulo.drawCircle(c, c, 20, TM.sec);
    rotulo.fillCircle(c, c, 9, TM.fundo);               // furo grande do CD
    rotulo.drawCircle(c, c, R_ROTULO, TM.sec);
    return;
  }
  rotulo.drawCircle(c, c, R_ROTULO, TM.sulco1);
  rotulo.fillCircle(c, c, 5, TM.fundo);           // furo do meio
  rotulo.fillCircle(c, c - 48, 3, TM.seloTexto);  // pontinho para ver o giro
}

void seloPadrao() {
  rotulo.fillSprite(TM.selo);
  rotulo.setTextColor(TM.seloTexto);
  rotulo.setTextDatum(textdatum_t::middle_center);
  rotulo.setFont(TM.objeto == OBJ_VITROLA ? &fonts::FreeSerifBold9pt7b : &fonts::FreeSansBold9pt7b);
  rotulo.drawString("VINYL", TAM_ROTULO / 2, TAM_ROTULO / 2 - 18);
  rotulo.drawString("POD", TAM_ROTULO / 2, TAM_ROTULO / 2 + 18);
  finalizaSelo();
}

// Copia a capa recebida (120x120) para o selo e recorta em círculo
void aplicaCapa(const uint16_t *pixels) {
  memcpy(rotulo.getBuffer(), pixels, TAM_ROTULO * TAM_ROTULO * 2);
  finalizaSelo();
}

void desenhaDisco() {
  if (TM.objeto == OBJ_HUD) {
    // Dois anéis em segmentos girando em sentidos opostos; a capa fica parada
    tela.fillArc(CX, CY, 98, 91, 0, 360, TM.fundo);
    for (int k = 0; k < 6; k++) {
      float a = fmodf(angulo * 2 + k * 60, 360);
      tela.fillArc(CX, CY, 98, 91, a, a + 38, k == 0 ? TM.texto : TM.dest);
    }
    tela.fillArc(CX, CY, 70, 66, 0, 360, TM.fundo);
    for (int k = 0; k < 3; k++) {
      float a = fmodf(1080 - angulo * 3 + k * 120, 360);
      tela.fillArc(CX, CY, 70, 66, a, a + 70, TM.sulco1);
    }
    rotulo.pushRotateZoom(&tela, CX, CY, 0, 1.0f, 1.0f, TRANSPARENTE);
  } else {
    rotulo.pushRotateZoom(&tela, CX, CY, angulo, 1.0f, 1.0f, TRANSPARENTE);
  }
  if (!tocando) {
    uint16_t cor = TM.objeto == OBJ_CD ? TM.texto : rgb(255, 255, 255);
    tela.fillRoundRect(CX - 14, CY - 16, 9, 32, 2, cor);
    tela.fillRoundRect(CX + 5, CY - 16, 9, 32, 2, cor);
  }
}

void desenhaProgresso() {
  float fracao = 0;
  if (temMusica && duracaoMs > 0) {
    uint32_t p = progressoMs + (tocando ? millis() - momentoRecebido : 0);
    fracao = constrain((float)p / duracaoMs, 0.0f, 1.0f);
  }
  float fim = -90 + 360 * fracao;
  tela.fillArc(CX, CY, 119, 115, fim, 270, TM.trilha);
  if (fracao > 0.002f) tela.fillArc(CX, CY, 119, 115, -90, fim, TM.dest);
}

// =====================================================================
//  OUTRAS PÁGINAS
// =====================================================================
void paginaVolume() {
  tela.fillScreen(TM.fundo);
  titulo("VOLUME");
  mostrador(volume < 0 ? 0 : volume / 100.0f, TM.dest);
  textoCentro(volume < 0 ? String("--") : String(volume), CY + 4, TM.fNumero, TM.texto);
  textoCentro("gire a roda", 196, &fonts::Font2, TM.sec);
}

void paginaFila() {
  tela.fillScreen(TM.fundo);
  titulo("A SEGUIR");
  tela.drawCircle(CX, CY, 112, TM.trilha);
  if (filaTitulo.length()) {
    // quebra o título em até 2 linhas
    tela.setFont(TM.fTitulo);
    String t = filaTitulo, l1 = t, l2 = "";
    if (tela.textWidth(t) > 196) {
      int corte = -1;
      for (int i = 0; i < (int)t.length(); i++)
        if (t[i] == ' ' && tela.textWidth(t.substring(0, i)) <= 196) corte = i;
      if (corte > 0) { l1 = t.substring(0, corte); l2 = t.substring(corte + 1); }
    }
    textoCentro(l1, l2.length() ? 98 : 110, TM.fTitulo, TM.texto);
    if (l2.length()) textoCentro(l2, 126, TM.fTitulo, TM.texto);
    textoCentro(filaArtista, 158, TM.fTexto, TM.sec);
  } else {
    textoCentro("Fila vazia", CY, TM.fTitulo, TM.sec);
  }
  textoCentro("gire para pular", 196, &fonts::Font2, TM.sec);
}

int ultimoSegundoRelogio = -1;

// Hora atual = última hora recebida + tempo que passou desde então
bool horaAtual(struct tm &t) {
  if (horaH < 0) return false;
  uint32_t s = horaH * 3600UL + horaM * 60UL + horaS + (millis() - horaRecebidaEm) / 1000;
  t.tm_hour = (s / 3600) % 24;
  t.tm_min = (s / 60) % 60;
  t.tm_sec = s % 60;
  t.tm_mday = horaDia;
  t.tm_mon = horaMes - 1;
  return true;
}
void paginaRelogio(bool completo) {
  struct tm t;
  if (!horaAtual(t)) {
    if (completo) { tela.fillScreen(TM.fundo); textoCentro("acertando hora...", CY, &fonts::Font2, TM.sec); }
    return;
  }
  if (!completo && t.tm_sec == ultimoSegundoRelogio) return;
  ultimoSegundoRelogio = t.tm_sec;
  // Redesenha o mostrador inteiro só uma vez; depois apaga e redesenha os ponteiros
  static float hA = 0, mA = 0, sA = 0;
  if (completo) {
    tela.fillScreen(TM.fundo);
    for (int i = 0; i < 60; i++) {
      float a = i * 6 * DEG_TO_RAD;
      int r1 = (i % 5 == 0) ? 98 : 106;
      tela.drawLine(CX + sinf(a) * r1, CY - cosf(a) * r1, CX + sinf(a) * 112, CY - cosf(a) * 112,
                    (i % 5 == 0) ? TM.texto : TM.trilha);
    }
  } else {
    // apaga os ponteiros antigos
    tela.drawWedgeLine(CX, CY, CX + sinf(hA) * 55, CY - cosf(hA) * 55, 4, 2, TM.fundo);
    tela.drawWedgeLine(CX, CY, CX + sinf(mA) * 85, CY - cosf(mA) * 85, 3, 1.5f, TM.fundo);
    tela.drawLine(CX, CY, CX + sinf(sA) * 92, CY - cosf(sA) * 92, TM.fundo);
  }
  // data embaixo
  char data[12];
  strftime(data, sizeof(data), "%d/%m", &t);
  textoCentro(data, 172, TM.fTexto, TM.sec);
  hA = ((t.tm_hour % 12) * 30 + t.tm_min * 0.5f) * DEG_TO_RAD;
  mA = (t.tm_min * 6 + t.tm_sec * 0.1f) * DEG_TO_RAD;
  sA = t.tm_sec * 6 * DEG_TO_RAD;
  tela.drawWedgeLine(CX, CY, CX + sinf(hA) * 55, CY - cosf(hA) * 55, 4, 2, TM.texto);
  tela.drawWedgeLine(CX, CY, CX + sinf(mA) * 85, CY - cosf(mA) * 85, 3, 1.5f, TM.texto);
  tela.drawLine(CX, CY, CX + sinf(sA) * 92, CY - cosf(sA) * 92, TM.dest);
  tela.fillCircle(CX, CY, 5, TM.dest);
}

void paginaTimer() {
  tela.fillScreen(TM.fundo);
  titulo("TIMER");
  mostrador(timerSegundos / (120.0f * 60.0f), TM.dest);
  if (timerSegundos == 0) {
    textoCentro("desligado", CY, TM.fTitulo, TM.sec);
  } else {
    char t[8];
    snprintf(t, sizeof(t), "%lu", (unsigned long)((timerSegundos + 59) / 60));
    textoCentro(t, CY - 4, TM.fNumero, TM.texto);
    textoCentro("minutos", CY + 36, &fonts::Font2, TM.sec);
  }
  textoCentro("gire para ajustar", 196, &fonts::Font2, TM.sec);
}

void paginaModos() {
  tela.fillScreen(TM.fundo);
  titulo("MODOS");
  tela.drawCircle(CX, CY, 112, TM.trilha);
  const char *rep[] = {"nao", "playlist", "musica"};
  textoCentro("ALEATORIO", 84, &fonts::Font2, TM.sec);
  textoCentro(aleatorio ? "LIGADO" : "desligado", 106, TM.fTitulo, aleatorio ? TM.dest : TM.texto);
  textoCentro("REPETIR", 140, &fonts::Font2, TM.sec);
  textoCentro(rep[constrain(repetir, 0, 2)], 162, TM.fTitulo, repetir ? TM.dest : TM.texto);
  textoCentro("dir: aleatorio  esq: repetir", 200, &fonts::Font0, TM.sec);
}

void paginaSistema() {
  tela.fillScreen(TM.fundo);
  titulo("SISTEMA");
  mostrador(bateria / 100.0f, bateria > 20 ? TM.dest : TM.alerta);
  textoCentro(String(bateria) + "%", 92, TM.fGrande, TM.texto);
  textoCentro("bateria", 118, &fonts::Font2, TM.sec);
  int barras = rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : rssi > -90 ? 1 : 0;
  for (int i = 0; i < 4; i++) {
    int h = 6 + i * 5;
    int x = CX - 20 + i * 11;
    if (i < barras) tela.fillRect(x, 156 - h, 8, h, TM.texto);
    else tela.drawRect(x, 156 - h, 8, h, TM.trilha);
  }
  textoCentroL(aparelho.length() ? aparelho : String("sem aparelho"), 178, &fonts::Font2, TM.sec, 116);
  textoCentro(String("tema: ") + TM.nome + " (gire)", 198, &fonts::Font2, TM.dest);
  if (ipPrincipal.length()) textoCentro("config: " + ipPrincipal, 214, &fonts::Font0, TM.sec);
}

// Enquanto a principal está no modo de configuração
void paginaConfig() {
  tela.fillScreen(TM.fundo);
  tela.drawCircle(CX, CY, 112, TM.dest);
  titulo("CONFIGURACAO");
  textoCentro("Conecte o celular", 84, TM.fTexto, TM.texto);
  textoCentro("na rede:", 106, TM.fTexto, TM.texto);
  textoCentro(cfgRede, 134, TM.fTitulo, TM.dest);
  textoCentro("senha " + cfgSenha, 162, TM.fTexto, TM.texto);
  textoCentro("ou leia o QR da outra tela", 192, &fonts::Font2, TM.sec);
}

// Ainda não achou a placa principal
void paginaProcurando() {
  tela.fillScreen(TM.fundo);
  tela.drawCircle(CX, CY, 112, TM.trilha);
  textoCentro("procurando a", 104, TM.fTexto, TM.sec);
  textoCentro("placa principal...", 128, TM.fTexto, TM.sec);
}

void coracao() {
  // desenho de coração: "música curtida"
  tela.fillCircle(CX - 22, CY - 10, 26, TM.alerta);
  tela.fillCircle(CX + 22, CY - 10, 26, TM.alerta);
  tela.fillTriangle(CX - 46, CY + 2, CX + 46, CY + 2, CX, CY + 52, TM.alerta);
  textoCentro("CURTIDA!", 196, &fonts::FreeSansBold9pt7b, TM.texto);
}

void desenhaPagina() {
  precisaRedesenhar = false;
  if (!achouPrincipal) { paginaProcurando(); return; }
  if (modoConfig) { paginaConfig(); return; }
  if (millis() < curtiuAte) { tela.fillScreen(TM.fundo); coracao(); return; }
  switch (pagina) {
    case P_VINIL:   desenhaSulcos(); desenhaDisco(); desenhaProgresso(); break;
    case P_VOLUME:  paginaVolume(); break;
    case P_FILA:    paginaFila(); break;
    case P_RELOGIO: paginaRelogio(true); break;
    case P_TIMER:   paginaTimer(); break;
    case P_MODOS:   paginaModos(); break;
    case P_SISTEMA: paginaSistema(); break;
  }
}

// =====================================================================
//  MENSAGENS DA PLACA PRINCIPAL (ESP-NOW)
// =====================================================================
const uint8_t TODOS[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
struct Mensagem { char texto[251]; };
QueueHandle_t filaMensagens;

// Parear: guarda o endereço (MAC) da placa principal e ignora as outras
uint8_t macPrincipal[6];
bool pareada = false;
volatile bool salvarPareamento = false;
volatile uint32_t ultimaMsgPrincipal = 0;

// Capa chegando em pedaços: 120x120 pixels, 116 pixels por pedaço
const int PIXELS_POR_PEDACO = 116;
const int TOTAL_PEDACOS = (TAM_ROTULO * TAM_ROTULO + PIXELS_POR_PEDACO - 1) / PIXELS_POR_PEDACO;
uint16_t capaChegando[TAM_ROTULO * TAM_ROTULO];
volatile uint32_t pedacosOk[4];      // um bit por pedaço que já chegou
volatile uint8_t capaRecebendo = 0;
volatile uint32_t ultimoPedacoEm = 0;

int pedacosQueFaltam() {
  int n = 0;
  for (int i = 0; i < TOTAL_PEDACOS; i++) if (!(pedacosOk[i / 32] & (1UL << (i % 32)))) n++;
  return n;
}

// Roda dentro do Wi-Fi: só guarda o que chegou, quem trata é o loop
void recebeuDaPrincipal(const esp_now_recv_info_t *info, const uint8_t *dados, int tam) {
  if (tam < 1) return;
  bool ehPareamento = (tam == 1 && dados[0] == 'P');
  if (ehPareamento || !pareada) {
    if (!pareada || memcmp(macPrincipal, info->src_addr, 6) != 0) {
      memcpy(macPrincipal, info->src_addr, 6);
      pareada = true;
      salvarPareamento = true;
    }
  }
  if (memcmp(macPrincipal, info->src_addr, 6) != 0) return;  // outra placa: ignora
  ultimaMsgPrincipal = millis();

  if (dados[0] == 'J' && tam > 3) {  // pedaço da capa
    uint8_t id = dados[1], i = dados[2];
    if (i >= TOTAL_PEDACOS) return;
    if (id != capaRecebendo) {
      capaRecebendo = id;
      for (int k = 0; k < 4; k++) pedacosOk[k] = 0;
    }
    int inicio = i * PIXELS_POR_PEDACO;
    int bytes = min(tam - 3, (TAM_ROTULO * TAM_ROTULO - inicio) * 2);
    memcpy((uint8_t *)capaChegando + inicio * 2, dados + 3, bytes);
    pedacosOk[i / 32] = pedacosOk[i / 32] | (1UL << (i % 32));
    ultimoPedacoEm = millis();
    return;
  }
  Mensagem m;
  int n = min(tam, 250);
  memcpy(m.texto, dados, n);
  m.texto[n] = 0;
  xQueueSend(filaMensagens, &m, 0);
}

void paraPrincipal(const String &msg) {
  esp_now_send(TODOS, (const uint8_t *)msg.c_str(), min((size_t)msg.length(), (size_t)249));
}

// Pede a capa (toda ou só os pedaços que faltaram)
void cuidaDaCapa() {
  static uint32_t ultimoPedido = 0;
  uint32_t t = millis();
  if (capaAnunciada == 0) {
    if (capaDesenhada != 0) { capaDesenhada = 0; seloPadrao(); if (pagina == P_VINIL) precisaRedesenhar = true; }
    return;
  }
  if (capaAnunciada == capaDesenhada) return;
  if (capaRecebendo == capaAnunciada && pedacosQueFaltam() == 0) {
    aplicaCapa(capaChegando);
    capaDesenhada = capaAnunciada;
    if (pagina == P_VINIL && !modoNoite) desenhaDisco();
    return;
  }
  if ((int32_t)(t - ultimoPedacoEm) < 400 || t - ultimoPedido < 1500) return;  // ainda chegando
  ultimoPedido = t;
  if (capaRecebendo != capaAnunciada || pedacosQueFaltam() > 40) {
    paraPrincipal("W," + String(capaAnunciada) + ",*");
  } else {
    String pedido = "W," + String(capaAnunciada);
    for (int i = 0; i < TOTAL_PEDACOS; i++)
      if (!(pedacosOk[i / 32] & (1UL << (i % 32)))) pedido += "," + String(i);
    paraPrincipal(pedido);
  }
}

// Pega o pedaço n de "X,a,b,c"
String parte(const String &s, int n, char sep) {
  int ini = 0;
  for (int i = 0; i < n; i++) { ini = s.indexOf(sep, ini) + 1; if (ini == 0) return ""; }
  int fim = s.indexOf(sep, ini);
  return fim < 0 ? s.substring(ini) : s.substring(ini, fim);
}

void processa(const String &m) {
  char tipo = m[0];
  switch (tipo) {
    case 'M': {  // troca de página
      if (modoConfig) { modoConfig = false; precisaRedesenhar = true; }
      int p = parte(m, 1, ',').toInt();
      if (p != pagina && p >= 0 && p < TOTAL_PAGINAS) { pagina = p; precisaRedesenhar = true; }
      break;
    }
    case 'S': {  // estado da música
      bool novo = parte(m, 1, ',').toInt() == 1;
      progressoMs = parte(m, 2, ',').toInt();
      duracaoMs = parte(m, 3, ',').toInt();
      momentoRecebido = millis();
      temMusica = true;
      if (novo != tocando) { tocando = novo; if (pagina == P_VINIL) desenhaDisco(); }
      break;
    }
    case 'X':  // nada tocando
      if (temMusica) { temMusica = false; tocando = false; if (pagina == P_VINIL) precisaRedesenhar = true; }
      break;
    case 'H': {  // tema
      int n = parte(m, 1, ',').toInt();
      if (n != temaAtual && n >= 0 && n < TOTAL_TEMAS) {
        temaAtual = n;
        if (capaDesenhada) aplicaCapa(capaChegando); else seloPadrao();
        precisaRedesenhar = true;
      }
      break;
    }
    case 'I': capaAnunciada = parte(m, 1, ',').toInt(); break;
    case 'T':
      horaH = parte(m, 1, ',').toInt(); horaM = parte(m, 2, ',').toInt(); horaS = parte(m, 3, ',').toInt();
      horaDia = parte(m, 4, ',').toInt(); horaMes = parte(m, 5, ',').toInt();
      horaRecebidaEm = millis();
      break;
    case 'G': {  // principal no modo configuração
      String r = parte(m, 1, ','), sn = parte(m, 2, ',');
      if (!modoConfig || r != cfgRede) { modoConfig = true; cfgRede = r; cfgSenha = sn; precisaRedesenhar = true; }
      break;
    }
    case 'V': {
      int v = parte(m, 1, ',').toInt();
      if (v != volume) { volume = v; if (pagina == P_VOLUME) precisaRedesenhar = true; }
      break;
    }
    case 'Q': {
      String resto = m.substring(2);
      String t = parte(resto, 0, '|'), a = parte(resto, 1, '|');
      if (t != filaTitulo || a != filaArtista) { filaTitulo = t; filaArtista = a; if (pagina == P_FILA) precisaRedesenhar = true; }
      break;
    }
    case 'Z': {
      uint32_t s = parte(m, 1, ',').toInt();
      // redesenha quando muda o minuto (ou liga/desliga)
      if ((s + 59) / 60 != (timerSegundos + 59) / 60) { timerSegundos = s; if (pagina == P_TIMER) precisaRedesenhar = true; }
      timerSegundos = s;
      break;
    }
    case 'R': {
      bool al = parte(m, 1, ',').toInt() == 1;
      int re = parte(m, 2, ',').toInt();
      if (al != aleatorio || re != repetir) { aleatorio = al; repetir = re; if (pagina == P_MODOS) precisaRedesenhar = true; }
      break;
    }
    case 'Y': {
      int b = parte(m, 1, ',').toInt(), r = parte(m, 2, ',').toInt();
      String ap = parte(m, 3, ','), ip = parte(m, 4, ',');
      bool mudou = abs(b - bateria) >= 1 || ap != aparelho || abs(r - rssi) > 8 || ip != ipPrincipal;
      bateria = b; rssi = r; aparelho = ap; ipPrincipal = ip;
      if (mudou && pagina == P_SISTEMA) precisaRedesenhar = true;
      break;
    }
    case 'N': {
      bool n = parte(m, 1, ',').toInt() == 1;
      if (n != modoNoite) { modoNoite = n; tela.setBrightness(n ? 0 : 220); if (!n) precisaRedesenhar = true; }
      break;
    }
    case 'K':  // curtiu a música
      curtiuAte = millis() + 1500;
      precisaRedesenhar = true;
      break;
  }
}

// =====================================================================
//  SETUP e LOOP
// =====================================================================
void setup() {
  Serial.begin(115200);
  filaMensagens = xQueueCreate(10, sizeof(Mensagem));

  tela.init();
  tela.setBrightness(220);
  rotulo.setColorDepth(16);
  rotulo.createSprite(TAM_ROTULO, TAM_ROTULO);
  seloPadrao();
  desenhaPagina();

  // Lembra com qual placa principal pareou
  memoria.begin("disco", false);
  if (memoria.getBytes("mac", macPrincipal, 6) == 6) pareada = true;

  // Sem Wi-Fi de casa: só o rádio ligado para o ESP-NOW
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_ps(WIFI_PS_NONE);
  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(recebeuDaPrincipal);
    esp_now_peer_info_t par = {};
    memcpy(par.peer_addr, TODOS, 6);
    par.channel = 0;   // 0 = canal atual do rádio
    par.ifidx = WIFI_IF_STA;
    par.encrypt = false;
    esp_now_add_peer(&par);
  }
}

// A principal fala no canal de rádio do Wi-Fi dela. Enquanto não ouve
// nada, esta placa vai trocando de canal (1 a 13) até achar.
void procuraCanal() {
  static uint8_t canal = 1;
  static uint32_t trocouEm = 0;
  uint32_t t = millis();
  bool ouvindo = ultimaMsgPrincipal && (int32_t)(t - ultimaMsgPrincipal) < 4000;
  if (ouvindo) {
    if (!achouPrincipal) { achouPrincipal = true; precisaRedesenhar = true; }
    return;
  }
  if (achouPrincipal && (int32_t)(t - ultimaMsgPrincipal) > 15000) { achouPrincipal = false; precisaRedesenhar = true; }
  if (t - trocouEm > 1200) {
    trocouEm = t;
    canal = canal % 13 + 1;
    esp_wifi_set_channel(canal, WIFI_SECOND_CHAN_NONE);
  }
}

void loop() {
  static uint32_t ultimoQuadro = 0, ultimoAnel = 0;
  static bool estavaCurtindo = false;
  uint32_t t = millis();

  Mensagem m;
  while (xQueueReceive(filaMensagens, &m, 0) == pdTRUE) processa(String(m.texto));

  procuraCanal();
  if (salvarPareamento) { salvarPareamento = false; memoria.putBytes("mac", macPrincipal, 6); }
  static uint32_t ultimoOi = 0;
  if (achouPrincipal && t - ultimoOi > 3000) { ultimoOi = t; paraPrincipal("O"); }
  if (achouPrincipal && !modoConfig) cuidaDaCapa();

  // Fim do coração de "curtida": volta para a página
  bool curtindo = t < curtiuAte;
  if (estavaCurtindo && !curtindo) precisaRedesenhar = true;
  estavaCurtindo = curtindo;

  if (modoNoite) { delay(20); return; }
  if (precisaRedesenhar) desenhaPagina();
  if (curtindo) { delay(10); return; }

  if (!achouPrincipal || modoConfig) { delay(10); return; }
  if (pagina == P_VINIL) {
    if (tocando && t - ultimoQuadro >= 33) {
      float dt = (t - ultimoQuadro) / 1000.0f;
      if (dt > 0.2f) dt = 0.033f;
      ultimoQuadro = t;
      angulo += ROTACOES_POR_MINUTO * 6.0f * dt;
      if (angulo >= 360) angulo -= 360;
      desenhaDisco();
    } else if (!tocando) {
      ultimoQuadro = t;
    }
    if (t - ultimoAnel > 1000) { ultimoAnel = t; desenhaProgresso(); }
  } else if (pagina == P_RELOGIO) {
    paginaRelogio(false);
  }
  delay(2);
}
