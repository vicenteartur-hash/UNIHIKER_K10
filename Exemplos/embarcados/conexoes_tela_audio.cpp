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
  uint8_t estado = 0;
  Wire.beginTransmission(0x20);
  Wire.write(0x03);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom((uint8_t)0x20, (uint8_t)1) == 1) {
    estado = Wire.read();
  }
  if (ligado) estado |= 0x80;
  else        estado &= ~0x80;

  Wire.beginTransmission(0x20);
  Wire.write(0x03);
  Wire.write(estado);
  Wire.endTransmission();
}

void iniciarAudioK10() {
  uint8_t config = 0x7F;
  Wire.beginTransmission(0x20);
  Wire.write(0x07);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom((uint8_t)0x20, (uint8_t)1) == 1) {
    config = Wire.read() & ~0x80; // Configura apenas o bit 7 (amplificador) como saída
  }
  Wire.beginTransmission(0x20);
  Wire.write(0x07);
  Wire.write(config);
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
// Programa Principal
// ============================================================================

void setup() {
  Serial.begin(115200);

  // 1. Moldura fixa estilo celular (barra superior + rodapé)
  visor.iniciar(true);
  visor.definirHora(12, 0);
  visor.definirStatusConexao(false, false);
  visor.rodape("[B] Trocar Rede Wi-Fi", CIANO);

  iniciarAudioK10();

  // 2. Conteúdo declarativo da janela central (altura e maior fonte automáticas)
  telaPrincipal.linha(1, LABEL,  "REDE & RELÓGIO",         AZUL_CLARO);
  telaPrincipal.linha(2, STATUS, "Iniciando...",           AMARELO, CINZA_ESC);
  telaPrincipal.linha(3, VALOR,  "--:--:--\n--/--/----",   CINZA,   0x101820);
  telaPrincipal.linha(4, LABEL,  "Aguardando roteador...", CINZA);

  visor.mostrarTela(telaPrincipal);

  // 3. Inicia o gerenciador de Wi-Fi / Portal / NTP
  rede.iniciar();
}

void loop() {
  rede.atualizar();

  // Atualiza a tela e toca o som somente quando o estado da rede mudar
  if (rede.mudouStatus()) {
    if (rede.emPortal()) {
      visor.definirStatusConexao(false, false);
      telaPrincipal.atualizar(1, "CONFIGURAR WI-FI", AMARELO);
      telaPrincipal.atualizar(2, "Portal Web Ativo!", VERDE, CINZA_ESC);
      telaPrincipal.atualizar(3, "1. Conecte no Wi-Fi:\n" + rede.nomeAP(), CIANO, 0x101820);
      telaPrincipal.atualizar(4, "2. Abra no navegador:\n" + rede.ipPortal(), BRANCO, PRETO);
      visor.rodape(rede.ssid().length() > 0 ? "[B] Cancelar" : "Aguardando celular...", CINZA);
    }
    else if (rede.conectando()) {
      visor.definirStatusConexao(false, false);
      telaPrincipal.atualizar(1, "REDE & RELÓGIO", AZUL_CLARO);
      telaPrincipal.atualizar(2, "Conectando: " + rede.ssid(), AMARELO, CINZA_ESC);
      telaPrincipal.atualizar(3, "--:--:--\n--/--/----", CINZA, 0x101820);
      telaPrincipal.atualizar(4, "Aguardando roteador...", CINZA, PRETO);
      visor.rodape("[B] Trocar Rede Wi-Fi", CIANO);
    }
    else if (rede.conectado()) {
      visor.definirStatusConexao(true, false);
      telaPrincipal.atualizar(1, "REDE & RELÓGIO", AZUL_CLARO);
      telaPrincipal.atualizar(2, "Wi-Fi: " + rede.ssid(), VERDE, CINZA_ESC);
      telaPrincipal.atualizar(4, "Sincronizando NTP...", AMARELO, PRETO);
      visor.rodape("[A] Som/Hora   [B] Rede", CIANO);
      visor.atualizar();
      tocarConfirmacaoWiFi();
    }
  }

  // Atualiza relógio central a cada segundo
  if (rede.mudouSegundo()) {
    telaPrincipal.atualizar(3, rede.horaFormatada() + "\n" + rede.dataFormatada(), BRANCO, 0x101820);
    telaPrincipal.atualizar(4, "IP: " + rede.ip(), VERDE, PRETO);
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
      telaPrincipal.atualizar(2, "Abrindo portal...", CINZA, CINZA_ESC);
      visor.atualizar();
      rede.abrirPortal();
    }
  }

  visor.atualizar();
}