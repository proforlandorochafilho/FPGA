// Teste no computador. Compilar este arquivo junto com src/filtros.c.
// O roteiro em testes/README.md usa os parâmetros originais da interface.
#include <assert.h>
#include <stdio.h>
#include "filtros.h"

#ifdef NDEBUG
#error "Este teste requer assert ativo. Compile sem -DNDEBUG."
#endif

static void testar_rebote(void) {
    filtro_botao_t a = {0};
    // Pressão curta, retorno ao repouso e nova pressão.
    assert(!botao_mudou(&a, true, 5));
    assert(!botao_mudou(&a, false, 10));
    assert(!botao_mudou(&a, true, 15));
    assert(!botao_mudou(&a, true, 20));
    assert(!botao_mudou(&a, true, 25));
    assert(botao_mudou(&a, true, 30) && a.pressionado);

    // Manter pressionado não deve produzir outra comutação.
    assert(!botao_mudou(&a, true, 1000));
    assert(!botao_mudou(&a, false, 1015));
    assert(botao_mudou(&a, false, 1020) && !a.pressionado);
    assert(botao_mudou(&a, true, 1040) && a.pressionado);
}

static void testar_contador(void) {
    // Mesmo quando o contador de 32 bits recomeça em zero, 19 < 20.
    filtro_botao_t b = {false, UINT32_MAX - 9u};
    assert(!botao_mudou(&b, true, 9));
    assert(botao_mudou(&b, true, 10));
}

static void testar_histerese(void) {
    regiao_t x = CENTRO, y = CENTRO;
    assert(!eixo_entrou_em_extremo(&x, 3799));
    assert(eixo_entrou_em_extremo(&x, 3800) && x == MAXIMO);
    assert(!eixo_entrou_em_extremo(&x, 3600) && x == MAXIMO);
    assert(!eixo_entrou_em_extremo(&x, 4095));
    assert(!eixo_entrou_em_extremo(&x, 3599) && x == CENTRO);
    assert(eixo_entrou_em_extremo(&x, 3800));
    assert(!eixo_entrou_em_extremo(&y, 301));
    assert(eixo_entrou_em_extremo(&y, 300) && y == MINIMO);
    assert(!eixo_entrou_em_extremo(&y, 500) && y == MINIMO);
    assert(!eixo_entrou_em_extremo(&y, 0));
    assert(!eixo_entrou_em_extremo(&y, 501) && y == CENTRO);
    assert(eixo_entrou_em_extremo(&y, 300));
    assert(x == MAXIMO && y == MINIMO);
    assert(eixo_entrou_em_extremo(&x, 0) && x == MINIMO);
    assert(eixo_entrou_em_extremo(&y, 4095) && y == MAXIMO);
}

static void testar_faixa_adc(void) {
    // Varredura das 4096 contagens a partir de cada região inicial.
    for (unsigned valor = 0; valor < 4096; ++valor) {
        regiao_t inicio = CENTRO, alto = MAXIMO, baixo = MINIMO;
        assert(eixo_entrou_em_extremo(&inicio, valor) == (valor <= 300 || valor >= 3800));
        assert(eixo_entrou_em_extremo(&alto, valor) == (valor <= 300));
        assert(eixo_entrou_em_extremo(&baixo, valor) == (valor >= 3800));
        assert(alto == (valor <= 300 ? MINIMO : valor >= 3600 ? MAXIMO : CENTRO));
        assert(baixo == (valor >= 3800 ? MAXIMO : valor <= 500 ? MINIMO : CENTRO));
    }
}

int main(void) {
    testar_rebote();
    testar_contador();
    testar_histerese();
    testar_faixa_adc();
    puts("OK | Botoes, contador e 12.288 casos de ADC.");
    return 0;
}
