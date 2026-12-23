/* Visor 128x64. A mesma função pura escreve o framebuffer no Pico e no teste. */
#include "painel.h"
#include "ssd1306_text.h"
#include <stdio.h>
#include <string.h>

enum { LARGURA = 128, ALTURA = 64 };

/* Glifos próprios para o painel gráfico. Cinco colunas por caractere. */
static const uint8_t letras[][5] = {
    {126,9,9,9,126}, {127,73,73,73,54}, {62,65,65,65,34},
    {127,65,65,34,28}, {127,73,73,73,65}, {127,9,9,9,1},
    {62,65,73,73,122}, {127,8,8,8,127}, {0,65,127,65,0},
    {32,64,64,64,63}, {127,8,20,34,65}, {127,64,64,64,64},
    {127,2,12,2,127}, {127,4,8,16,127}, {62,65,65,65,62},
    {127,9,9,9,6}, {62,65,81,33,94}, {127,9,25,41,70},
    {38,73,73,73,50}, {1,1,127,1,1}, {63,64,64,64,63},
    {31,32,64,32,31}, {127,32,24,32,127}, {99,20,8,20,99},
    {3,4,120,4,3}, {97,81,73,69,67}
};
static const uint8_t algarismos[][5] = {
    {62,65,65,65,62}, {0,66,127,64,0}, {98,81,73,73,70},
    {34,65,73,73,54}, {24,20,18,127,16}, {39,69,69,69,57},
    {62,73,73,73,50}, {1,113,9,5,3}, {54,73,73,73,54},
    {38,73,73,73,62}
};

static void ponto(uint8_t *fb, int x, int y) {
    if ((unsigned)x < LARGURA && (unsigned)y < ALTURA)
        fb[1 + (y / 8) * LARGURA + x] |= (uint8_t)(1u << (y % 8));
}
static void caixa(uint8_t *fb, int x, int y, int w, int h) {
    for (int i = 0; i < w; ++i)
        for (int j = 0; j < h; ++j) ponto(fb, x + i, y + j);
}
static void texto(uint8_t *fb, int x, int y, const char *s) {
    static const uint8_t traco[] = {8,8,8,8,8};
    static const uint8_t porcento[] = {99,19,8,100,99};
    for (; *s; ++s, x += 6) {
        const uint8_t *g;
        if (*s >= 'A' && *s <= 'Z') g = letras[*s - 'A'];
        else if (*s >= '0' && *s <= '9') g = algarismos[*s - '0'];
        else if (*s == '-') g = traco;
        else if (*s == '%') g = porcento;
        else continue;
        for (int i = 0; i < 5; ++i)
            for (int j = 0; j < 7; ++j)
                if (g[i] & (1u << j))
                    ponto(fb, x + i, y + j);
    }
}
static int largura(const char *s) { return 6 * (int)strlen(s) - 1; }
static void centro(uint8_t *fb, int x, int y, const char *s) {
    texto(fb, x - largura(s) / 2, y, s);
}

static void topo(uint8_t *fb, const visor_t *m) {
    /* Símbolo Bluetooth, barras de pausa ou quadrado de sessão encerrada. */
    const char *estado;
    if (m->parando) {
        caixa(fb, 1, 1, 2, 7);
        caixa(fb, 5, 1, 2, 7);
        estado = "PARANDO";
    } else if (!m->ativo) {
        caixa(fb, 1, 2, 5, 5);
        estado = "FIM";
    } else {
        caixa(fb, 4, 0, 1, 9);
        for (int i = 0; i < 3; ++i) {
            ponto(fb, 4 + i, i);
            ponto(fb, 4 + i, 8 - i);
            ponto(fb, 4 - i, 4 - i);
            ponto(fb, 4 - i, 4 + i);
            ponto(fb, 4 + i, 4 - i);
            ponto(fb, 4 + i, 4 + i);
        }
        estado = m->atrasado ? "ATRASO" : m->amostras ? "AO VIVO" : "AGUARDA";
    }
    texto(fb, 11, 1, estado);
    for (int i = 1; i <= 3; ++i)
        caixa(fb, 58 + (i - 1) * 7, 3, i == m->pagina ? 5 : 2, 3);

    char bat[5] = "--";
    if (m->bat <= 100) snprintf(bat, sizeof bat, "%u%%", (unsigned)m->bat);
    texto(fb, 110 - largura(bat), 1, bat);
    caixa(fb, 113, 1, 13, 1);
    caixa(fb, 113, 7, 13, 1);
    caixa(fb, 113, 2, 1, 5);
    caixa(fb, 125, 2, 1, 5);
    caixa(fb, 126, 3, 2, 3);
    if (m->bat <= 100) caixa(fb, 115, 3, (m->bat * 9 + 50) / 100, 3);
    caixa(fb, 0, 10, LARGURA, 1);
}

/* Segmento inteiro de Bresenham. Cada ponto do gráfico é uma amostra. */
static void unir(uint8_t *fb, int x, int y, int x2, int y2, bool grosso) {
    int sx = x < x2 ? 1 : -1;
    int dx = x < x2 ? x2 - x : x - x2;
    int dy = y < y2 ? y - y2 : y2 - y;
    int sy = y < y2 ? 1 : -1;
    int erro = dx + dy;
    for (;;) {
        if (grosso) {
            caixa(fb, x - 1, y - 2, 3, 5);
            caixa(fb, x - 2, y - 1, 5, 3);
        } else ponto(fb, x, y);
        if (x == x2 && y == y2) break;
        int duplo = erro * 2;
        if (duplo >= dy) { erro += dy; x += sx; }
        if (duplo <= dx) { erro += dx; y += sy; }
    }
}

static bool valido(unsigned bpm) { return bpm > 0 && bpm < 255; }

static void grafico(uint8_t *fb, const visor_t *m, bool grande) {
    int n = m->n <= sizeof m->historico ? m->n : sizeof m->historico;
    int menor = 255, maior = 0, soma = 0, cont = 0;
    for (int i = 0; i < n; ++i) {
        int v = m->historico[i];
        if (!valido(v)) continue;
        if (v < menor) menor = v;
        if (v > maior) maior = v;
        soma += v;
        ++cont;
    }

    if (grande) {
        const char *const rotulos[3] = {"MIN", "MED", "MAX"};
        int valores[3] = {menor, cont ? (soma + cont / 2) / cont : 0, maior};
        for (int i = 0; i < 3; ++i) {
            char valor[12] = "--";
            if (cont) snprintf(valor, sizeof valor, "%d", valores[i]);
            centro(fb, 20 + i * 43, 45, rotulos[i]);
            centro(fb, 20 + i * 43, 56, valor);
        }
        caixa(fb, 42, 46, 1, 16);
        caixa(fb, 85, 46, 1, 16);
    }
    if (!cont || (!grande && m->atrasado)) {
        const char *aviso = !m->ativo ? "SEM BPM" : m->atrasado ? "SEM ATUALIZACAO" : "AGUARDANDO BPM";
        centro(fb, 64, grande ? 24 : 51, aviso);
        return;
    }

    /* Eixo X por ordem de chegada, Y autoajustado com amplitude mínima
       de 10 BPM. As posições sem pulso interrompem a curva. */
    int y0 = grande ? 15 : 48, h = grande ? 24 : 13;
    int faixa = maior - menor;
    int base = menor;
    if (faixa < 10) { base -= (10 - faixa) / 2; faixa = 10; }
    int antx = -1, anty = 0;
    for (int i = 0; i < n; ++i) {
        int v = m->historico[i];
        if (!valido(v)) { antx = -1; continue; }
        int x = n == 1 ? 64 : 2 + (123 * i) / (n - 1);
        int y = y0 + h - ((v - base) * h + faixa / 2) / faixa;
        if (antx >= 0) unir(fb, antx, anty, x, y, false);
        else caixa(fb, x, y, 2, 2);
        if (i == n - 1) caixa(fb, x - 1, y - 1, 3, 3);
        antx = x;
        anty = y;
    }
}

/* Algarismos de 20x28 px em traços. Um par 255,255 separa os traços. */
static void numero(uint8_t *fb, int x, int y, char c) {
    static const uint8_t linhas[][24][2] = {
        {{7,2},{12,2},{15,3},{17,6},{17,21},{15,24},{12,25},{7,25},{4,24},{2,21},{2,6},{4,3},{7,2}},
        {{4,7},{10,2},{10,25},{255,255},{4,25},{16,25}},
        {{2,7},{3,4},{6,2},{13,2},{16,4},{17,7},{16,11},{2,24},{2,25},{17,25}},
        {{2,5},{6,2},{12,2},{15,3},{17,6},{17,9},{15,12},{12,13},{8,13},
         {12,13},{15,14},{17,17},{17,21},{15,24},{12,25},{6,25},{2,22}},
        {{14,25},{14,2},{13,2},{2,17},{2,18},{17,18}},
        {{16,2},{4,2},{3,13},{7,11},{12,11},{15,12},{17,15},{17,21},{15,24},{12,25},{6,25},{2,22}},
        {{16,4},{12,2},{8,2},{5,3},{3,6},{2,10},{2,21},{4,24},{7,25},{12,25},{15,24},{17,21},
         {17,17},{15,14},{12,13},{7,13},{4,14},{2,17}},
        {{2,2},{17,2},{17,3},{9,18},{7,25}},
        {{7,13},{4,12},{2,9},{2,6},{4,3},{7,2},{12,2},{15,3},{17,6},{17,9},{15,12},{12,13},
         {7,13},{4,14},{2,17},{2,21},{4,24},{7,25},{12,25},{15,24},{17,21},{17,17},{15,14},{12,13}},
        {{3,23},{7,25},{11,25},{14,24},{16,21},{17,17},{17,6},{15,3},{12,2},{7,2},{4,3},{2,6},
         {2,10},{4,13},{7,14},{12,14},{15,13},{17,10}}
    };
    if (c == '-') { caixa(fb, x + 2, y + 12, 16, 4); return; }
    const uint8_t (*p)[2] = linhas[c - '0'];
    for (int i = 1; i < 24 && p[i][0]; ++i)
        if (p[i-1][0] != 255 && p[i][0] != 255)
            unir(fb, x + p[i-1][0], y + p[i-1][1], x + p[i][0], y + p[i][1], true);
}

static void pulso(uint8_t *fb, const visor_t *m) {
    char valor[4] = "--";
    if (valido(m->bpm) && !m->atrasado)
        snprintf(valor, sizeof valor, "%u", (unsigned)m->bpm);
    int x = (LARGURA - (largura(valor) * 4 + 10 + 17)) / 2;
    for (int i = 0; valor[i]; ++i) numero(fb, x + 24 * i, 15, valor[i]);
    x += largura(valor) * 4 + 10;
    static const uint8_t metade[] = {3,5,7,8,8,8,7,6,5,4,3,2,1,0};
    for (int y = 0; y < 14; ++y) {
        int r = metade[y];
        if (y < 3) {
            caixa(fb, x + 4 - r / 2, 16 + y, r, 1);
            caixa(fb, x + 12 - r / 2, 16 + y, r, 1);
        } else caixa(fb, x + 8 - r, 16 + y, 2 * r + 1, 1);
    }
    texto(fb, x, 35, "BPM");
    grafico(fb, m, false);
}

static void atividade(uint8_t *fb, const visor_t *m) {
    const char *const rotulos[] = {"PASSOS", "CALORIAS", "H EM PE", "AMOSTRAS"};
    const uint32_t dados[] = {m->passos, m->calorias, m->horas, m->amostras};
    static const uint8_t icones[4][9] = {
        {0x06,0x6f,0x67,0x06,0,0x0c,0xcf,0xde,0x0c},
        {0x38,0x7c,0xf8,0xdc,0x8f,0xde,0xfc,0x7a,0x38},
        {0,0x08,0x08,0xc8,0x3b,0xc8,0x08,0x08,0},
        {0,0xc0,0xc0,0,0xf8,0xf8,0,0xff,0xff}
    };
    for (int i = 0; i < 4; ++i) {
        int y = 15 + 13 * i;
        for (int x = 0; x < 9; ++x)
            for (int j = 0; j < 8; ++j)
                if (icones[i][x] & (1u << j)) ponto(fb, x + 1, y + j);
        texto(fb, 15, y, rotulos[i]);
        char valor[11] = "--";
        if (i == 3 || dados[i] != UINT32_MAX)
            snprintf(valor, sizeof valor, "%lu", (unsigned long)dados[i]);
        texto(fb, 127 - largura(valor), y, valor);
    }
}

void visor_render(uint8_t *fb, const tela_t *t) {
    memset(fb, 0, 1 + LARGURA * ALTURA / 8);
    const visor_t *m = &t->monitor;
    if (m->pagina < 1 || m->pagina > 3) {
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 16 && t->lin[y][x]; ++x)
                ssd1306_draw_char(fb, x * 8, y * 8, (uint8_t)t->lin[y][x], LARGURA, ALTURA);
        return;
    }
    topo(fb, m);
    if (m->pagina == 1) pulso(fb, m);
    else if (m->pagina == 2) grafico(fb, m, true);
    else atividade(fb, m);
}
