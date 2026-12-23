#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Copiado por valor na fila. O núcleo da tela não acessa o estado do rádio. */
typedef struct {
    uint8_t pagina;                       /* 0 texto, 1 pulso, 2 gráfico, 3 atividade */
    bool ativo, parando, atrasado;
    uint8_t bpm, bat;                     /* BPM 0 ausente, bateria 255 desconhecida */
    uint8_t historico[48];                /* antiga -> nova, 0 marca uma lacuna */
    uint8_t n;
    uint32_t passos, calorias, horas;      /* UINT32_MAX para dados ausentes */
    uint32_t amostras;
} visor_t;

typedef struct {
    char lin[8][17];
    visor_t monitor;
} tela_t;

/* fb tem 1025 bytes. fb[0] reservado, seguido das 8 páginas do SSD1306. */
void visor_render(uint8_t *fb, const tela_t *t);
void painel_init(void);
void painel_tick(const tela_t *nova, uint32_t agora);
