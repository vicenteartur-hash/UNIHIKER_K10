#include "RedeK10.h"

RedeK10::RedeK10(const char* nomeAP, long fusoHorarioSeg)
  : _nomeAP(nomeAP),
    _fusoHorarioSeg(fusoHorarioSeg),
    _server(80),
    _status(REDE_DESCONECTADA),
    _eventoMudouStatus(false),
    _inicioTentativa(0),
    _agendarReconexao(0),
    _ultimaChecagemRelogio(0),
    _horaValida(false),
    _ultimoSegundo(-1),
    _ultimoMinuto(-1),
    _eventoMudouSegundo(false),
    _eventoMudouMinuto(false) {
  memset(&_infoTempo, 0, sizeof(_infoTempo));
}

void RedeK10::definirStatus(StatusRede novoStatus) {
  if (_status != novoStatus) {
    _status = novoStatus;
    _eventoMudouStatus = true;
  }
}

bool RedeK10::mudouStatus() {
  if (_eventoMudouStatus) {
    _eventoMudouStatus = false;
    return true;
  }
  return false;
}

bool RedeK10::mudouSegundo() {
  if (_eventoMudouSegundo) {
    _eventoMudouSegundo = false;
    return true;
  }
  return false;
}

bool RedeK10::mudouMinuto() {
  if (_eventoMudouMinuto) {
    _eventoMudouMinuto = false;
    return true;
  }
  return false;
}

void RedeK10::iniciar() {
  _prefs.begin("wifi_k10", true);
  _ssidSalvo = _prefs.getString("ssid", "");
  _passSalvo = _prefs.getString("pass", "");
  _prefs.end();

  if (_ssidSalvo.length() == 0) {
    abrirPortal();
  } else {
    reconectar();
  }
}

void RedeK10::escanearRedes() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);

  int n = WiFi.scanNetworks();
  _listaRedesHTML = "";

  if (n > 0) {
    int limite = (n > 8) ? 8 : n;
    for (int i = 0; i < limite; i++) {
      String nome = WiFi.SSID(i);
      if (nome.length() == 0) continue;
      nome.replace("\"", "&quot;");
      nome.replace("<", "&lt;");
      _listaRedesHTML += "<button type='button' class='rede' onclick=\"document.getElementById('ssid').value=this.innerText\">" + nome + "</button>";
    }
  }
  WiFi.scanDelete();
}

void RedeK10::handlePaginaConfig() {
  String html;
  html.reserve(2400);

  html += F("<!DOCTYPE html><html lang='pt-BR'><head><meta charset='UTF-8'>"
            "<meta name='viewport' content='width=device-width,initial-scale=1'>"
            "<title>UNIHIKER K10 - Wi-Fi</title><style>"
            "body{font-family:sans-serif;background:#12151c;color:#fff;margin:0;padding:20px;display:flex;justify-content:center;}"
            ".card{background:#1e2229;padding:22px;border-radius:12px;width:100%;max-width:360px;box-shadow:0 4px 15px rgba(0,0,0,.4);}"
            "h2{margin-top:0;color:#00ffff;text-align:center;font-size:20px;}"
            "p{font-size:13px;color:#b0b8c4;margin-bottom:14px;}"
            "label{display:block;font-size:13px;margin:12px 0 5px;color:#dfe6e9;}"
            "input{width:100%;box-sizing:border-box;padding:12px;border-radius:8px;border:1px solid #343a46;background:#12151c;color:#fff;font-size:15px;}"
            ".btn{width:100%;padding:14px;margin-top:18px;border:none;border-radius:8px;background:#2ecc71;color:#000;font-weight:bold;font-size:16px;cursor:pointer;}"
            ".redes{display:flex;flex-wrap:wrap;gap:6px;margin-bottom:10px;}"
            ".rede{background:#2c323d;color:#00ffff;border:1px solid #3d4554;border-radius:6px;padding:6px 10px;font-size:12px;cursor:pointer;}"
            "</style></head><body><div class='card'>"
            "<h2>UNIHIKER K10</h2>"
            "<p>Toque em uma rede encontrada ou digite o nome e a senha do seu Wi-Fi (2.4 GHz):</p>");

  if (_listaRedesHTML.length() > 0) {
    html += F("<div class='redes'>");
    html += _listaRedesHTML;
    html += F("</div>");
  }

  html += F("<form action='/salvar' method='POST'>"
            "<label>Nome da Rede (SSID)</label>"
            "<input id='ssid' name='ssid' type='text' required placeholder='Ex: MinhaCasa_2G' value='");
  html += _ssidSalvo;
  html += F("'>"
            "<label>Senha do Wi-Fi</label>"
            "<input name='pass' type='password' placeholder='Digite a senha'>"
            "<button class='btn' type='submit'>Salvar e Conectar</button>"
            "</form></div></body></html>");

  _server.send(200, "text/html", html);
}

void RedeK10::handleSalvarConfig() {
  String novoSSID = _server.arg("ssid");
  String novaPass = _server.arg("pass");
  novoSSID.trim();

  if (novoSSID.length() == 0) {
    _server.send(400, "text/plain", "Nome da rede invalido.");
    return;
  }

  _prefs.begin("wifi_k10", false);
  _prefs.putString("ssid", novoSSID);
  _prefs.putString("pass", novaPass);
  _prefs.end();

  _ssidSalvo = novoSSID;
  _passSalvo = novaPass;

  String resp = F("<!DOCTYPE html><html lang='pt-BR'><head><meta charset='UTF-8'>"
                  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                  "<style>body{font-family:sans-serif;background:#12151c;color:#fff;text-align:center;padding:40px 20px;}"
                  "h2{color:#2ecc71;}</style></head><body>"
                  "<h2>Configuração Salva!</h2>"
                  "<p>A UNIHIKER K10 está conectando na rede <b>");
  resp += _ssidSalvo;
  resp += F("</b>.<br><br>Já pode fechar esta página e voltar ao seu Wi-Fi normal.</p></body></html>");

  _server.send(200, "text/html", resp);
  _agendarReconexao = millis() + 1500;
}

void RedeK10::abrirPortal() {
  _horaValida = false;
  _dnsServer.stop();
  _server.stop();

  escanearRedes();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(_nomeAP);
  delay(100);

  _dnsServer.start(53, "*", WiFi.softAPIP());

  _server.on("/", HTTP_GET, [this]() { this->handlePaginaConfig(); });
  _server.on("/salvar", HTTP_POST, [this]() { this->handleSalvarConfig(); });
  _server.onNotFound([this]() { this->handlePaginaConfig(); });
  _server.begin();

  definirStatus(REDE_PORTAL_ATIVO);
}

void RedeK10::reconectar() {
  if (_ssidSalvo.length() == 0) {
    abrirPortal();
    return;
  }

  _horaValida = false;
  _inicioTentativa = millis();
  _dnsServer.stop();
  _server.stop();

  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.begin(_ssidSalvo.c_str(), _passSalvo.c_str());

  definirStatus(REDE_CONECTANDO);
}

void RedeK10::limparCredenciais() {
  _prefs.begin("wifi_k10", false);
  _prefs.clear();
  _prefs.end();

  _ssidSalvo = "";
  _passSalvo = "";
  abrirPortal();
}

void RedeK10::sincronizarHora() {
  if (!conectado()) return;
  _horaValida = false;
  configTime(_fusoHorarioSeg, 0, "a.st1.ntp.br", "pool.ntp.org");
}

void RedeK10::atualizarRelogio() {
  if (millis() - _ultimaChecagemRelogio < 200) return;
  _ultimaChecagemRelogio = millis();

  struct tm tempo;
  if (!getLocalTime(&tempo, 5)) return;
  if ((tempo.tm_year + 1900) < 2025) return;

  _infoTempo = tempo;
  _horaValida = true;

  if (_infoTempo.tm_sec != _ultimoSegundo) {
    _ultimoSegundo = _infoTempo.tm_sec;
    _eventoMudouSegundo = true;
  }

  if (_infoTempo.tm_min != _ultimoMinuto) {
    _ultimoMinuto = _infoTempo.tm_min;
    _eventoMudouMinuto = true;
  }
}

String RedeK10::horaFormatada() const {
  if (!_horaValida) return "--:--:--";
  char buf[40];
  snprintf(buf, sizeof(buf), "%02d:%02d:%02d", _infoTempo.tm_hour, _infoTempo.tm_min, _infoTempo.tm_sec);
  return String(buf);
}

String RedeK10::dataFormatada() const {
  if (!_horaValida) return "--/--/----";
  char buf[40];
  snprintf(buf, sizeof(buf), "%02d/%02d/%04d", _infoTempo.tm_mday, _infoTempo.tm_mon + 1, _infoTempo.tm_year + 1900);
  return String(buf);
}

void RedeK10::atualizar() {
  if (_status == REDE_PORTAL_ATIVO) {
    _dnsServer.processNextRequest();
    _server.handleClient();

    if (_agendarReconexao > 0 && millis() >= _agendarReconexao) {
      _agendarReconexao = 0;
      reconectar();
    }
  }
  else if (_status == REDE_CONECTANDO) {
    if (WiFi.status() == WL_CONNECTED) {
      definirStatus(REDE_CONECTADA);
      sincronizarHora();
    } else if (millis() - _inicioTentativa > 15000) {
      abrirPortal();
    }
  }
  else if (_status == REDE_CONECTADA) {
    if (WiFi.status() != WL_CONNECTED) {
      reconectar();
    } else {
      atualizarRelogio();
    }
  }
}