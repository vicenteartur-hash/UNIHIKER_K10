#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <time.h>

enum StatusRede {
  REDE_DESCONECTADA,
  REDE_CONECTANDO,
  REDE_PORTAL_ATIVO,
  REDE_CONECTADA
};

class RedeK10 {
private:
  const char* _nomeAP;
  long        _fusoHorarioSeg;

  Preferences _prefs;
  WebServer   _server;
  DNSServer   _dnsServer;

  StatusRede  _status;
  bool        _eventoMudouStatus;

  String      _ssidSalvo;
  String      _passSalvo;
  String      _listaRedesHTML;

  uint32_t    _inicioTentativa;
  uint32_t    _agendarReconexao;
  uint32_t    _ultimaChecagemRelogio;

  bool        _horaValida;
  struct tm   _infoTempo;
  int         _ultimoSegundo;
  int         _ultimoMinuto;
  bool        _eventoMudouSegundo;
  bool        _eventoMudouMinuto;

  void definirStatus(StatusRede novoStatus);
  void escanearRedes();
  void handlePaginaConfig();
  void handleSalvarConfig();
  void atualizarRelogio();

public:
  RedeK10(const char* nomeAP = "Configurar-K10", long fusoHorarioSeg = -3 * 3600);

  // Ciclo de vida (chamar no setup e no loop)
  void iniciar();
  void atualizar();

  // Comandos de controle
  void abrirPortal();
  void reconectar();
  void sincronizarHora();
  void limparCredenciais();

  // Consulta de estado e eventos (disparam true uma única vez por mudança)
  StatusRede status() const { return _status; }
  bool conectado()    const { return _status == REDE_CONECTADA; }
  bool emPortal()     const { return _status == REDE_PORTAL_ATIVO; }
  bool conectando()   const { return _status == REDE_CONECTANDO; }
  bool mudouStatus();

  // Informações da rede
  String ssid()     const { return _ssidSalvo; }
  String nomeAP()   const { return String(_nomeAP); }
  String ip()       const { return WiFi.localIP().toString(); }
  String ipPortal() const { return WiFi.softAPIP().toString(); }

  // Relógio e data sincronizados via NTP
  bool    horaValida() const { return _horaValida; }
  bool    mudouSegundo();
  bool    mudouMinuto();
  uint8_t hora()       const { return _horaValida ? _infoTempo.tm_hour : 0; }
  uint8_t minuto()     const { return _horaValida ? _infoTempo.tm_min  : 0; }
  uint8_t segundo()    const { return _horaValida ? _infoTempo.tm_sec  : 0; }
  String  horaFormatada() const; // Retorna "HH:MM:SS"
  String  dataFormatada() const; // Retorna "DD/MM/AAAA"
};