#ifndef BITDOGLAB_CREDENCIAL_H
#define BITDOGLAB_CREDENCIAL_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    CRED_VAZIO,
    CRED_GRAVADO,
    CRED_INVALIDO
} cred_estado_t;

/* Usar na tarefa de radio. Para consultar so o estado, passe NULL nas duas
 * saidas. Os buffers de saida, quando presentes, recebem 6 e 16 bytes. */
cred_estado_t cred_ler(uint8_t *mac, uint8_t *chave);

/* Estas operacoes exigem o escalonador SMP em execucao. Executar antes
 * de iniciar o radio, somente apos confirmacao fisica do operador. */
bool cred_gravar(const uint8_t *mac, const uint8_t *chave);
bool cred_apagar(void);

/* CRC-32/IEEE dos 6 bytes do MAC em ordem de exibicao e 16 bytes da chave.
 * Detecta erros de transporte. Nao e um autenticador. */
uint32_t cred_crc(const uint8_t *mac, const uint8_t *chave);

#endif
