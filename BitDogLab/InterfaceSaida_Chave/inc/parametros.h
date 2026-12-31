#ifndef INTERFACE_PARAMETROS_H
#define INTERFACE_PARAMETROS_H

// Para mudar como uma chave funciona, edite somente a linha correspondente.
// Nos botões, SEGUIR mantém a saída alta enquanto o contato está fechado.
// Nos eixos, PULSAR produz um pulso ao entrar na extremidade.
typedef enum { ALTERNAR, SEGUIR, PULSAR } modo_chave_t;
#define MODO_A       ALTERNAR
#define MODO_B       ALTERNAR
#define MODO_CLIQUE  ALTERNAR
#define MODO_X_MAX   ALTERNAR
#define MODO_X_MIN   ALTERNAR
#define MODO_Y_MAX   ALTERNAR
#define MODO_Y_MIN   ALTERNAR

// Quatro intervalos de 5 ms formam a janela de confirmação do botão.
enum { LEITURA_BOTAO_MS = 5, ESTABILIDADE_MS = 20 };

// Um ciclo lê X e depois Y. O limite evita esperar indefinidamente pelo DMA.
enum { PAUSA_EIXOS_MS = 30, LIMITE_DMA_MS = 50, PULSO_EIXO_MS = 150 };

// O ADC tem 12 bits. A separação entre entrada e rearme evita novas
// comutações quando o cursor oscila perto de uma extremidade.
enum { ENTRAR_MIN = 300, REARMAR_MIN = 500,
       REARMAR_MAX = 3600, ENTRAR_MAX = 3800 };

_Static_assert((MODO_A == ALTERNAR || MODO_A == SEGUIR) &&
               (MODO_B == ALTERNAR || MODO_B == SEGUIR) &&
               (MODO_CLIQUE == ALTERNAR || MODO_CLIQUE == SEGUIR),
               "Botoes aceitam ALTERNAR ou SEGUIR");
_Static_assert((MODO_X_MAX == ALTERNAR || MODO_X_MAX == PULSAR) &&
               (MODO_X_MIN == ALTERNAR || MODO_X_MIN == PULSAR) &&
               (MODO_Y_MAX == ALTERNAR || MODO_Y_MAX == PULSAR) &&
               (MODO_Y_MIN == ALTERNAR || MODO_Y_MIN == PULSAR),
               "Extremos aceitam ALTERNAR ou PULSAR");

// A tela é consultada a cada 80 ms e só é reenviada se o estado mudou.
enum { CONSULTA_OLED_MS = 80, REPETIR_OLED_MS = 500 };

// A tarefa inverte a saída duas vezes por período.
enum { FREQUENCIA_GP17_HZ = 5, FREQUENCIA_GP28_HZ = 1 };

_Static_assert(LEITURA_BOTAO_MS > 0 && ESTABILIDADE_MS >= LEITURA_BOTAO_MS,
               "Revise os tempos dos botoes");
_Static_assert(PAUSA_EIXOS_MS > 0 && LIMITE_DMA_MS > 0 && PULSO_EIXO_MS > 0,
               "Use tempos positivos para o joystick");
_Static_assert(0 <= ENTRAR_MIN && ENTRAR_MIN < REARMAR_MIN &&
               REARMAR_MIN < REARMAR_MAX && REARMAR_MAX < ENTRAR_MAX &&
               ENTRAR_MAX <= 4095, "Revise os limites do ADC");
_Static_assert(CONSULTA_OLED_MS > 0 && REPETIR_OLED_MS > 0, "Revise os tempos do OLED");

#endif
