#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s_std.h>
#include <math.h>
#include "TelaK10.h"
#include "RedeK10.h"

// Pinos I2S do alto-falante da K10
#define K10_I2S_MCLK    3
#define K10_I2S_BCLK    0
#define K10_I2S_LRCK    38
#define K10_I2S_DOUT    45
#define K10_SAMPLE_RATE 16000

VisorK10          visor;
Tela              telaPrincipal(PRETO);
RedeK10           rede("Configurar-K10", -3 * 3600);
i2s_chan_handle_t i2sTxHandle = NULL;

// ============================================================================
// Som de confirmação (próximo candidato a virar a biblioteca AudioK10)
// ============================================================================

void setAmplificadorK10(bool ligado) {
  Wire.beginTransmission(0x20);
  Wire.write(0x03);
  Wire.write(ligado ? 0x80 : 0x00);
  Wire.endTransmission();
}

void iniciarAudioK10() {
  Wire.beginTransmission(0x20);
  Wire.write(0x07);
  Wire.write(0x7F);
  Wire.endTransmission();
  setAmplificadorK10(false);

  i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chan_cfg.auto_clear = true;
  i2s_new_channel(&chan_cfg, &i2sTxHandle, NULL);

  i2s_std_config_t std_cfg = {
    .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(K10_SAMPLE_RATE),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
      .mclk = (gpio_num_t)K10_I2S_MCLK,
      .bclk = (gpio_num_t)K10_I2S_BCLK,
      .ws   = (gpio_num_t)K10_I2S_LRCK,
      .dout = (gpio_num_t)K10_I2S_DOUT,
      .din  = I2S_GPIO_UNUSED,
      .invert_flags = { false, false, false }
    }
  };

  i2s_channel_init_std_mode(i2sTxHandle, &std_cfg);
  i2s_channel_enable(i2sTxHandle);
}

void tocarNotaI2S(float freqHz, uint16_t duracaoMs, float volume = 0.35f) {
  if (!i2sTxHandle || duracaoMs == 0) return;
  const uint32_t total = (K10_SAMPLE_RATE * duracaoMs) / 1000;
  if (total == 0) return;

  uint32_t fade = (K10_SAMPLE_RATE * 15) / 1000;
  if (fade > total / 2) fade = total / 2;

  int16_t buf[256 * 2];
  size_t escritos = 0;

  for (uint32_t idx = 0; idx < total; idx += 256) {
    uint32_t lote = (total - idx > 256) ? 256 : (total - idx);
    for (uint32_t i = 0; i < lote; i++) {
      uint32_t pos = idx + i;
      float env = 1.0f;
      if (fade > 0) {
        if (pos < fade) env = (float)pos / fade;
        else if (pos >= total - fade) env = (float)(total - pos) / fade;
      }
      int16_t amostra = (int16_t)(sinf(2.0f * M_PI * freqHz * ((float)pos / K10_SAMPLE_RATE)) * 32767.0f * volume * env);
      buf[i * 2] = amostra;
      buf[i * 2 + 1] = amostra;
    }
    i2s_channel_write(i2sTxHandle, buf, lote * 2 * sizeof(int16_t), &escritos, portMAX_DELAY);
  }
}

void tocarConfirmacaoWiFi() {
  setAmplificadorK10(true);
  delay(15);
  tocarNotaI2S(1046.50f, 100);
  tocarNotaI2S(1318.51f, 100);
  tocarNotaI2S(1567.98f, 180, 0.40f);
  int16_t silencio[256 * 2] = {0};
  size_t escritos = 0;
  i2s_channel_write(i2sTxHandle, silencio, sizeof(silencio), &escritos, portMAX_DELAY);
  setAmplificadorK10(false);
}

// ============================================================================
// Programa Principal (Leitura direta como no Blockly)
// ============================================================================

void setup() {
  Serial.begin(115200);
  Wire.begin();

  visor.iniciar(true);
  iniciarAudioK10();
  visor.definirHora(0, 0);
  visor.definirStatusConexao(false, false);

  telaPrincipal.configurarZona(0, 10,  32, 220, 30);
  telaPrincipal.configurarZona(1, 10,  68, 220, 38);
  telaPrincipal.configurarZona(2, 10, 114, 220, 86);
  telaPrincipal.configurarZona(3, 10, 208, 220, 48);
  telaPrincipal.configurarZona(4, 10, 274, 220, 36);

  telaPrincipal.em(0).fonte(FONTE_M).alinhar(CENTRO, MEIO);
  telaPrincipal.em(1).fonte(FONTE_P).alinhar(CENTRO, MEIO).ajuste(FIT);
  telaPrincipal.em(2).fonte(FONTE_G).alinhar(CENTRO, MEIO).ajuste(FIT);
  telaPrincipal.em(3).fonte(FONTE_P).alinhar(CENTRO, MEIO).ajuste(FIT);
  telaPrincipal.em(4).fonte(FONTE_P).alinhar(CENTRO, MEIO).ajuste(FIT);

  visor.adicionarTela(telaPrincipal);

  rede.iniciar(); // Carrega o Wi-Fi salvo ou abre o portal automaticamente
}

void loop() {
  rede.atualizar();

  // Atualiza a tela e toca o som somente quando o estado da rede mudar
  if (rede.mudouStatus()) {
    if (rede.emPortal()) {
      visor.definirStatusConexao(false, false);
      telaPrincipal.em(0).cor(AMARELO).escrever("CONFIGURAR WI-FI");
      telaPrincipal.em(1).cor(VERDE, CINZA_ESC).escrever("Portal Web Ativo!");
      telaPrincipal.em(2).cor(CIANO, 0x101820).fonte(FONTE_M).escrever("1. Conecte no Wi-Fi:\n" + rede.nomeAP());
      telaPrincipal.em(3).cor(BRANCO, PRETO).escrever("2. Abra no navegador:\n" + rede.ipPortal());
      telaPrincipal.em(4).cor(CINZA).escrever(rede.ssid().length() > 0 ? "[B] Cancelar" : "Aguardando celular...");
    }
    else if (rede.conectando()) {
      visor.definirStatusConexao(false, false);
      telaPrincipal.em(0).cor(CIANO).escrever("REDE & RELÓGIO");
      telaPrincipal.em(1).cor(AMARELO, CINZA_ESC).escrever("Conectando: " + rede.ssid());
      telaPrincipal.em(2).cor(CINZA, 0x101820).fonte(FONTE_G).escrever("--:--:--\n--/--/----");
      telaPrincipal.em(3).cor(CINZA, PRETO).escrever("Aguardando roteador...");
      telaPrincipal.em(4).cor(CIANO).escrever("[B] Trocar Rede Wi-Fi");
    }
    else if (rede.conectado()) {
      visor.definirStatusConexao(true, false);
      telaPrincipal.em(1).cor(VERDE, CINZA_ESC).escrever("Wi-Fi: " + rede.ssid());
      telaPrincipal.em(3).cor(AMARELO, PRETO).escrever("Sincronizando NTP...");
      telaPrincipal.em(4).cor(CIANO).escrever("[A] Som/Hora  [B] Rede");
      visor.atualizar();
      tocarConfirmacaoWiFi();
    }
  }

  // Atualiza relógio central a cada segundo
  if (rede.mudouSegundo()) {
    telaPrincipal.em(2).cor(BRANCO, 0x101820).fonte(FONTE_G).escrever(rede.horaFormatada() + "\n" + rede.dataFormatada());
    telaPrincipal.em(3).cor(VERDE, PRETO).escrever("IP: " + rede.ip());
  }

  // Atualiza barra superior a cada minuto
  if (rede.mudouMinuto()) {
    visor.definirHora(rede.hora(), rede.minuto());
  }

  // Botões físicos A e B
  if (visor.clicouA() && rede.conectado()) {
    tocarConfirmacaoWiFi();
    rede.sincronizarHora();
  }

  if (visor.clicouB()) {
    if (rede.emPortal() && rede.ssid().length() > 0) {
      rede.reconectar();
    } else {
      telaPrincipal.em(1).cor(CINZA, CINZA_ESC).escrever("Abrindo portal...");
      visor.atualizar();
      rede.abrirPortal();
    }
  }

  visor.atualizar();
}