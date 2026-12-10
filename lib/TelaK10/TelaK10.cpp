#include "TelaK10.h"

#define XL9535_ADDR       0x20
#define XL9535_INPUT_P0   0x00
#define XL9535_INPUT_P1   0x01
#define XL9535_OUTPUT_P0  0x02
#define XL9535_CONFIG_P0  0x06
#define XL9535_CONFIG_P1  0x07

// ============================================================================
// Implementação da classe Tela
// ============================================================================

Tela::Tela(uint32_t corFundo) : _corFundoTela(corFundo) {}

void Tela::garantirZona(uint8_t id) {
  if (id >= _zonas.size()) {
    _zonas.resize(id + 1);
  }
}

Tela& Tela::configurarZona(uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h) {
  garantirZona(id);
  _zonaSelecionada = id;
  ZonaTexto& z = _zonas[id];
  z.x = x;
  z.y = y;
  z.w = w;
  z.h = h;
  z.corFundo = _corFundoTela;
  z.configurada = true;
  z.suja = true;
  return *this;
}

Tela& Tela::em(uint8_t id) {
  garantirZona(id);
  _zonaSelecionada = id;
  return *this;
}

Tela& Tela::cor(uint32_t corTexto, uint32_t corFundo) {
  ZonaTexto& z = _zonas[_zonaSelecionada];
  if (z.corTexto != corTexto || z.corFundo != corFundo) {
    z.corTexto = corTexto;
    z.corFundo = corFundo;
    z.suja = true;
  }
  return *this;
}

Tela& Tela::cor(uint32_t corTexto) {
  ZonaTexto& z = _zonas[_zonaSelecionada];
  if (z.corTexto != corTexto) {
    z.corTexto = corTexto;
    z.suja = true;
  }
  return *this;
}

Tela& Tela::alinhar(AlinhamentoH h, AlinhamentoV v) {
  ZonaTexto& z = _zonas[_zonaSelecionada];
  if (z.alinhH != h || z.alinhV != v) {
    z.alinhH = h;
    z.alinhV = v;
    z.suja = true;
  }
  return *this;
}

Tela& Tela::ajuste(ModoAjuste modo) {
  ZonaTexto& z = _zonas[_zonaSelecionada];
  if (z.ajuste != modo) {
    z.ajuste = modo;
    z.suja = true;
  }
  return *this;
}

Tela& Tela::fonte(TamanhoFonte tam) {
  ZonaTexto& z = _zonas[_zonaSelecionada];
  if (z.fonte != tam) {
    z.fonte = tam;
    z.suja = true;
  }
  return *this;
}

Tela& Tela::piscar(bool ativo, uint16_t intervaloMs) {
  ZonaTexto& z = _zonas[_zonaSelecionada];
  if (z.piscando != ativo || z.intervaloPisca != intervaloMs) {
    z.piscando = ativo;
    z.intervaloPisca = intervaloMs;
    if (!ativo) z.visivel = true;
    z.suja = true;
  }
  return *this;
}

Tela& Tela::escrever(const char* texto) {
  ZonaTexto& z = _zonas[_zonaSelecionada];
  String novoTexto = texto ? String(texto) : String("");
  if (z.textoAtual != novoTexto) {
    z.textoAtual = novoTexto;
    z.suja = true;
  }
  return *this;
}

Tela& Tela::escrever(const String& texto) {
  return escrever(texto.c_str());
}

Tela& Tela::escrever(int valor) {
  return escrever(String(valor).c_str());
}

Tela& Tela::escrever(float valor, uint8_t casasDecimais) {
  return escrever(String(valor, (unsigned int)casasDecimais).c_str());
}

Tela& Tela::limparZona() {
  return escrever("");
}

void Tela::marcarTodasSujas() {
  for (auto& z : _zonas) {
    z.suja = true;
  }
}

// ============================================================================
// Implementação da classe VisorK10
// ============================================================================

VisorK10::VisorK10() {}

void VisorK10::iniciarExpansorI2C() {
  Wire.begin(47, 48);

  // Port 0: bit 0 (eLCD_BLK) como saída (0), demais bits (incluindo bit 2 KeyB) como entrada (1) -> 0xFE
  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_CONFIG_P0);
  Wire.write(0xFE);
  Wire.endTransmission();

  // Port 1: todos como entrada (1), incluindo bit 4 (pino 12 = eP5_KeyA) -> 0xFF
  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_CONFIG_P1);
  Wire.write(0xFF);
  Wire.endTransmission();

  brilhoTela(true);
}

void VisorK10::brilhoTela(bool ligado) {
  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_OUTPUT_P0);
  Wire.write(ligado ? 0x01 : 0x00);
  Wire.endTransmission();
}

void VisorK10::lerBotoesI2C() {
  if (millis() - _ultimoDebounce < 25) return;
  _ultimoDebounce = millis();

  // Lê Port 0 (Bit 2 = eP11_KeyB)
  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_INPUT_P0);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(XL9535_ADDR, 1) == 1) {
    uint8_t p0 = Wire.read();
    bool atualB = ((p0 & (1 << 2)) == 0);
    if (atualB && !_estadoAntB) _cliqueB = true;
    _estadoAntB = atualB;
  }

  // Lê Port 1 (Bit 4 = pino 12 = eP5_KeyA)
  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_INPUT_P1);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(XL9535_ADDR, 1) == 1) {
    uint8_t p1 = Wire.read();
    bool atualA = ((p1 & (1 << 4)) == 0);
    if (atualA && !_estadoAntA) _cliqueA = true;
    _estadoAntA = atualA;
  }
}

bool VisorK10::clicouA() {
  if (_cliqueA) {
    _cliqueA = false;
    return true;
  }
  return false;
}

bool VisorK10::clicouB() {
  if (_cliqueB) {
    _cliqueB = false;
    return true;
  }
  return false;
}

void VisorK10::iniciar(bool mostrarBarraStatus) {
  _barraAtiva = mostrarBarraStatus;
  iniciarExpansorI2C();

  _tft.init();
  _tft.setRotation(0); // Orientação vertical validada (240x320)
  _tft.fillScreen(PRETO);
  _ultimoTickRelogio = millis();
  _barraSuja = true;
}

int VisorK10::adicionarTela(Tela& tela) {
  _paginas.push_back(&tela);
  if (_paginaAtual == -1) {
    mostrarTela(0);
  } else {
    _barraSuja = true;
  }
  return _paginas.size() - 1;
}

void VisorK10::mostrarTela(uint8_t indice) {
  if (indice >= _paginas.size()) return;
  _paginaAtual = indice;

  Tela* t = _paginas[_paginaAtual];
  int16_t yInicio = _barraAtiva ? 24 : 0;
  _tft.fillRect(0, yInicio, 240, 320 - yInicio, t->_corFundoTela);

  t->marcarTodasSujas();
  _barraSuja = true;
}

void VisorK10::proximaTela() {
  if (_paginas.empty()) return;
  mostrarTela((_paginaAtual + 1) % _paginas.size());
}

void VisorK10::telaAnterior() {
  if (_paginas.empty()) return;
  int anterior = (_paginaAtual - 1 < 0) ? (_paginas.size() - 1) : (_paginaAtual - 1);
  mostrarTela(anterior);
}

void VisorK10::definirHora(uint8_t hora, uint8_t minuto) {
  _hora = hora % 24;
  _minuto = minuto % 60;
  _ultimoTickRelogio = millis();
  _barraSuja = true;
}

void VisorK10::definirStatusConexao(bool wifi, bool bluetooth) {
  if (_wifiConectado != wifi || _btConectado != bluetooth) {
    _wifiConectado = wifi;
    _btConectado = bluetooth;
    _barraSuja = true;
  }
}

void VisorK10::desenharBarraStatus() {
  if (!_barraAtiva || !_barraSuja) return;
  _barraSuja = false;

  _tft.fillRect(0, 0, 240, 24, CINZA_ESC);
  _tft.drawFastHLine(0, 23, 240, 0x343A46);

  // Relógio HH:MM à esquerda
  char relogio[8];
  snprintf(relogio, sizeof(relogio), "%02d:%02d", _hora, _minuto);
  _tft.setFont(&fonts::DejaVu12);
  _tft.setTextSize(1.0f, 1.0f);
  _tft.setTextColor(BRANCO, CINZA_ESC);
  _tft.setTextDatum(lgfx::middle_left);
  _tft.drawString(relogio, 8, 12);

  // Indicador de página no centro
  if (!_paginas.empty()) {
    char pag[12];
    snprintf(pag, sizeof(pag), "%d/%d", _paginaAtual + 1, (int)_paginas.size());
    _tft.setTextColor(CIANO, CINZA_ESC);
    _tft.setTextDatum(lgfx::middle_center);
    _tft.drawString(pag, 120, 12);
  }

  // Indicadores Wi-Fi e Bluetooth à direita
  _tft.setTextDatum(lgfx::middle_right);
  _tft.setTextColor(_wifiConectado ? VERDE : CINZA, CINZA_ESC);
  _tft.drawString("WiFi", 206, 12);

  _tft.setTextColor(_btConectado ? CIANO : CINZA, CINZA_ESC);
  _tft.drawString("BT", 232, 12);
}

const lgfx::IFont* VisorK10::obterFonteLGFX(TamanhoFonte tam) {
  switch (tam) {
    case FONTE_P: return &fonts::DejaVu12;
    case FONTE_G: return &fonts::DejaVu24;
    case FONTE_M:
    default:      return &fonts::DejaVu18;
  }
}

void VisorK10::renderizarZona(ZonaTexto& z) {
  if (!z.configurada) return;

  // Atualiza temporizador de pisca se ativo
  if (z.piscando && (millis() - z.ultimoPisca >= z.intervaloPisca)) {
    z.ultimoPisca = millis();
    z.visivel = !z.visivel;
    z.suja = true;
  }

  if (!z.suja) return;
  z.suja = false;

  // Limpa somente a área exata da zona (zero cintilação no restante da tela)
  _tft.setClipRect(z.x, z.y, z.w, z.h);
  _tft.fillRect(z.x, z.y, z.w, z.h, z.corFundo);

  // Zona vazia ou oculta no ciclo de pisca permanece limpa silenciosamente
  if (z.textoAtual.length() == 0 || !z.visivel) {
    _tft.clearClipRect();
    return;
  }

  _tft.setFont(obterFonteLGFX(z.fonte));
  _tft.setTextColor(z.corTexto, z.corFundo);

  float escala = 1.0f;
  int16_t margem = 4;
  int16_t larguraUtil = z.w - (margem * 2);

  // Separa linhas por '\n' ou quebra automática no modo QUEBRAR
  std::vector<String> linhas;
  String resto = z.textoAtual;

  while (resto.length() > 0) {
    int quebraManual = resto.indexOf('\n');
    String bloco = (quebraManual >= 0) ? resto.substring(0, quebraManual) : resto;
    resto = (quebraManual >= 0) ? resto.substring(quebraManual + 1) : "";

    if (z.ajuste == QUEBRAR && larguraUtil > 10) {
      String linhaAtual = "";
      int inicioPalavra = 0;
      while (inicioPalavra < (int)bloco.length()) {
        int espaco = bloco.indexOf(' ', inicioPalavra);
        String palavra = (espaco >= 0) ? bloco.substring(inicioPalavra, espaco) : bloco.substring(inicioPalavra);
        inicioPalavra = (espaco >= 0) ? espaco + 1 : bloco.length();

        String tentativa = (linhaAtual.length() == 0) ? palavra : (linhaAtual + " " + palavra);
        if (_tft.textWidth(tentativa) <= larguraUtil || linhaAtual.length() == 0) {
          linhaAtual = tentativa;
        } else {
          linhas.push_back(linhaAtual);
          linhaAtual = palavra;
        }
      }
      linhas.push_back(linhaAtual);
    } else {
      linhas.push_back(bloco);
    }
  }

  // No modo FIT, reduz proporcionalmente se a maior linha ultrapassar a largura da zona
  if (z.ajuste == FIT && larguraUtil > 10) {
    int32_t maiorLargura = 0;
    for (const auto& l : linhas) {
      int32_t w = _tft.textWidth(l);
      if (w > maiorLargura) maiorLargura = w;
    }
    if (maiorLargura > larguraUtil) {
      escala = (float)larguraUtil / (float)maiorLargura;
      if (escala < 0.45f) escala = 0.45f;
    }
  }

  _tft.setTextSize(escala, escala);
  int16_t altLinha = _tft.fontHeight();
  int16_t altTotal = altLinha * linhas.size();

  // Calcula Y inicial conforme alinhamento vertical
  int16_t yCursor = z.y + margem;
  if (z.alinhV == MEIO) {
    yCursor = z.y + (z.h - altTotal) / 2;
  } else if (z.alinhV == BASE) {
    yCursor = z.y + z.h - altTotal - margem;
  }

  // Calcula X âncora conforme alinhamento horizontal
  int16_t xAncora = z.x + margem;
  lgfx::textdatum_t datum = lgfx::top_left;
  if (z.alinhH == CENTRO) {
    xAncora = z.x + (z.w / 2);
    datum = lgfx::top_center;
  } else if (z.alinhH == DIREITA) {
    xAncora = z.x + z.w - margem;
    datum = lgfx::top_right;
  }

  _tft.setTextDatum(datum);
  for (const auto& l : linhas) {
    _tft.drawString(l, xAncora, yCursor);
    yCursor += altLinha;
  }

  _tft.clearClipRect();
}

void VisorK10::atualizar() {
  lerBotoesI2C();

  // Avança o relógio interno a cada 60 segundos
  if (_barraAtiva && (millis() - _ultimoTickRelogio >= 60000)) {
    _ultimoTickRelogio += 60000;
    _minuto++;
    if (_minuto >= 60) {
      _minuto = 0;
      _hora = (_hora + 1) % 24;
    }
    _barraSuja = true;
  }

  desenharBarraStatus();

  if (_paginaAtual >= 0 && _paginaAtual < (int)_paginas.size()) {
    Tela* ativa = _paginas[_paginaAtual];
    for (auto& z : ativa->_zonas) {
      renderizarZona(z);
    }
  }
}