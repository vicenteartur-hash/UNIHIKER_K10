#include "TelaK10.h"
#include <algorithm>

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

int Tela::encontrarIndiceLinha(uint8_t numero) const {
  for (size_t i = 0; i < _zonas.size(); i++) {
    if (_zonas[i].ehLinhaAuto && _zonas[i].numeroLinha == numero) {
      return (int)i;
    }
  }
  return -1;
}

void Tela::recalcularLayout(int16_t yInicio, int16_t alturaDisponivel) {
  _layoutSujo = false;

  // Coleta índices das linhas declarativas ativas e ordena pelo número (1, 2, 3...)
  std::vector<size_t> indices;
  for (size_t i = 0; i < _zonas.size(); i++) {
    if (_zonas[i].ehLinhaAuto && _zonas[i].configurada) {
      indices.push_back(i);
    }
  }

  if (indices.empty()) return;

  std::sort(indices.begin(), indices.end(), [this](size_t a, size_t b) {
    return _zonas[a].numeroLinha < _zonas[b].numeroLinha;
  });

  // Calcula pesos proporcionais conforme o papel semântico de cada linha
  uint32_t pesoTotal = 0;
  for (size_t idx : indices) {
    switch (_zonas[idx].tipo) {
      case LABEL:  pesoTotal += 10; break;
      case STATUS: pesoTotal += 14; break;
      case VALOR:
      default:     pesoTotal += 26; break;
    }
  }

  const int16_t margemLateral = 6;
  const int16_t margemVertical = 4;
  const int16_t espacoEntreLinhas = 4;

  int16_t alturaUtil = alturaDisponivel - (margemVertical * 2) - (espacoEntreLinhas * ((int16_t)indices.size() - 1));
  if (alturaUtil < (int16_t)indices.size() * 14) {
    alturaUtil = (int16_t)indices.size() * 14;
  }

  int16_t yCursor = yInicio + margemVertical;
  uint32_t pesoAcumulado = 0;

  for (size_t k = 0; k < indices.size(); k++) {
    ZonaTexto& z = _zonas[indices[k]];
    uint32_t peso = (z.tipo == LABEL) ? 10 : ((z.tipo == STATUS) ? 14 : 26);

    int16_t hLinha;
    if (k == indices.size() - 1) {
      // Última linha absorve eventuais pixels de arredondamento para fechar exato
      hLinha = (yInicio + alturaDisponivel - margemVertical) - yCursor;
    } else {
      hLinha = (int16_t)((alturaUtil * peso) / pesoTotal);
    }
    if (hLinha < 14) hLinha = 14;

    z.x = margemLateral;
    z.y = yCursor;
    z.w = 240 - (margemLateral * 2);
    z.h = hLinha;
    if (!z.fundoProprio) {
      z.corFundo = _corFundoTela;
    }
    z.suja = true;

    yCursor += hLinha + espacoEntreLinhas;
    pesoAcumulado += peso;
  }
}

Tela& Tela::linha(uint8_t numero, TipoLinha tipo, const String& texto, uint32_t corTexto, uint32_t corFundo) {
  if (numero == 0) numero = 1;

  int idx = encontrarIndiceLinha(numero);
  bool novaLinha = (idx < 0);

  if (novaLinha) {
    ZonaTexto nova;
    nova.ehLinhaAuto  = true;
    nova.numeroLinha  = numero;
    nova.configurada  = true;
    nova.alinhH       = CENTRO;
    nova.alinhV       = MEIO;
    nova.ajuste       = FIT;
    nova.fonte        = FONTE_AUTO;
    _zonas.push_back(nova);
    idx = (int)_zonas.size() - 1;
  }

  _zonaSelecionada = (uint8_t)idx;
  ZonaTexto& z = _zonas[idx];

  bool mudouTipo = (z.tipo != tipo);
  z.tipo = tipo;
  z.corTexto = corTexto;

  if (corFundo == COR_TRANSPARENTE) {
    z.fundoProprio = false;
    z.corFundo = _corFundoTela;
  } else {
    z.fundoProprio = true;
    z.corFundo = corFundo;
  }

  z.textoAtual = texto;
  z.configurada = true;
  z.suja = true;

  if (novaLinha || mudouTipo) {
    _layoutSujo = true;
  }

  return *this;
}

Tela& Tela::linha(uint8_t numero, TipoLinha tipo, const char* texto, uint32_t corTexto, uint32_t corFundo) {
  return linha(numero, tipo, texto ? String(texto) : String(""), corTexto, corFundo);
}

Tela& Tela::escrever(uint8_t numero, const String& texto) {
  int idx = encontrarIndiceLinha(numero);
  if (idx < 0) {
    return linha(numero, VALOR, texto);
  }
  ZonaTexto& z = _zonas[idx];
  if (z.textoAtual != texto) {
    z.textoAtual = texto;
    z.suja = true;
  }
  return *this;
}

Tela& Tela::escrever(uint8_t numero, const char* texto) {
  return escrever(numero, texto ? String(texto) : String(""));
}

Tela& Tela::escrever(uint8_t numero, int valor) {
  return escrever(numero, String(valor));
}

Tela& Tela::escrever(uint8_t numero, float valor, uint8_t casasDecimais) {
  return escrever(numero, String(valor, (unsigned int)casasDecimais));
}

Tela& Tela::atualizar(uint8_t numero, const String& texto, uint32_t corTexto, uint32_t corFundo) {
  int idx = encontrarIndiceLinha(numero);
  if (idx < 0) {
    return linha(numero, VALOR, texto, corTexto, corFundo);
  }
  ZonaTexto& z = _zonas[idx];
  uint32_t novoFundo = (corFundo == COR_TRANSPARENTE) ? z.corFundo : corFundo;

  if (z.textoAtual != texto || z.corTexto != corTexto || z.corFundo != novoFundo) {
    z.textoAtual = texto;
    z.corTexto = corTexto;
    if (corFundo != COR_TRANSPARENTE) {
      z.fundoProprio = true;
      z.corFundo = corFundo;
    }
    z.suja = true;
  }
  return *this;
}

Tela& Tela::alinharLinha(uint8_t numero, AlinhamentoH h, AlinhamentoV v) {
  int idx = encontrarIndiceLinha(numero);
  if (idx >= 0) {
    ZonaTexto& z = _zonas[idx];
    if (z.alinhH != h || z.alinhV != v) {
      z.alinhH = h;
      z.alinhV = v;
      z.suja = true;
    }
  }
  return *this;
}

Tela& Tela::fonteLinha(uint8_t numero, TamanhoFonte tam) {
  int idx = encontrarIndiceLinha(numero);
  if (idx >= 0) {
    ZonaTexto& z = _zonas[idx];
    if (z.fonte != tam) {
      z.fonte = tam;
      z.suja = true;
    }
  }
  return *this;
}

Tela& Tela::piscarLinha(uint8_t numero, bool ativo, uint16_t intervaloMs) {
  int idx = encontrarIndiceLinha(numero);
  if (idx >= 0) {
    ZonaTexto& z = _zonas[idx];
    if (z.piscando != ativo || z.intervaloPisca != intervaloMs) {
      z.piscando = ativo;
      z.intervaloPisca = intervaloMs;
      if (!ativo) z.visivel = true;
      z.suja = true;
    }
  }
  return *this;
}

Tela& Tela::removerLinha(uint8_t numero) {
  int idx = encontrarIndiceLinha(numero);
  if (idx >= 0) {
    _zonas.erase(_zonas.begin() + idx);
    _layoutSujo = true;
  }
  return *this;
}

Tela& Tela::limpar() {
  _zonas.clear();
  _zonaSelecionada = 0;
  _layoutSujo = true;
  return *this;
}

// ============================================================================
// Métodos manuais (compatibilidade com zonas por coordenadas)
// ============================================================================

Tela& Tela::configurarZona(uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h) {
  garantirZona(id);
  _zonaSelecionada = id;
  ZonaTexto& z = _zonas[id];
  z.ehLinhaAuto = false;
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

  // Lê configuração atual da Porta 0 e altera APENAS o bit 0 (eLCD_BLK) para saída (0)
  uint8_t cfg0 = 0xFE;
  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_CONFIG_P0);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(XL9535_ADDR, 1) == 1) {
    cfg0 = Wire.read() & ~0x01;
  }
  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_CONFIG_P0);
  Wire.write(cfg0);
  Wire.endTransmission();

  brilhoTela(true);
}

void VisorK10::brilhoTela(bool ligado) {
  // Preserva os demais pinos da Porta 0 e altera apenas o bit 0 (backlight)
  uint8_t out0 = ligado ? 0x01 : 0x00;
  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_OUTPUT_P0);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(XL9535_ADDR, 1) == 1) {
    out0 = Wire.read();
    if (ligado) out0 |= 0x01;
    else        out0 &= ~0x01;
  }

  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_OUTPUT_P0);
  Wire.write(out0);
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

void VisorK10::iniciar(bool mostrarBarra) {
  _barraAtiva = mostrarBarra;
  iniciarExpansorI2C();

  _tft.init();
  _tft.setRotation(0); // Orientação vertical validada (240x320)
  _tft.fillScreen(PRETO);
  _ultimoTickRelogio = millis();
  _barraSuja = true;
  _rodapeSujo = true;
}

void VisorK10::mostrarBarraStatus(bool visivel) {
  if (_barraAtiva == visivel) return;
  _barraAtiva = visivel;
  _barraSuja = true;
  if (_paginaAtual >= 0 && _paginaAtual < (int)_paginas.size()) {
    _paginas[_paginaAtual]->_layoutSujo = true;
    mostrarTela((uint8_t)_paginaAtual);
  }
}

void VisorK10::rodape(const String& texto, uint32_t corTexto, uint32_t corFundo) {
  bool mudouEstado = (!_rodapeAtivo);
  if (mudouEstado || _rodapeTexto != texto || _rodapeCorTexto != corTexto || _rodapeCorFundo != corFundo) {
    _rodapeAtivo = true;
    _rodapeTexto = texto;
    _rodapeCorTexto = corTexto;
    _rodapeCorFundo = corFundo;
    _rodapeSujo = true;

    // Se o rodapé acabou de aparecer, ajusta a altura da janela central
    if (mudouEstado && _paginaAtual >= 0 && _paginaAtual < (int)_paginas.size()) {
      _paginas[_paginaAtual]->recalcularLayout(areaUtilY(), areaUtilAltura());
      if (!_modoCamera) {
        _tft.fillRect(0, areaUtilY(), 240, areaUtilAltura(), _paginas[_paginaAtual]->_corFundoTela);
        _paginas[_paginaAtual]->marcarTodasSujas();
      }
    }
  }
}

void VisorK10::rodape(const char* texto, uint32_t corTexto, uint32_t corFundo) {
  rodape(texto ? String(texto) : String(""), corTexto, corFundo);
}

void VisorK10::ocultarRodape() {
  if (!_rodapeAtivo) return;
  _rodapeAtivo = false;
  _rodapeSujo = false;
  if (_paginaAtual >= 0 && _paginaAtual < (int)_paginas.size()) {
    _paginas[_paginaAtual]->recalcularLayout(areaUtilY(), areaUtilAltura());
    if (!_modoCamera) {
      _tft.fillRect(0, areaUtilY(), 240, areaUtilAltura(), _paginas[_paginaAtual]->_corFundoTela);
      _paginas[_paginaAtual]->marcarTodasSujas();
    }
  }
}

int VisorK10::adicionarTela(Tela& tela) {
  for (size_t i = 0; i < _paginas.size(); i++) {
    if (_paginas[i] == &tela) return (int)i;
  }
  _paginas.push_back(&tela);
  if (_paginaAtual == -1) {
    mostrarTela((uint8_t)0);
  } else {
    _barraSuja = true;
  }
  return (int)_paginas.size() - 1;
}

void VisorK10::mostrarTela(uint8_t indice) {
  if (indice >= _paginas.size()) return;
  _paginaAtual = indice;

  Tela* t = _paginas[_paginaAtual];
  t->recalcularLayout(areaUtilY(), areaUtilAltura());

  if (!_modoCamera) {
    _tft.fillRect(0, areaUtilY(), 240, areaUtilAltura(), t->_corFundoTela);
    t->marcarTodasSujas();
  }
  _barraSuja = true;
}

void VisorK10::mostrarTela(Tela& tela) {
  int idx = adicionarTela(tela);
  mostrarTela((uint8_t)idx);
}

void VisorK10::alternarTela(Tela& telaA, Tela& telaB) {
  if (_paginaAtual >= 0 && _paginaAtual < (int)_paginas.size() && _paginas[_paginaAtual] == &telaA) {
    mostrarTela(telaB);
  } else {
    mostrarTela(telaA);
  }
}

void VisorK10::proximaTela() {
  if (_paginas.empty()) return;
  mostrarTela((uint8_t)((_paginaAtual + 1) % _paginas.size()));
}

void VisorK10::telaAnterior() {
  if (_paginas.empty()) return;
  int anterior = (_paginaAtual - 1 < 0) ? ((int)_paginas.size() - 1) : (_paginaAtual - 1);
  mostrarTela((uint8_t)anterior);
}

void VisorK10::modoCamera(bool ativa) {
  if (_modoCamera == ativa) return;
  _modoCamera = ativa;

  if (_modoCamera) {
    // Limpa apenas a janela central; barra superior e rodapé permanecem intocados
    _tft.fillRect(0, areaUtilY(), 240, areaUtilAltura(), PRETO);
  } else if (_paginaAtual >= 0 && _paginaAtual < (int)_paginas.size()) {
    Tela* t = _paginas[_paginaAtual];
    t->recalcularLayout(areaUtilY(), areaUtilAltura());
    _tft.fillRect(0, areaUtilY(), 240, areaUtilAltura(), t->_corFundoTela);
    t->marcarTodasSujas();
  }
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

  _tft.fillRect(0, 0, 240, ALTURA_BARRA_TOP, CINZA_ESC);
  _tft.drawFastHLine(0, ALTURA_BARRA_TOP - 1, 240, 0x343A46);

  // Relógio HH:MM à esquerda
  char relogio[8];
  snprintf(relogio, sizeof(relogio), "%02d:%02d", _hora, _minuto);
  _tft.setFont(&fonts::DejaVu12);
  _tft.setTextSize(1.0f, 1.0f);
  _tft.setTextColor(BRANCO, CINZA_ESC);
  _tft.setTextDatum(lgfx::middle_left);
  _tft.drawString(relogio, 8, ALTURA_BARRA_TOP / 2);

  // Indicador de página no centro (exibe se houver 2 ou mais telas)
  if (_paginas.size() > 1 && _paginaAtual >= 0) {
    char pag[12];
    snprintf(pag, sizeof(pag), "%d/%d", _paginaAtual + 1, (int)_paginas.size());
    _tft.setTextColor(CIANO, CINZA_ESC);
    _tft.setTextDatum(lgfx::middle_center);
    _tft.drawString(pag, 120, ALTURA_BARRA_TOP / 2);
  }

  // Indicadores Wi-Fi e Bluetooth à direita
  _tft.setTextDatum(lgfx::middle_right);
  _tft.setTextColor(_wifiConectado ? VERDE : CINZA, CINZA_ESC);
  _tft.drawString("WiFi", 206, ALTURA_BARRA_TOP / 2);

  _tft.setTextColor(_btConectado ? CIANO : CINZA, CINZA_ESC);
  _tft.drawString("BT", 232, ALTURA_BARRA_TOP / 2);
}

void VisorK10::desenharRodape() {
  if (!_rodapeAtivo || !_rodapeSujo) return;
  _rodapeSujo = false;

  int16_t yTop = 320 - ALTURA_RODAPE;
  _tft.fillRect(0, yTop, 240, ALTURA_RODAPE, _rodapeCorFundo);
  _tft.drawFastHLine(0, yTop, 240, 0x343A46);

  if (_rodapeTexto.length() == 0) return;

  _tft.setFont(&fonts::DejaVu12);
  float escala = 1.0f;
  int16_t larguraUtil = 228;
  int32_t wTexto = _tft.textWidth(_rodapeTexto);
  if (wTexto > larguraUtil) {
    escala = (float)larguraUtil / (float)wTexto;
    if (escala < 0.65f) escala = 0.65f;
  }

  _tft.setTextSize(escala, escala);
  _tft.setTextColor(_rodapeCorTexto, _rodapeCorFundo);
  _tft.setTextDatum(lgfx::middle_center);
  _tft.drawString(_rodapeTexto, 120, yTop + (ALTURA_RODAPE / 2) + 1);
}

const lgfx::IFont* VisorK10::obterFonteLGFX(TamanhoFonte tam) {
  switch (tam) {
    case FONTE_P:  return &fonts::DejaVu12;
    case FONTE_G:  return &fonts::DejaVu24;
    case FONTE_GG: return &fonts::DejaVu40;
    case FONTE_M:
    default:       return &fonts::DejaVu18;
  }
}

const lgfx::IFont* VisorK10::escolherMelhorFonte(const std::vector<String>& linhas, int16_t larguraUtil, int16_t alturaUtil, float& escalaOut) {
  static const lgfx::IFont* candidatas[] = {
    &fonts::DejaVu40,
    &fonts::DejaVu24,
    &fonts::DejaVu18,
    &fonts::DejaVu12,
    &fonts::DejaVu9
  };

  escalaOut = 1.0f;
  int16_t nLinhas = (int16_t)linhas.size();
  if (nLinhas <= 0) return &fonts::DejaVu18;

  for (const lgfx::IFont* f : candidatas) {
    _tft.setFont(f);
    _tft.setTextSize(1.0f, 1.0f);

    int16_t altTotal = _tft.fontHeight() * nLinhas;
    if (altTotal > alturaUtil) continue;

    int32_t maiorLargura = 0;
    for (const auto& l : linhas) {
      int32_t w = _tft.textWidth(l);
      if (w > maiorLargura) maiorLargura = w;
    }

    if (maiorLargura <= larguraUtil) {
      return f;
    }
  }

  // Fallback: usa a menor fonte (DejaVu9) e ajusta escala para não cortar textos longos
  _tft.setFont(&fonts::DejaVu9);
  _tft.setTextSize(1.0f, 1.0f);
  int32_t maiorLargura = 0;
  for (const auto& l : linhas) {
    int32_t w = _tft.textWidth(l);
    if (w > maiorLargura) maiorLargura = w;
  }
  if (maiorLargura > larguraUtil && larguraUtil > 10) {
    escalaOut = (float)larguraUtil / (float)maiorLargura;
    if (escalaOut < 0.50f) escalaOut = 0.50f;
  }
  return &fonts::DejaVu9;
}

void VisorK10::renderizarZona(ZonaTexto& z) {
  if (!z.configurada) return;

  if (z.piscando && (millis() - z.ultimoPisca >= z.intervaloPisca)) {
    z.ultimoPisca = millis();
    z.visivel = !z.visivel;
    z.suja = true;
  }

  if (!z.suja) return;
  z.suja = false;

  _tft.setClipRect(z.x, z.y, z.w, z.h);
  _tft.fillRect(z.x, z.y, z.w, z.h, z.corFundo);

  if (z.textoAtual.length() == 0 || !z.visivel) {
    _tft.clearClipRect();
    return;
  }

  _tft.setTextColor(z.corTexto, z.corFundo);

  int16_t margem = 4;
  int16_t larguraUtil = z.w - (margem * 2);
  int16_t alturaUtil  = z.h - 4;

  // Separa linhas por '\n' ou quebra automática no modo QUEBRAR
  std::vector<String> linhas;
  String resto = z.textoAtual;

  if (z.fonte != FONTE_AUTO) {
    _tft.setFont(obterFonteLGFX(z.fonte));
  }

  while (resto.length() > 0) {
    int quebraManual = resto.indexOf('\n');
    String bloco = (quebraManual >= 0) ? resto.substring(0, quebraManual) : resto;
    resto = (quebraManual >= 0) ? resto.substring(quebraManual + 1) : "";

    if (z.ajuste == QUEBRAR && z.fonte != FONTE_AUTO && larguraUtil > 10) {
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

  float escala = 1.0f;
  if (z.fonte == FONTE_AUTO) {
    const lgfx::IFont* melhor = escolherMelhorFonte(linhas, larguraUtil, alturaUtil, escala);
    _tft.setFont(melhor);
  } else {
    _tft.setFont(obterFonteLGFX(z.fonte));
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
  }

  _tft.setTextSize(escala, escala);
  int16_t altLinha = _tft.fontHeight();
  int16_t altTotal = altLinha * (int16_t)linhas.size();

  int16_t yCursor = z.y + 2;
  if (z.alinhV == MEIO) {
    yCursor = z.y + (z.h - altTotal) / 2;
  } else if (z.alinhV == BASE) {
    yCursor = z.y + z.h - altTotal - 2;
  }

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
  desenharRodape();

  if (!_modoCamera && _paginaAtual >= 0 && _paginaAtual < (int)_paginas.size()) {
    Tela* ativa = _paginas[_paginaAtual];
    if (ativa->_layoutSujo) {
      ativa->recalcularLayout(areaUtilY(), areaUtilAltura());
      _tft.fillRect(0, areaUtilY(), 240, areaUtilAltura(), ativa->_corFundoTela);
    }
    for (auto& z : ativa->_zonas) {
      renderizarZona(z);
    }
  }
}