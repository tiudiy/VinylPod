// =====================================================================
//  VINYL POD - TELA REDONDA (placa ESP32-2424S012, ESP32-C3)
//  Não precisa configurar nada aqui: sem Wi-Fi, sem senha.
//  A hora, a capa e todo o resto chegam da placa principal.
// =====================================================================
#pragma once

// Tela redonda GC9A01 (já soldada, NÃO mexa)
#define PIN_LCD_SCLK 6
#define PIN_LCD_MOSI 7
#define PIN_LCD_DC   2
#define PIN_LCD_CS  10
#define PIN_LCD_BL   3

// Velocidade do disco (33 = LP, 45 = compacto)
#define ROTACOES_POR_MINUTO 33.3f
