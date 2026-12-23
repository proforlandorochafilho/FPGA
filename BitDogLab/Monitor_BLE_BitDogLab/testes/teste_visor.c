/* Ensaios determinísticos de pixels, sem importar SDK, BLE ou dados de usuário. */
#include "painel.h"
#include "ssd1306_text.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { BYTES = 1025 };

static int aceso(const uint8_t *p, int x, int y) {
    return (p[1 + 128 * (y / 8) + x] >> (y % 8)) & 1;
}

static int pixels(const uint8_t *p, int x, int y, int w, int h) {
    int soma = 0;
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i) soma += aceso(p, i, j);
    return soma;
}

static void legado(void) {
    tela_t t = {.lin = {"V17 SMP HCI OK", "MONITOR", "", "PS 100%", "", "", "", "JOY NOVA BUSCA"}};
    uint8_t p[BYTES], ref[BYTES] = {0};
    for (int i = 0; i < 8; ++i) ssd1306_draw_string(ref, 0, 8*i, t.lin[i], 128, 64);
    visor_render(p, &t);
    assert(!memcmp(p, ref, BYTES));
}

static void pulso(void) {
    tela_t t = {.monitor = {.pagina=1, .ativo=true, .bat=100, .bpm=101,
                            .historico={81,0,101}, .n=3, .amostras=3}};
    uint8_t p[BYTES], q[BYTES];
    visor_render(p, &t);
    assert(pixels(p, 115, 3, 9, 3) == 27);
    assert(pixels(p, 18, 15, 68, 28) > 350);
    assert(!pixels(p, 6, 47, 117, 16)); /* Não unir dois pulsos separados por ND. */
    t.monitor.atrasado = true;
    visor_render(p, &t);
    t.monitor.bpm = 0;
    visor_render(q, &t);
    assert(!memcmp(p, q, BYTES));
    t.monitor.atrasado = false;
    t.monitor.bat = 255;
    visor_render(p, &t);
    t.monitor.bpm = 255;
    visor_render(q, &t);
    assert(!memcmp(p, q, BYTES));
    assert(!pixels(p, 115, 3, 9, 3));
    t.monitor.ativo = false;
    visor_render(p, &t);
    assert(memcmp(p, q, 128));
}

static void historico(void) {
    tela_t t = {.monitor = {.pagina=2, .ativo=true, .bat=80,
                            .historico={1,0,254}, .n=3, .amostras=3}};
    uint8_t p[BYTES], q[BYTES];
    visor_render(p, &t);
    assert(aceso(p, 2, 39) && aceso(p, 125, 15));
    assert(!pixels(p, 6, 13, 117, 28));
    /* A média dos dois válidos é 127,5. Deve ser arredondada para 128. */
    t.monitor.n = 1;
    t.monitor.historico[0] = 128;
    visor_render(q, &t);
    assert(aceso(q, 64, 27));
    for (int i=48; i<=78; ++i)
        for (int j=56; j<=62; ++j) assert(aceso(p, i, j) == aceso(q, i, j));
    t.monitor.n = 48;
    memset(t.monitor.historico, 100, 48);
    visor_render(p, &t);
    assert(pixels(p, 2, 27, 124, 1) == 124);
    t.monitor.n = 255;
    visor_render(q, &t);
    assert(!memcmp(p, q, BYTES)); /* Limite da janela. */
}

static void atividade(void) {
    tela_t t = {.monitor = {.pagina=3, .ativo=true, .bat=0,
        .passos=UINT32_MAX, .calorias=UINT32_MAX, .horas=UINT32_MAX}};
    uint8_t p[BYTES];
    visor_render(p, &t);
    for (int i=0; i<3; ++i) assert(pixels(p, 116, 15 + 13*i, 11, 7) == 10);
    assert(pixels(p, 116, 54, 11, 7) > 10); /* Zero é diferente de ausente. */
    t.monitor.passos = t.monitor.calorias = t.monitor.horas = UINT32_MAX-1;
    t.monitor.amostras = UINT32_MAX;
    visor_render(p, &t);
    for (int i=0; i<4; ++i) {
        int y = 15 + 13*i;
        assert(!pixels(p, 62, y, 6, 7));
        assert(pixels(p, 68, y, 5, 7));
        assert(pixels(p, 122, y, 5, 7));
    }
}

static void extremos(void) {
    uint8_t p[BYTES + 2] = {171,0};
    p[BYTES + 1] = 183;
    for (unsigned i=0; i<256; ++i) {
        tela_t t = {.monitor = {.ativo=(i&1)!=0, .parando=(i&2)!=0, .bat=i, .bpm=i,
                               .amostras=i, .n=i}};
        for (int j=0; j<48; ++j) t.monitor.historico[j] = (uint8_t)(i + 197*j);
        for (int pagina=1; pagina<=3; ++pagina) {
            t.monitor.pagina = pagina;
            visor_render(p+1, &t);
            assert(p[0] == 171 && p[1] == 0 && p[BYTES + 1] == 183);
        }
    }
}
int main(void) {
    legado();
    pulso();
    historico();
    atividade();
    extremos();
    puts("OK - OLED em texto e em 3 paginas, media, lacunas, atraso e limites do framebuffer.");
    return 0;
}
