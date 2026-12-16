#include <Arduino.h>
#include "TelaK10.h"
#include "logo.h"

VisorK10 visor;
Tela     tela(PRETO);

void setup() {
  visor.iniciar(true);
  visor.rodape("Teste de Imagem - TelaK10", CIANO);

  tela.imagem(1, logo_png, sizeof(logo_png));
  tela.linha(2, LABEL, "UNIHIKER K10", AZUL_CLARO);
  tela.linha(3, VALOR, "Logo Carregado!", VERDE);

  visor.mostrarTela(tela);
}

void loop() {
  visor.atualizar();
}