#pragma once

#include <Arduino.h>
#include <Wire.h>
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
  COR_TRANSPARENTE = 0xFF000000 ///< Usa automaticamente a cor de fundo da tela
};

/**
 * @brief Papel visual de cada linha declarativa no centro da tela.
 * Define a proporção de altura antes do cálculo da maior fonte possível.
 */
enum TipoLinha {
  LABEL,   ///< Título ou legenda compacta (peso visual menor)
  STATUS,  ///< Faixa de estado intermediária (ideal para avisos e conexões)
  VALOR    ///< Dado principal em destaque (recebe a maior altura e maior fonte)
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
  bool fundoProprio = false;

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
  // API Declarativa (Linhas autoajustáveis com maior fonte possível)
  // ==========================================================================

  /**
   * @brief Declara ou atualiza uma linha autoajustável no centro da tela.
   * A altura é distribuída automaticamente entre as linhas ativas e a maior
   * fonte que cabe sem cortar o texto é escolhida de forma automática.
   *
   * @param numero   Posição da linha de cima para baixo (1 a 8).
   * @param tipo     Papel visual: LABEL (compacto), STATUS (destaque) ou VALOR (grande).
   * @param texto    Texto inicial a ser exibido.
   * @param corTexto Cor das letras (ex: BRANCO, AZUL_CLARO, VERDE, AMARELO).
   * @param corFundo Cor de fundo da faixa (opcional; padrão: mesma cor da tela).
   * @return Referência para a própria Tela (permite encadear chamadas).
   */
  Tela& linha(uint8_t numero, TipoLinha tipo, const String& texto,
              uint32_t corTexto = BRANCO, uint32_t corFundo = COR_TRANSPARENTE);

  /**
   * @brief Declara ou atualiza uma linha autoajustável usando texto C-string.
   *
   * @param numero   Posição da linha de cima para baixo (1 a 8).
   * @param tipo     Papel visual: LABEL, STATUS ou VALOR.
   * @param texto    Texto inicial a ser exibido.
   * @param corTexto Cor das letras (padrão: BRANCO).
   * @param corFundo Cor de fundo da faixa (opcional).
   * @return Referência para a própria Tela.
   */
  Tela& linha(uint8_t numero, TipoLinha tipo, const char* texto,
              uint32_t corTexto = BRANCO, uint32_t corFundo = COR_TRANSPARENTE);

  /**
   * @brief Atualiza apenas o texto de uma linha já declarada, mantendo tipo e cores.
   *
   * @param numero Número da linha (1 a 8) criada anteriormente com linha().
   * @param texto  Novo texto (a fonte é recalculada automaticamente se necessário).
   * @return Referência para a própria Tela.
   */
  Tela& escrever(uint8_t numero, const String& texto);

  /**
   * @brief Atualiza apenas o texto de uma linha já declarada (C-string).
   *
   * @param numero Número da linha (1 a 8).
   * @param texto  Novo texto a ser exibido.
   * @return Referência para a própria Tela.
   */
  Tela& escrever(uint8_t numero, const char* texto);

  /**
   * @brief Exibe um número inteiro em uma linha já declarada.
   *
   * @param numero Número da linha (1 a 8).
   * @param valor  Valor inteiro a ser exibido.
   * @return Referência para a própria Tela.
   */
  Tela& escrever(uint8_t numero, int valor);

  /**
   * @brief Exibe um número decimal (float) em uma linha já declarada.
   *
   * @param numero         Número da linha (1 a 8).
   * @param valor          Valor decimal (ex: temperatura ou tensão).
   * @param casasDecimais  Quantidade de casas após a vírgula (padrão: 1).
   * @return Referência para a própria Tela.
   */
  Tela& escrever(uint8_t numero, float valor, uint8_t casasDecimais = 1);

  /**
   * @brief Atualiza o texto e as cores de uma linha já declarada.
   *
   * @param numero   Número da linha (1 a 8).
   * @param texto    Novo texto a ser exibido.
   * @param corTexto Nova cor das letras.
   * @param corFundo Nova cor de fundo (opcional; mantém a atual se omitido).
   * @return Referência para a própria Tela.
   */
  Tela& atualizar(uint8_t numero, const String& texto,
                  uint32_t corTexto, uint32_t corFundo = COR_TRANSPARENTE);

  /**
   * @brief Altera o alinhamento horizontal e vertical de uma linha específica.
   *
   * @param numero Número da linha (1 a 8).
   * @param h      Alinhamento horizontal: ESQUERDA, CENTRO ou DIREITA.
   * @param v      Alinhamento vertical: TOPO, MEIO ou BASE (padrão: MEIO).
   * @return Referência para a própria Tela.
   */
  Tela& alinharLinha(uint8_t numero, AlinhamentoH h, AlinhamentoV v = MEIO);

  /**
   * @brief Força um tamanho de fonte fixo em uma linha (substitui FONTE_AUTO).
   *
   * @param numero Número da linha (1 a 8).
   * @param tam    Tamanho desejado: FONTE_AUTO, FONTE_P, FONTE_M, FONTE_G ou FONTE_GG.
   * @return Referência para a própria Tela.
   */
  Tela& fonteLinha(uint8_t numero, TamanhoFonte tam);

  /**
   * @brief Faz uma linha piscar como alerta visual.
   *
   * @param numero      Número da linha (1 a 8).
   * @param ativo       true para ativar o pisca-pisca; false para fixar.
   * @param intervaloMs Tempo em milissegundos entre acender e apagar (padrão: 500).
   * @return Referência para a própria Tela.
   */
  Tela& piscarLinha(uint8_t numero, bool ativo, uint16_t intervaloMs = 500);

  /**
   * @brief Remove uma linha e redistribui automaticamente o espaço entre as restantes.
   *
   * @param numero Número da linha (1 a 8) a ser removida.
   * @return Referência para a própria Tela.
   */
  Tela& removerLinha(uint8_t numero);

  /**
   * @brief Remove todas as linhas da tela.
   * @return Referência para a própria Tela.
   */
  Tela& limpar();

  // ==========================================================================
  // API Avançada (Posicionamento manual por coordenadas em pixels)
  // ==========================================================================

  /**
   * @brief Configura manualmente uma zona retangular por coordenadas em pixels.
   */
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

  // Estado da barra superior fixa (24 px de altura: y = 0..23)
  static constexpr int16_t ALTURA_BARRA_TOP = 24;
  bool _barraAtiva = true;
  uint8_t _hora = 12, _minuto = 0;
  uint32_t _ultimoTickRelogio = 0;
  bool _wifiConectado = false;
  bool _btConectado = false;
  bool _barraSuja = true;

  // Estado do rodapé fixo (26 px de altura: y = 294..319)
  static constexpr int16_t ALTURA_RODAPE = 26;
  bool _rodapeAtivo = false;
  String _rodapeTexto = "";
  uint32_t _rodapeCorTexto = CIANO;
  uint32_t _rodapeCorFundo = CINZA_ESC;
  bool _rodapeSujo = true;

  // Modo câmera (oculta linhas centrais e libera janela útil entre topo e rodapé)
  bool _modoCamera = false;

  // Estado e debounce dos botões A e B (via XL9535)
  bool _estadoAntA = false, _estadoAntB = false;
  bool _cliqueA = false, _cliqueB = false;
  uint32_t _ultimoDebounce = 0;

  void iniciarExpansorI2C();
  void lerBotoesI2C();
  void desenharBarraStatus();
  void desenharRodape();
  void renderizarZona(ZonaTexto& z);
  const lgfx::IFont* obterFonteLGFX(TamanhoFonte tam);
  const lgfx::IFont* escolherMelhorFonte(const std::vector<String>& linhas, int16_t larguraUtil, int16_t alturaUtil, float& escalaOut);

public:
  VisorK10();

  /**
   * @brief Inicializa o barramento I2C (pinos 47/48), o expansor XL9535 e o LCD.
   * @param mostrarBarraStatus true exibe a barra fixa de relógio e Wi-Fi no topo (padrão: true).
   */
  void iniciar(bool mostrarBarraStatus = true);

  /**
   * @brief Liga ou desliga a luz de fundo (backlight) da tela sem afetar outros periféricos.
   * @param ligado true acende a tela; false apaga.
   */
  void brilhoTela(bool ligado);

  // ==========================================================================
  // Barra de Status Superior (Fixa)
  // ==========================================================================

  /**
   * @brief Exibe ou oculta a barra superior fixa e reajusta a área útil central.
   * @param visivel true para mostrar; false para ocultar.
   */
  void mostrarBarraStatus(bool visivel);

  /**
   * @brief Ajusta o relógio exibido no canto superior esquerdo da barra de status.
   * @param hora   Hora no formato 24h (0 a 23).
   * @param minuto Minuto (0 a 59).
   */
  void definirHora(uint8_t hora, uint8_t minuto);

  /**
   * @brief Atualiza os indicadores de Wi-Fi e Bluetooth na barra superior.
   * @param wifi      true pinta o ícone WiFi de verde; false deixa cinza.
   * @param bluetooth true pinta o ícone BT de ciano; false deixa cinza.
   */
  void definirStatusConexao(bool wifi, bool bluetooth = false);

  // ==========================================================================
  // Rodapé / Barra de Ações (Fixo na base da tela)
  // ==========================================================================

  /**
   * @brief Define e exibe a barra de rodapé fixa na parte inferior da tela.
   * Permanece visível mesmo ao trocar de tela ou ativar o modo câmera.
   *
   * @param texto    Texto exibido na base (ex: "[A] Confirmar  [B] Câmera").
   * @param corTexto Cor das letras (padrão: CIANO).
   * @param corFundo Cor de fundo da barra inferior (padrão: CINZA_ESC).
   */
  void rodape(const String& texto, uint32_t corTexto = CIANO, uint32_t corFundo = CINZA_ESC);

  /**
   * @brief Define e exibe a barra de rodapé fixa (C-string).
   *
   * @param texto    Texto exibido na base.
   * @param corTexto Cor das letras (padrão: CIANO).
   * @param corFundo Cor de fundo da barra inferior (padrão: CINZA_ESC).
   */
  void rodape(const char* texto, uint32_t corTexto = CIANO, uint32_t corFundo = CINZA_ESC);

  /**
   * @brief Oculta a barra de rodapé e expande a área central até o fim da tela.
   */
  void ocultarRodape();

  // ==========================================================================
  // Gerenciamento de Telas (Janela Central)
  // ==========================================================================

  /**
   * @brief Registra uma Tela no visor. Se for a primeira, exibe imediatamente.
   * @param tela Objeto Tela configurado com linhas ou zonas.
   * @return Índice numérico atribuído a essa tela.
   */
  int adicionarTela(Tela& tela);

  /**
   * @brief Exibe uma Tela pelo seu índice numérico, preservando topo e rodapé.
   * @param indice Índice retornado por adicionarTela().
   */
  void mostrarTela(uint8_t indice);

  /**
   * @brief Exibe diretamente o objeto Tela informado (registra automaticamente se necessário).
   * @param tela Referência para o objeto Tela a ser exibido.
   */
  void mostrarTela(Tela& tela);

  /**
   * @brief Alterna entre duas telas (se estiver na A vai para B; caso contrário vai para A).
   * @param telaA Primeira tela.
   * @param telaB Segunda tela.
   */
  void alternarTela(Tela& telaA, Tela& telaB);

  /**
   * @brief Avança para a próxima tela cadastrada.
   */
  void proximaTela();

  /**
   * @brief Volta para a tela anterior cadastrada.
   */
  void telaAnterior();

  /**
   * @brief Retorna o índice da tela atualmente ativa (-1 se nenhuma).
   */
  int indiceTelaAtual() const { return _paginaAtual; }

  // ==========================================================================
  // Modo Câmera e Geometria da Área Útil Central
  // ==========================================================================

  /**
   * @brief Ativa ou desativa o modo câmera na janela central.
   * Quando ativo, oculta o texto da tela e limpa apenas o centro, mantendo
   * intactos a barra superior e o rodapé. Ao desativar, restaura o texto.
   *
   * @param ativa true para liberar o centro para a câmera; false para voltar ao texto.
   */
  void modoCamera(bool ativa);

  /**
   * @brief Indica se o visor está atualmente no modo câmera.
   */
  bool emModoCamera() const { return _modoCamera; }

  /**
   * @brief Coordenada X inicial da janela útil central (0).
   */
  int16_t areaUtilX() const { return 0; }

  /**
   * @brief Coordenada Y inicial da janela útil central (logo abaixo da barra superior).
   */
  int16_t areaUtilY() const { return _barraAtiva ? ALTURA_BARRA_TOP : 0; }

  /**
   * @brief Largura em pixels da janela útil central (240).
   */
  int16_t areaUtilLargura() const { return 240; }

  /**
   * @brief Altura em pixels da janela útil central (descontando barra superior e rodapé).
   */
  int16_t areaUtilAltura() const {
    int16_t yIni = areaUtilY();
    int16_t yFim = _rodapeAtivo ? (320 - ALTURA_RODAPE) : 320;
    return yFim - yIni;
  }

  /**
   * @brief Acesso direto ao driver LovyanGFX (usado internamente por bibliotecas como CameraK10).
   */
  LGFX_K10& tft() { return _tft; }

  // ==========================================================================
  // Leitura dos Botões Físicos A e B
  // ==========================================================================

  /**
   * @brief Retorna true uma única vez cada vez que o botão físico A é pressionado.
   */
  bool clicouA();

  /**
   * @brief Retorna true uma única vez cada vez que o botão físico B é pressionado.
   */
  bool clicouB();

  /**
   * @brief Retorna true enquanto o botão físico A estiver mantido pressionado.
   */
  bool pressionadoA() const { return _estadoAntA; }

  /**
   * @brief Retorna true enquanto o botão físico B estiver mantido pressionado.
   */
  bool pressionadoB() const { return _estadoAntB; }

  /**
   * @brief Atualiza botões, relógio interno, barras fixas e zonas alteradas (chamar no loop).
   */
  void atualizar();
};