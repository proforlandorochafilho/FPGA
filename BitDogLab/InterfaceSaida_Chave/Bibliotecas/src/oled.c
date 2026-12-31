#include "oled.h"

#include <stddef.h>
#include <string.h>

#include "hardware/gpio.h"
#include "hardware/i2c.h"

// A BitDogLab liga o SSD1306 ao segundo controlador I2C do RP2040.
enum {
    PINO_SDA = 14, PINO_SCL = 15, ENDERECO = 0x3C,
    FREQUENCIA_HZ = 400000,
    // São cerca de 23 ms para 1025 bytes, incluindo o ACK de cada byte.
    LIMITE_US = 50000,
    COLUNAS = 128, PAGINAS = 8, LARGURA_LETRA = 8
};

// Uma página do SSD1306 reúne oito linhas de pixels. Cada letra ocupa
// oito colunas nessa página. Conservamos os desenhos da fonte original.
static const struct {
    char letra;
    uint8_t colunas[LARGURA_LETRA];
} fonte[] = {
    {'0', {0x3e, 0x41, 0x41, 0x49, 0x41, 0x41, 0x3e, 0x00}},
    {'1', {0x00, 0x00, 0x42, 0x7f, 0x40, 0x00, 0x00, 0x00}},
    {'2', {0x30, 0x49, 0x49, 0x49, 0x49, 0x46, 0x00, 0x00}},
    {'3', {0x00, 0x00, 0x49, 0x49, 0x49, 0x49, 0x36, 0x00}},
    {'4', {0x00, 0x3f, 0x20, 0x20, 0x78, 0x20, 0x20, 0x00}},
    {'5', {0x4f, 0x49, 0x49, 0x49, 0x49, 0x30, 0x00, 0x00}},
    {'6', {0x3f, 0x48, 0x48, 0x48, 0x48, 0x48, 0x30, 0x00}},
    {'7', {0x01, 0x01, 0x01, 0x61, 0x31, 0x0d, 0x03, 0x00}},
    {':', {0x00, 0x00, 0x00, 0x6C, 0x6C, 0x00, 0x00, 0x00}},
    {'C', {0x7e, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x00}},
    {'E', {0x7f, 0x49, 0x49, 0x49, 0x49, 0x49, 0x49, 0x00}},
    {'I', {0x00, 0x00, 0x00, 0x7f, 0x00, 0x00, 0x00, 0x00}},
    {'L', {0x7f, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x00}},
    {'N', {0x7f, 0x02, 0x04, 0x08, 0x10, 0x20, 0x7f, 0x00}},
    {'O', {0x3e, 0x41, 0x41, 0x41, 0x41, 0x41, 0x3e, 0x00}},
    {'S', {0x46, 0x49, 0x49, 0x49, 0x49, 0x30, 0x00, 0x00}},
    {'a', {0x00, 0x20, 0x54, 0x54, 0x54, 0x78, 0x00, 0x00}},
    {'e', {0x00, 0x38, 0x54, 0x54, 0x54, 0x18, 0x00, 0x00}},
    {'h', {0x00, 0x7f, 0x08, 0x04, 0x04, 0x78, 0x00, 0x00}},
    {'v', {0x00, 0x1c, 0x20, 0x40, 0x20, 0x1c, 0x00, 0x00}},
};

// O byte inicial 0x40 identifica os dados de imagem. Os 1024 bytes
// seguintes guardam os pixels. A tela ocupa memória estática, fora da pilha.
static uint8_t quadro[1 + PAGINAS * COLUNAS] = {0x40};

static bool enviar(const uint8_t *dados, size_t tamanho) {
    int enviados = i2c_write_timeout_us(i2c1, ENDERECO, dados, tamanho, false, LIMITE_US);
    return enviados == (int)tamanho;
}

bool oled_inicializar(void) {
    i2c_init(i2c1, FREQUENCIA_HZ);
    gpio_set_function(PINO_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PINO_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PINO_SDA);
    gpio_pull_up(PINO_SCL);

    static const uint8_t inicio[] = {
        0x00,             // Até o fim da transmissão, interpretar comandos.
        0xAE,             // Desligar o painel durante a configuração.
        0x20, 0x00,       // Endereçamento horizontal.
        0x40, 0xA1, 0xC8, // Linha inicial e orientação do módulo.
        0xDA, 0x12,       // Disposição das linhas para a tela de 128 x 64.
        0x81, 0x7F,       // Contraste.
        0xA4, 0xA6,       // Exibir a memória sem inverter os pixels.
        0xD5, 0x80,       // Relógio interno do painel.
        0x8D, 0x14, 0xAF  // Habilitar a bomba de carga e ligar o painel.
    };
    return enviar(inicio, sizeof inicio);
}

static void escrever_linha(unsigned pagina, const char *texto) {
    uint8_t *linha = &quadro[1 + pagina * COLUNAS];
    for (unsigned i = 0; i < COLUNAS / LARGURA_LETRA && texto[i]; ++i) {
        // Espaços ficam em branco porque cada quadro começa limpo.
        for (size_t j = 0; j < sizeof fonte / sizeof fonte[0]; ++j) {
            if (texto[i] == fonte[j].letra) {
                memcpy(&linha[i * LARGURA_LETRA], fonte[j].colunas, LARGURA_LETRA);
                break;
            }
        }
    }
}

bool oled_mostrar_chaves(uint8_t estados) {
    memset(&quadro[1], 0, sizeof quadro - 1);
    escrever_linha(0, "SELECIONE");
    for (unsigned chave = 1; chave <= 7; ++chave) {
        char texto[] = "Chave 1: 0";
        texto[6] = (char)('0' + chave);
        texto[9] = (estados & (1u << (chave - 1))) ? '1' : '0';
        escrever_linha(chave, texto);
    }

    // Reposicionar o cursor também permite reenviar um quadro incompleto.
    static const uint8_t janela[] = {
        0x00, 0x21, 0, COLUNAS - 1, 0x22, 0, PAGINAS - 1
    };
    return enviar(janela, sizeof janela) && enviar(quadro, sizeof quadro);
}
