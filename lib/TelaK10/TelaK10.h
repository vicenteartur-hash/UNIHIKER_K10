#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <LovyanGFX.hpp>
#include <vector>

// Paleta padrão RGB888 (compatível diretamente com LovyanGFX)
enum CorK10 : uint32_t {
  PRETO      = 0x000000,
  BRANCO     = 0xFFFFFF,
  CINZA_ESC  = 0x1E2229,
  CINZA      = 0x7F8C8D,
  CIANO      = 0x00FFFF,
  AZUL       = 0x2980B9,
  VERDE      = 0x2ECC71,
  AMARELO    = 0xF1C40F,
  LARANJA    = 0xE67E22,
  VERMELHO   = 0xE74C3C
};

enum AlinhamentoH { ESQUERDA, CENTRO, DIREITA };
enum AlinhamentoV { TOPO, MEIO, BASE };
enum ModoAjuste   { CORTAR, FIT, QUEBRAR };
enum TamanhoFonte { FONTE_P = 1, FONTE_M = 2, FONTE_G = 3 };

// Configuração interna de hardware do LCD ILI9341 da UNIHIKER K10
class LGFX_K10 : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 _panel;
  lgfx::Bus_SPI       _bus;

public:
  LGFX_K10() {
    {
      auto cfg = _bus.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = 40000000;
      cfg.freq_read   = 20000000;
      cfg.spi_3wire   = true;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = 12;
      cfg.pin_mosi    = 21;
      cfg.pin_miso    = -1;
      cfg.pin_dc      = 13;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs       = 14;
      cfg.pin_rst      = -1;
      cfg.pin_busy     = -1;
      cfg.panel_width  = 240;
      cfg.panel_height = 320;
      cfg.offset_x     = 0;
      cfg.offset_y     = 0;
      cfg.invert       = false;
      cfg.rgb_order    = false;
      _panel.config(cfg);
    }
    setPanel(&_panel);
  }
};

struct ZonaTexto {
  int16_t x = 0, y = 0, w = 240, h = 30;
  uint32_t corTexto = BRANCO;
  uint32_t corFundo = PRETO;
  AlinhamentoH alinhH = ESQUERDA;
  AlinhamentoV alinhV = MEIO;
  ModoAjuste ajuste = CORTAR;
  TamanhoFonte fonte = FONTE_M;

  String textoAtual = "";
  bool configurada = false;
  bool suja = true;

  // Controle de alerta piscante
  bool piscando = false;
  bool visivel = true;
  uint16_t intervaloPisca = 500;
  uint32_t ultimoPisca = 0;
};

class VisorK10; // Declaração antecipada

class Tela {
  friend class VisorK10;

private:
  uint32_t _corFundoTela;
  std::vector<ZonaTexto> _zonas;
  uint8_t _zonaSelecionada = 0;

  void garantirZona(uint8_t id);

public:
  Tela(uint32_t corFundo = PRETO);

  // Define posição e dimensões de uma zona (silenciosa se nunca receber texto)
  Tela& configurarZona(uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h);

  // Sintaxe encadeada para edição rápida
  Tela& em(uint8_t id);
  Tela& cor(uint32_t corTexto, uint32_t corFundo);
  Tela& cor(uint32_t corTexto);
  Tela& alinhar(AlinhamentoH h, AlinhamentoV v = MEIO);
  Tela& ajuste(ModoAjuste modo);
  Tela& fonte(TamanhoFonte tam);
  Tela& piscar(bool ativo, uint16_t intervaloMs = 500);

  // Escrita com detecção de mudança (evita redesenho e cintilação)
  Tela& escrever(const char* texto);
  Tela& escrever(const String& texto);
  Tela& escrever(int valor);
  Tela& escrever(float valor, uint8_t casasDecimais = 1);
  Tela& limparZona();

  void marcarTodasSujas();
};

class VisorK10 {
private:
  LGFX_K10 _tft;
  std::vector<Tela*> _paginas;
  int _paginaAtual = -1;

  // Estado da barra superior (24px de altura)
  bool _barraAtiva = true;
  uint8_t _hora = 12, _minuto = 0;
  uint32_t _ultimoTickRelogio = 0;
  bool _wifiConectado = false;
  bool _btConectado = false;
  bool _barraSuja = true;

  // Estado e debounce dos botões A e B (via XL9535)
  bool _estadoAntA = false, _estadoAntB = false;
  bool _cliqueA = false, _cliqueB = false;
  uint32_t _ultimoDebounce = 0;

  void iniciarExpansorI2C();
  void lerBotoesI2C();
  void desenharBarraStatus();
  void renderizarZona(ZonaTexto& z);
  const lgfx::IFont* obterFonteLGFX(TamanhoFonte tam);

public:
  VisorK10();

  void iniciar(bool mostrarBarraStatus = true);
  void brilhoTela(bool ligado);

  // Gerenciamento de páginas (Telas)
  int adicionarTela(Tela& tela);
  void mostrarTela(uint8_t indice);
  void proximaTela();
  void telaAnterior();
  int indiceTelaAtual() const { return _paginaAtual; }

  // Barra de status
  void definirHora(uint8_t hora, uint8_t minuto);
  void definirStatusConexao(bool wifi, bool bluetooth);

  // Leitura dos botões físicos A e B
  bool clicouA();          // Retorna true uma única vez por aperto
  bool clicouB();          // Retorna true uma única vez por aperto
  bool pressionadoA() const { return _estadoAntA; }
  bool pressionadoB() const { return _estadoAntB; }

  // Atualização contínua (chamar no loop)
  void atualizar();
};