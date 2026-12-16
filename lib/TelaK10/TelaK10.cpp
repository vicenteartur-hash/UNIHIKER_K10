#include "TelaK10.h"
#include <algorithm>

#define XL9535_ADDR       0x20
#define XL9535_INPUT_P0   0x00
#define XL9535_INPUT_P1   0x01
#define XL9535_OUTPUT_P0  0x02
#define XL9535_CONFIG_P0  0x06
#define XL9535_CONFIG_P1  0x07

enum FormatoImgInterno : uint8_t {
  IMG_DESCONHECIDA = 0,
  IMG_PNG          = 1,
  IMG_JPG          = 2,
  IMG_BMP          = 3
};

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

  uint32_t pesoTotal = 0;
  for (size_t idx : indices) {
    pesoTotal += (_zonas[idx].peso > 0) ? _zonas[idx].peso : 10;
  }

  const int16_t margemLateral = 6;
  const int16_t margemVertical = 4;
  const int16_t espacoEntreLinhas = 4;

  int16_t alturaUtil = alturaDisponivel - (margemVertical * 2) - (espacoEntreLinhas * ((int16_t)indices.size() - 1));
  if (alturaUtil < (int16_t)indices.size() * 14) {
    alturaUtil = (int16_t)indices.size() * 14;
  }

  int16_t yCursor = yInicio + margemVertical;

  for (size_t k = 0; k < indices.size(); k++) {
    ZonaTexto& z = _zonas[indices[k]];
    uint32_t peso = (z.peso > 0) ? z.peso : 10;

    int16_t hLinha;
    if (k == indices.size() - 1) {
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
  }
}

// ============================================================================
// Métodos de Imagem (Fundo e Principal / Linha)
// ============================================================================

Tela& Tela::imagemFundo(const uint8_t* dados, size_t tamanho) {
  _fundoImagem.ativa   = (dados != nullptr && tamanho > 0);
  _fundoImagem.dados   = dados;
  _fundoImagem.tamanho = tamanho;
  _fundoImagem.fs      = nullptr;
  _fundoImagem.caminho = "";
  _layoutSujo = true;
  marcarTodasSujas();
  return *this;
}

Tela& Tela::imagemFundo(fs::FS& sistemaArquivos, const char* caminho) {
  _fundoImagem.ativa   = (caminho != nullptr && strlen(caminho) > 0);
  _fundoImagem.dados   = nullptr;
  _fundoImagem.tamanho = 0;
  _fundoImagem.fs      = &sistemaArquivos;
  _fundoImagem.caminho = caminho ? String(caminho) : String("");
  _layoutSujo = true;
  marcarTodasSujas();
  return *this;
}

Tela& Tela::removerImagemFundo() {
  _fundoImagem.ativa   = false;
  _fundoImagem.dados   = nullptr;
  _fundoImagem.tamanho = 0;
  _fundoImagem.fs      = nullptr;
  _fundoImagem.caminho = "";
  _layoutSujo = true;
  marcarTodasSujas();
  return *this;
}

Tela& Tela::imagemPrincipal(const uint8_t* dados, size_t tamanho) {
  limpar();
  return imagem(1, dados, tamanho, 100);
}

Tela& Tela::imagemPrincipal(fs::FS& sistemaArquivos, const char* caminho) {
  limpar();
  return imagem(1, sistemaArquivos, caminho, 100);
}

Tela& Tela::imagem(uint8_t numero, const uint8_t* dados, size_t tamanho, uint8_t pesoAltura) {
  if (numero == 0) numero = 1;

  int idx = encontrarIndiceLinha(numero);
  bool novaLinha = (idx < 0);

  if (novaLinha) {
    ZonaTexto nova;
    nova.ehLinhaAuto = true;
    nova.numeroLinha = numero;
    nova.configurada = true;
    _zonas.push_back(nova);
    idx = (int)_zonas.size() - 1;
  }

  _zonaSelecionada = (uint8_t)idx;
  ZonaTexto& z = _zonas[idx];
  z.tipo           = IMAGEM;
  z.peso           = (pesoAltura > 0) ? pesoAltura : 38;
  z.ehImagem       = true;
  z.ehBitmap565    = false;
  z.dados565       = nullptr;
  z.imagem.ativa   = (dados != nullptr && tamanho > 0);
  z.imagem.dados   = dados;
  z.imagem.tamanho = tamanho;
  z.imagem.fs      = nullptr;
  z.imagem.caminho = "";
  z.fundoProprio   = false;
  z.corFundo       = _corFundoTela;
  z.configurada    = true;
  z.suja           = true;
  _layoutSujo      = true;

  return *this;
}

Tela& Tela::imagem(uint8_t numero, fs::FS& sistemaArquivos, const char* caminho, uint8_t pesoAltura) {
  if (numero == 0) numero = 1;

  int idx = encontrarIndiceLinha(numero);
  bool novaLinha = (idx < 0);

  if (novaLinha) {
    ZonaTexto nova;
    nova.ehLinhaAuto = true;
    nova.numeroLinha = numero;
    nova.configurada = true;
    _zonas.push_back(nova);
    idx = (int)_zonas.size() - 1;
  }

  _zonaSelecionada = (uint8_t)idx;
  ZonaTexto& z = _zonas[idx];
  z.tipo           = IMAGEM;
  z.peso           = (pesoAltura > 0) ? pesoAltura : 38;
  z.ehImagem       = true;
  z.ehBitmap565    = false;
  z.dados565       = nullptr;
  z.imagem.ativa   = (caminho != nullptr && strlen(caminho) > 0);
  z.imagem.dados   = nullptr;
  z.imagem.tamanho = 0;
  z.imagem.fs      = &sistemaArquivos;
  z.imagem.caminho = caminho ? String(caminho) : String("");
  z.fundoProprio   = false;
  z.corFundo       = _corFundoTela;
  z.configurada    = true;
  z.suja           = true;
  _layoutSujo      = true;

  return *this;
}

Tela& Tela::bitmap(uint8_t numero, const uint16_t* dadosRGB565, int16_t largura, int16_t altura, uint8_t pesoAltura) {
  if (numero == 0) numero = 1;

  int idx = encontrarIndiceLinha(numero);
  bool novaLinha = (idx < 0);

  if (novaLinha) {
    ZonaTexto nova;
    nova.ehLinhaAuto = true;
    nova.numeroLinha = numero;
    nova.configurada = true;
    _zonas.push_back(nova);
    idx = (int)_zonas.size() - 1;
  }

  _zonaSelecionada = (uint8_t)idx;
  ZonaTexto& z = _zonas[idx];
  z.tipo         = IMAGEM;
  z.peso         = (pesoAltura > 0) ? pesoAltura : 38;
  z.ehImagem     = true;
  z.ehBitmap565  = true;
  z.dados565     = dadosRGB565;
  z.bmpW         = largura;
  z.bmpH         = altura;
  z.imagem.ativa = false;
  z.fundoProprio = false;
  z.corFundo     = _corFundoTela;
  z.configurada  = true;
  z.suja         = true;
  _layoutSujo    = true;

  return *this;
}

// ============================================================================
// Métodos Declarativos de Texto
// ============================================================================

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

  bool mudouTipo = (z.tipo != tipo || z.ehImagem);
  z.tipo        = tipo;
  z.ehImagem    = false;
  z.ehBitmap565 = false;
  z.peso        = (tipo == LABEL) ? 10 : ((tipo == STATUS) ? 14 : 26);
  z.corTexto    = corTexto;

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
  z.ehImagem = false;
  z.ehBitmap565 = false;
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
    z.fundoProprio = true;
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

  Wire.beginTransmission(XL9535_ADDR);
  Wire.write(XL9535_INPUT_P0);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(XL9535_ADDR, 1) == 1) {
    uint8_t p0 = Wire.read();
    bool atualB = ((p0 & (1 << 2)) == 0);
    if (atualB && !_estadoAntB) _cliqueB = true;
    _estadoAntB = atualB;
  }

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
  _tft.setRotation(0);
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

    if (mudouEstado && _paginaAtual >= 0 && _paginaAtual < (int)_paginas.size()) {
      Tela* t = _paginas[_paginaAtual];
      t->recalcularLayout(areaUtilY(), areaUtilAltura());
      if (!_modoCamera) {
        limparAreaCentral(t);
        t->marcarTodasSujas();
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
    Tela* t = _paginas[_paginaAtual];
    t->recalcularLayout(areaUtilY(), areaUtilAltura());
    if (!_modoCamera) {
      limparAreaCentral(t);
      t->marcarTodasSujas();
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
    limparAreaCentral(t);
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
    _tft.fillRect(0, areaUtilY(), 240, areaUtilAltura(), PRETO);
  } else if (_paginaAtual >= 0 && _paginaAtual < (int)_paginas.size()) {
    Tela* t = _paginas[_paginaAtual];
    t->recalcularLayout(areaUtilY(), areaUtilAltura());
    limparAreaCentral(t);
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

  char relogio[8];
  snprintf(relogio, sizeof(relogio), "%02d:%02d", _hora, _minuto);
  _tft.setFont(&fonts::DejaVu12);
  _tft.setTextSize(1.0f, 1.0f);
  _tft.setTextColor(BRANCO, CINZA_ESC);
  _tft.setTextDatum(lgfx::middle_left);
  _tft.drawString(relogio, 8, ALTURA_BARRA_TOP / 2);

  if (_paginas.size() > 1 && _paginaAtual >= 0) {
    char pag[12];
    snprintf(pag, sizeof(pag), "%d/%d", _paginaAtual + 1, (int)_paginas.size());
    _tft.setTextColor(CIANO, CINZA_ESC);
    _tft.setTextDatum(lgfx::middle_center);
    _tft.drawString(pag, 120, ALTURA_BARRA_TOP / 2);
  }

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

// ============================================================================
// Decodificação de dimensões e renderização de Imagens (PNG, JPG, BMP)
// ============================================================================

bool VisorK10::obterDimensoesImagem(const FonteImagem& img, uint8_t& formatoOut, int32_t& wOut, int32_t& hOut) {
  formatoOut = IMG_DESCONHECIDA;
  wOut = 0;
  hOut = 0;
  if (!img.ativa) return false;

  if (img.dados != nullptr && img.tamanho >= 24) {
    const uint8_t* d = img.dados;
    if (d[0] == 0x89 && d[1] == 0x50 && d[2] == 0x4E && d[3] == 0x47) {
      formatoOut = IMG_PNG;
      wOut = ((int32_t)d[16] << 24) | ((int32_t)d[17] << 16) | ((int32_t)d[18] << 8) | d[19];
      hOut = ((int32_t)d[20] << 24) | ((int32_t)d[21] << 16) | ((int32_t)d[22] << 8) | d[23];
      return true;
    }
    if (d[0] == 0x42 && d[1] == 0x4D && img.tamanho >= 26) {
      formatoOut = IMG_BMP;
      wOut = (int32_t)d[18] | ((int32_t)d[19] << 8) | ((int32_t)d[20] << 16) | ((int32_t)d[21] << 24);
      hOut = (int32_t)d[22] | ((int32_t)d[23] << 8) | ((int32_t)d[24] << 16) | ((int32_t)d[25] << 24);
      if (hOut < 0) hOut = -hOut;
      return true;
    }
    if (d[0] == 0xFF && d[1] == 0xD8) {
      formatoOut = IMG_JPG;
      size_t pos = 2;
      while (pos + 8 < img.tamanho) {
        if (d[pos] != 0xFF) { pos++; continue; }
        uint8_t marcador = d[pos + 1];
        if (marcador == 0xC0 || marcador == 0xC1 || marcador == 0xC2) {
          hOut = ((int32_t)d[pos + 5] << 8) | d[pos + 6];
          wOut = ((int32_t)d[pos + 7] << 8) | d[pos + 8];
          return true;
        }
        if (marcador == 0xD8 || marcador == 0xD9 || (marcador >= 0xD0 && marcador <= 0xD7)) {
          pos += 2;
        } else {
          uint16_t lenBloco = ((uint16_t)d[pos + 2] << 8) | d[pos + 3];
          if (lenBloco < 2) break;
          pos += 2 + lenBloco;
        }
      }
      return true;
    }
  }
  else if (img.fs != nullptr && img.caminho.length() > 0) {
    fs::File f = img.fs->open(img.caminho.c_str(), "r");
    if (!f) return false;

    uint8_t cab[26] = {0};
    size_t lidos = f.read(cab, sizeof(cab));
    if (lidos >= 24 && cab[0] == 0x89 && cab[1] == 0x50 && cab[2] == 0x4E && cab[3] == 0x47) {
      formatoOut = IMG_PNG;
      wOut = ((int32_t)cab[16] << 24) | ((int32_t)cab[17] << 16) | ((int32_t)cab[18] << 8) | cab[19];
      hOut = ((int32_t)cab[20] << 24) | ((int32_t)cab[21] << 16) | ((int32_t)cab[22] << 8) | cab[23];
    }
    else if (lidos >= 26 && cab[0] == 0x42 && cab[1] == 0x4D) {
      formatoOut = IMG_BMP;
      wOut = (int32_t)cab[18] | ((int32_t)cab[19] << 8) | ((int32_t)cab[20] << 16) | ((int32_t)cab[21] << 24);
      hOut = (int32_t)cab[22] | ((int32_t)cab[23] << 8) | ((int32_t)cab[24] << 16) | ((int32_t)cab[25] << 24);
      if (hOut < 0) hOut = -hOut;
    }
    else if (lidos >= 4 && cab[0] == 0xFF && cab[1] == 0xD8) {
      formatoOut = IMG_JPG;
      f.seek(2);
      while (f.available() >= 9) {
        int b = f.read();
        if (b != 0xFF) continue;
        int marcador = f.read();
        if (marcador == 0xC0 || marcador == 0xC1 || marcador == 0xC2) {
          uint8_t sof[7] = {0};
          if (f.read(sof, 7) == 7) {
            hOut = ((int32_t)sof[3] << 8) | sof[4];
            wOut = ((int32_t)sof[5] << 8) | sof[6];
          }
          break;
        }
        if (marcador == 0xD8 || marcador == 0xD9 || (marcador >= 0xD0 && marcador <= 0xD7)) {
          continue;
        }
        int hi = f.read();
        int lo = f.read();
        if (hi < 0 || lo < 0) break;
        uint16_t lenBloco = ((uint16_t)hi << 8) | (uint16_t)lo;
        if (lenBloco < 2) break;
        f.seek(f.position() + lenBloco - 2);
      }
    }
    else {
      String lower = img.caminho;
      lower.toLowerCase();
      if (lower.endsWith(".png")) formatoOut = IMG_PNG;
      else if (lower.endsWith(".bmp")) formatoOut = IMG_BMP;
      else if (lower.endsWith(".jpg") || lower.endsWith(".jpeg")) formatoOut = IMG_JPG;
    }

    f.close();
    return (formatoOut != IMG_DESCONHECIDA);
  }

  return false;
}

bool VisorK10::desenharImagem(const FonteImagem& img, int16_t x, int16_t y, int16_t w, int16_t h, bool preencherTudo) {
  uint8_t formato = IMG_DESCONHECIDA;
  int32_t imgW = 0, imgH = 0;
  if (!obterDimensoesImagem(img, formato, imgW, imgH)) {
    return false;
  }

  float escala = 1.0f;
  int32_t drawX = x;
  int32_t drawY = y;

  if (imgW > 0 && imgH > 0) {
    float sx = (float)w / (float)imgW;
    float sy = (float)h / (float)imgH;
    escala = preencherTudo ? ((sx > sy) ? sx : sy) : ((sx < sy) ? sx : sy);
    if (escala <= 0.05f) escala = 0.05f;

    int32_t finalW = (int32_t)(imgW * escala);
    int32_t finalH = (int32_t)(imgH * escala);
    drawX = x + (w - finalW) / 2;
    drawY = y + (h - finalH) / 2;
  }

  bool ok = false;
  if (img.dados != nullptr) {
    if (formato == IMG_PNG)      ok = _tft.drawPng(img.dados, img.tamanho, drawX, drawY, 0, 0, 0, 0, escala, escala, lgfx::top_left);
    else if (formato == IMG_JPG) ok = _tft.drawJpg(img.dados, img.tamanho, drawX, drawY, 0, 0, 0, 0, escala, escala, lgfx::top_left);
    else if (formato == IMG_BMP) ok = _tft.drawBmp(img.dados, img.tamanho, drawX, drawY, 0, 0, 0, 0, escala, escala, lgfx::top_left);
  }
  else if (img.fs != nullptr) {
    if (formato == IMG_PNG)      ok = _tft.drawPngFile(*img.fs, img.caminho.c_str(), drawX, drawY, 0, 0, 0, 0, escala, escala, lgfx::top_left);
    else if (formato == IMG_JPG) ok = _tft.drawJpgFile(*img.fs, img.caminho.c_str(), drawX, drawY, 0, 0, 0, 0, escala, escala, lgfx::top_left);
    else if (formato == IMG_BMP) ok = _tft.drawBmpFile(*img.fs, img.caminho.c_str(), drawX, drawY, 0, 0, 0, 0, escala, escala, lgfx::top_left);
  }

  return ok;
}

void VisorK10::limparAreaCentral(Tela* t) {
  int16_t yIni = areaUtilY();
  int16_t alt  = areaUtilAltura();

  _tft.setClipRect(0, yIni, 240, alt);
  _tft.fillRect(0, yIni, 240, alt, t->_corFundoTela);
  if (t->_fundoImagem.ativa) {
    desenharImagem(t->_fundoImagem, 0, yIni, 240, alt, true);
  }
  _tft.clearClipRect();
}

// ============================================================================
// Fontes e Renderização de Zonas
// ============================================================================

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

void VisorK10::renderizarZona(Tela* t, ZonaTexto& z) {
  if (!z.configurada) return;

  if (z.piscando && (millis() - z.ultimoPisca >= z.intervaloPisca)) {
    z.ultimoPisca = millis();
    z.visivel = !z.visivel;
    z.suja = true;
  }

  if (!z.suja) return;
  z.suja = false;

  _tft.setClipRect(z.x, z.y, z.w, z.h);

  bool sobreImagemFundo = (t->_fundoImagem.ativa && !z.fundoProprio);
  if (sobreImagemFundo) {
    _tft.fillRect(z.x, z.y, z.w, z.h, t->_corFundoTela);
    desenharImagem(t->_fundoImagem, 0, areaUtilY(), 240, areaUtilAltura(), true);
  } else {
    _tft.fillRect(z.x, z.y, z.w, z.h, z.corFundo);
  }

  if (z.ehImagem) {
    if (z.visivel) {
      bool ok = false;
      if (z.ehBitmap565 && z.dados565 != nullptr && z.bmpW > 0 && z.bmpH > 0) {
        int16_t bx = z.x + (z.w - z.bmpW) / 2;
        int16_t by = z.y + (z.h - z.bmpH) / 2;
        bool swapAnt = _tft.getSwapBytes();
        _tft.setSwapBytes(true);
        _tft.pushImage(bx, by, z.bmpW, z.bmpH, z.dados565);
        _tft.setSwapBytes(swapAnt);
        ok = true;
      } else if (z.imagem.ativa) {
        ok = desenharImagem(z.imagem, z.x + 2, z.y + 2, z.w - 4, z.h - 4, false);
      }

      if (!ok) {
        _tft.drawRect(z.x + 2, z.y + 2, z.w - 4, z.h - 4, VERMELHO);
        _tft.setFont(&fonts::DejaVu12);
        _tft.setTextSize(1.0f, 1.0f);
        _tft.setTextColor(AMARELO, z.corFundo);
        _tft.setTextDatum(lgfx::middle_center);
        _tft.drawString("Falha ao abrir imagem", z.x + z.w / 2, z.y + z.h / 2);
      }
    }
    _tft.clearClipRect();
    return;
  }

  if (z.textoAtual.length() == 0 || !z.visivel) {
    _tft.clearClipRect();
    return;
  }

  if (sobreImagemFundo) {
    _tft.setTextColor(z.corTexto);
  } else {
    _tft.setTextColor(z.corTexto, z.corFundo);
  }

  int16_t margem = 4;
  int16_t larguraUtil = z.w - (margem * 2);
  int16_t alturaUtil  = z.h - 4;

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
      limparAreaCentral(ativa);
    }
    for (auto& z : ativa->_zonas) {
      renderizarZona(ativa, z);
    }
  }
}