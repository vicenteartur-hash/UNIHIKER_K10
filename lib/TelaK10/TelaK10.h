#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <FS.h>
#include <LovyanGFX.hpp>
#include <vector>

/**
 * @brief Paleta de cores padrão em RGB888 para o visor da UNIHIKER K10.
 */
enum CorK10 : uint32_t {
  PRETO            = 0x000000,
  BRANCO           = 0xFFFFFF,
  CINZA_ESC        = 0x1E2229,
  CINZA            = 0x7F8C8D,
  CIANO            = 0x00FFFF,
  AZUL_CLARO       = 0x5DADE2,
  AZUL             = 0x2980B9,
  AZUL_ESC         = 0x154360,
  VERDE            = 0x2ECC71,
  VERDE_ESC        = 0x145A32,
  AMARELO          = 0xF1C40F,
  LARANJA          = 0xE67E22,
  VERMELHO         = 0xE74C3C,
  ROXO             = 0x9B59B6,
  COR_TRANSPARENTE = 0xFF000000 ///< Usa fundo transparente (sobre imagem) ou cor da tela
};

/**
 * @brief Papel visual de cada linha declarativa no centro da tela.
 */
enum TipoLinha {
  LABEL,   ///< Título ou legenda compacta (peso visual menor)
  STATUS,  ///< Faixa de estado intermediária (ideal para avisos e conexões)
  VALOR,   ///< Dado principal em destaque (recebe grande altura e maior fonte)
  IMAGEM   ///< Imagem PNG, JPG, BMP ou Bitmap RGB565 ajustada na linha
};

enum AlinhamentoH { ESQUERDA, CENTRO, DIREITA };
enum AlinhamentoV { TOPO, MEIO, BASE };
enum ModoAjuste   { CORTAR, FIT, QUEBRAR };

/**
 * @brief Tamanho da fonte do texto. Use FONTE_AUTO para escolher a maior que cabe.
 */
enum TamanhoFonte {
  FONTE_AUTO = 0, ///< Calcula automaticamente a maior fonte que cabe na linha
  FONTE_P    = 1, ///< Fonte pequena (12 px)
  FONTE_M    = 2, ///< Fonte média (18 px)
  FONTE_G    = 3, ///< Fonte grande (24 px)
  FONTE_GG   = 4  ///< Fonte extra grande (40 px)
};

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

struct FonteImagem {
  bool ativa = false;
  const uint8_t* dados = nullptr;
  size_t tamanho = 0;
  fs::FS* fs = nullptr;
  String caminho = "";
};

struct ZonaTexto {
  int16_t x = 0, y = 0, w = 240, h = 30;
  uint32_t corTexto = BRANCO;
  uint32_t corFundo = PRETO;
  AlinhamentoH alinhH = CENTRO;
  AlinhamentoV alinhV = MEIO;
  ModoAjuste ajuste = FIT;
  TamanhoFonte fonte = FONTE_AUTO;

  // Metadados para linhas declarativas automáticas
  bool ehLinhaAuto = false;
  uint8_t numeroLinha = 0;
  TipoLinha tipo = VALOR;
  uint8_t peso = 26;
  bool fundoProprio = false;

  // Conteúdo de imagem (PNG/JPG/BMP ou Bitmap RGB565)
  bool ehImagem = false;
  FonteImagem imagem;
  bool ehBitmap565 = false;
  const uint16_t* dados565 = nullptr;
  int16_t bmpW = 0, bmpH = 0;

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

/**
 * @brief Representa uma página de conteúdo exibida na janela central do VisorK10.
 */
class Tela {
  friend class VisorK10;

private:
  uint32_t _corFundoTela;
  FonteImagem _fundoImagem;
  std::vector<ZonaTexto> _zonas;
  uint8_t _zonaSelecionada = 0;
  bool _layoutSujo = false;

  void garantirZona(uint8_t id);
  int encontrarIndiceLinha(uint8_t numero) const;
  void recalcularLayout(int16_t yInicio, int16_t alturaDisponivel);

public:
  /**
   * @brief Cria uma nova tela com a cor de fundo especificada.
   * @param corFundo Cor de fundo da área central (padrão: PRETO).
   */
  Tela(uint32_t corFundo = PRETO);

  // ==========================================================================
  // Suporte a Imagens (Fundo e Principal / Declarativa)
  // ==========================================================================

  /**
   * @brief Define uma imagem (PNG, JPG ou BMP) em memória Flash (PROGMEM) como plano de fundo.
   *
   * @param dados   Ponteiro para o array de bytes da imagem (ex: fundo_jpg).
   * @param tamanho Tamanho total do array em bytes (ex: sizeof(fundo_jpg)).
   * @return Referência para a própria Tela.
   */
  Tela& imagemFundo(const uint8_t* dados, size_t tamanho);

  /**
   * @brief Define um arquivo de imagem (PNG, JPG ou BMP) do SD ou LittleFS como plano de fundo.
   *
   * @param sistemaArquivos Sistema de arquivos (ex: SD ou LittleFS).
   * @param caminho         Caminho do arquivo com barra inicial (ex: "/fundo.jpg").
   * @return Referência para a própria Tela.
   */
  Tela& imagemFundo(fs::FS& sistemaArquivos, const char* caminho);

  /**
   * @brief Remove a imagem de fundo e volta a usar a cor sólida da tela.
   * @return Referência para a própria Tela.
   */
  Tela& removerImagemFundo();

  /**
   * @brief Exibe uma imagem em memória Flash (PROGMEM) ocupando toda a janela central.
   *
   * @param dados   Ponteiro para o array de bytes da imagem (PNG, JPG ou BMP).
   * @param tamanho Tamanho total do array em bytes (ex: sizeof(logo_png)).
   * @return Referência para a própria Tela.
   */
  Tela& imagemPrincipal(const uint8_t* dados, size_t tamanho);

  /**
   * @brief Exibe um arquivo de imagem (SD ou LittleFS) ocupando toda a janela central.
   *
   * @param sistemaArquivos Sistema de arquivos (ex: SD ou LittleFS).
   * @param caminho         Caminho do arquivo (ex: "/foto01.jpg").
   * @return Referência para a própria Tela.
   */
  Tela& imagemPrincipal(fs::FS& sistemaArquivos, const char* caminho);

  /**
   * @brief Adiciona uma imagem (Flash/PROGMEM) como uma linha declarativa junto com textos.
   *
   * @param numero     Posição da linha de cima para baixo (1 a 8).
   * @param dados      Ponteiro para o array de bytes da imagem (PNG, JPG ou BMP).
   * @param tamanho    Tamanho total do array em bytes.
   * @param pesoAltura Proporção de altura da imagem em relação aos textos (padrão: 38).
   * @return Referência para a própria Tela.
   */
  Tela& imagem(uint8_t numero, const uint8_t* dados, size_t tamanho, uint8_t pesoAltura = 38);

  /**
   * @brief Adiciona um arquivo de imagem (SD ou LittleFS) como uma linha declarativa.
   *
   * @param numero          Posição da linha de cima para baixo (1 a 8).
   * @param sistemaArquivos Sistema de arquivos (ex: SD ou LittleFS).
   * @param caminho         Caminho do arquivo (ex: "/icone.png").
   * @param pesoAltura      Proporção de altura da imagem (padrão: 38).
   * @return Referência para a própria Tela.
   */
  Tela& imagem(uint8_t numero, fs::FS& sistemaArquivos, const char* caminho, uint8_t pesoAltura = 38);

  /**
   * @brief Adiciona um bitmap RGB565 puro (PROGMEM) como linha declarativa.
   *
   * @param numero      Posição da linha de cima para baixo (1 a 8).
   * @param dadosRGB565 Ponteiro para o array uint16_t em RGB565.
   * @param largura     Largura da imagem em pixels.
   * @param altura      Altura da imagem em pixels.
   * @param pesoAltura  Proporção de altura da imagem (padrão: 38).
   * @return Referência para a própria Tela.
   */
  Tela& bitmap(uint8_t numero, const uint16_t* dadosRGB565, int16_t largura, int16_t altura, uint8_t pesoAltura = 38);

  // ==========================================================================
  // API Declarativa de Textos (Linhas autoajustáveis)
  // ==========================================================================

  Tela& linha(uint8_t numero, TipoLinha tipo, const String& texto,
              uint32_t corTexto = BRANCO, uint32_t corFundo = COR_TRANSPARENTE);
  Tela& linha(uint8_t numero, TipoLinha tipo, const char* texto,
              uint32_t corTexto = BRANCO, uint32_t corFundo = COR_TRANSPARENTE);

  Tela& escrever(uint8_t numero, const String& texto);
  Tela& escrever(uint8_t numero, const char* texto);
  Tela& escrever(uint8_t numero, int valor);
  Tela& escrever(uint8_t numero, float valor, uint8_t casasDecimais = 1);

  Tela& atualizar(uint8_t numero, const String& texto,
                  uint32_t corTexto, uint32_t corFundo = COR_TRANSPARENTE);

  Tela& alinharLinha(uint8_t numero, AlinhamentoH h, AlinhamentoV v = MEIO);
  Tela& fonteLinha(uint8_t numero, TamanhoFonte tam);
  Tela& piscarLinha(uint8_t numero, bool ativo, uint16_t intervaloMs = 500);
  Tela& removerLinha(uint8_t numero);
  Tela& limpar();

  // ==========================================================================
  // API Avançada (Posicionamento manual por coordenadas em pixels)
  // ==========================================================================

  Tela& configurarZona(uint8_t id, int16_t x, int16_t y, int16_t w, int16_t h);
  Tela& em(uint8_t id);
  Tela& cor(uint32_t corTexto, uint32_t corFundo);
  Tela& cor(uint32_t corTexto);
  Tela& alinhar(AlinhamentoH h, AlinhamentoV v = MEIO);
  Tela& ajuste(ModoAjuste modo);
  Tela& fonte(TamanhoFonte tam);
  Tela& piscar(bool ativo, uint16_t intervaloMs = 500);

  Tela& escrever(const char* texto);
  Tela& escrever(const String& texto);
  Tela& escrever(int valor);
  Tela& escrever(float valor, uint8_t casasDecimais = 1);
  Tela& limparZona();

  void marcarTodasSujas();
};

/**
 * @brief Controlador principal do visor, barras fixas (topo/rodapé) e botões A/B.
 */
class VisorK10 {
private:
  LGFX_K10 _tft;
  std::vector<Tela*> _paginas;
  int _paginaAtual = -1;

  static constexpr int16_t ALTURA_BARRA_TOP = 24;
  bool _barraAtiva = true;
  uint8_t _hora = 12, _minuto = 0;
  uint32_t _ultimoTickRelogio = 0;
  bool _wifiConectado = false;
  bool _btConectado = false;
  bool _barraSuja = true;

  static constexpr int16_t ALTURA_RODAPE = 26;
  bool _rodapeAtivo = false;
  String _rodapeTexto = "";
  uint32_t _rodapeCorTexto = CIANO;
  uint32_t _rodapeCorFundo = CINZA_ESC;
  bool _rodapeSujo = true;

  bool _modoCamera = false;

  bool _estadoAntA = false, _estadoAntB = false;
  bool _cliqueA = false, _cliqueB = false;
  uint32_t _ultimoDebounce = 0;

  void iniciarExpansorI2C();
  void lerBotoesI2C();
  void desenharBarraStatus();
  void desenharRodape();
  void limparAreaCentral(Tela* t);
  bool obterDimensoesImagem(const FonteImagem& img, uint8_t& formatoOut, int32_t& wOut, int32_t& hOut);
  bool desenharImagem(const FonteImagem& img, int16_t x, int16_t y, int16_t w, int16_t h, bool preencherTudo);
  void renderizarZona(Tela* t, ZonaTexto& z);
  const lgfx::IFont* obterFonteLGFX(TamanhoFonte tam);
  const lgfx::IFont* escolherMelhorFonte(const std::vector<String>& linhas, int16_t larguraUtil, int16_t alturaUtil, float& escalaOut);

public:
  VisorK10();

  void iniciar(bool mostrarBarraStatus = true);
  void brilhoTela(bool ligado);

  void mostrarBarraStatus(bool visivel);
  void definirHora(uint8_t hora, uint8_t minuto);
  void definirStatusConexao(bool wifi, bool bluetooth = false);

  void rodape(const String& texto, uint32_t corTexto = CIANO, uint32_t corFundo = CINZA_ESC);
  void rodape(const char* texto, uint32_t corTexto = CIANO, uint32_t corFundo = CINZA_ESC);
  void ocultarRodape();

  int adicionarTela(Tela& tela);
  void mostrarTela(uint8_t indice);
  void mostrarTela(Tela& tela);
  void alternarTela(Tela& telaA, Tela& telaB);
  void proximaTela();
  void telaAnterior();
  int indiceTelaAtual() const { return _paginaAtual; }

  void modoCamera(bool ativa);
  bool emModoCamera() const { return _modoCamera; }

  int16_t areaUtilX() const { return 0; }
  int16_t areaUtilY() const { return _barraAtiva ? ALTURA_BARRA_TOP : 0; }
  int16_t areaUtilLargura() const { return 240; }
  int16_t areaUtilAltura() const {
    int16_t yIni = areaUtilY();
    int16_t yFim = _rodapeAtivo ? (320 - ALTURA_RODAPE) : 320;
    return yFim - yIni;
  }

  LGFX_K10& tft() { return _tft; }

  bool clicouA();
  bool clicouB();
  bool pressionadoA() const { return _estadoAntA; }
  bool pressionadoB() const { return _estadoAntB; }

  void atualizar();
};