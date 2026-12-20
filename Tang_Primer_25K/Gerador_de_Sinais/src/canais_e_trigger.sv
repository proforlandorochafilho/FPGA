// Tang Primer 25K Dock | GW5A | tres saidas para osciloscopio
// S1 e S2 ativos em 1. Toda a logica usa o mesmo clock em E2.
`timescale 1ns/1ps
`default_nettype none

module top #(
    parameter integer DUTY_CH2 = 25,         // Edite aqui: 1 a 99 (% em nivel alto).
    parameter integer CLK_HZ   = 50_000_000, // E2 da Dock. Manter em 50 MHz.
    // J1 usa 100 Hz fixos. 100_000 ns = 100 us = 5_000 clocks a 50 MHz.
    parameter integer PULSO_J1_NS = 100_000,
    // 0: principal de 5 ms + pulso extra. 1: total alto exato de 5 ms.
    parameter integer J1_DUTY_50  = 0
) (
    input  wire i_clk,         // E2
    input  wire s1_carga_raw,  // H11
    input  wire s2_carga_raw,  // H10
    output wire o_ch1,         // K1, quadrada
    output wire o_ch2,         // J11, pulsos
    output wire led_ready,     // E8, LED interno do CH1
    output wire led_done,      // D7, LED interno do CH2
    output wire o_ch3          // J1 (J3-22), onda para Trigger Pulse Width
);
    localparam integer DB_TICKS = CLK_HZ / 50; // 20 ms
    wire passo1, passo2;

    // Apenas para simulacao. O clock de teste deve dar um numero inteiro
    // de ciclos por ponto percentual mesmo a 10 kHz.
    // synthesis translate_off
    initial begin
        if (DUTY_CH2 < 1 || DUTY_CH2 > 99)
            $fatal(1, "DUTY_CH2 deve estar entre 1 e 99");
        if (CLK_HZ < 1_000_000 || CLK_HZ % 1_000_000 != 0)
            $fatal(1, "Use um clock inteiro em MHz");
    end
    // synthesis translate_on

    botao_filtrado #(.TICKS(DB_TICKS)) s1 (
        .clk(i_clk), .bruto(s1_carga_raw), .pressionou(passo1)
    );
    botao_filtrado #(.TICKS(DB_TICKS)) s2 (
        .clk(i_clk), .bruto(s2_carga_raw), .pressionou(passo2)
    );

    canal_digital #(.HZ(CLK_HZ), .DUTY(50)) ch1 (
        .clk(i_clk), .avancar(passo1), .sinal(o_ch1)
    );
    canal_digital #(.HZ(CLK_HZ), .DUTY(DUTY_CH2)) ch2 (
        .clk(i_clk), .avancar(passo2), .sinal(o_ch2)
    );

    // O contador de J1 parte junto com K1 e J11. S1 e S2 nao o alteram.
    canal_trigger_j1 #(
        .HZ(CLK_HZ), .PULSO_NS(PULSO_J1_NS), .COMPENSAR(J1_DUTY_50)
    ) ch3 (
        .clk(i_clk), .sinal(o_ch3)
    );

    // Blink independente, ativo em 1. Cada LED acende no tempo alto do
    // respectivo canal. Sem divisor de frequencia ou inversao adicional.
    // No Gowin, habilite READY e DONE como IOs regulares.
    assign led_ready = o_ch1;
    assign led_done  = o_ch2;
endmodule

// Dois registradores de sincronizacao. Para mudar o estado aceito,
// a entrada precisa permanecer no novo nivel por TICKS amostras seguidas.
// A soltura tambem e filtrada. Segurar o botao nao repete o comando.
module botao_filtrado #(
    parameter integer TICKS = 1_000_000
) (
    input wire clk,
    input wire bruto,
    output logic pressionou
);
    localparam integer N = (TICKS > 1) ? $clog2(TICKS) : 1;
    localparam [N-1:0] LIMITE = N'(TICKS - 1);
    (* syn_preserve = 1, async_reg = "true" *) logic meta;
    (* syn_preserve = 1, async_reg = "true" *) logic sinc;
    logic estavel;
    logic [N-1:0] conta;

    // Estado inicial carregado pela configuracao do FPGA, sem botao de reset.
    initial begin
        meta = 1'b0;
        sinc = 1'b0;
        estavel = 1'b0;
        conta = '0;
        pressionou = 1'b0;
    end

    always @(posedge clk) begin
        meta <= bruto;
        sinc <= meta;
        pressionou <= 1'b0;
        if (sinc == estavel) begin
            conta <= '0;
        end else if (conta == LIMITE) begin
            conta <= '0;
            estavel <= sinc;
            pressionou <= sinc;  // 1 somente na transicao para pressionado
        end else begin
            conta <= conta + 1'b1;
        end
    end
endmodule

// Cada instancia tem indice de frequencia, fase e saida registrados proprios.
// Os divisores e as larguras sao constantes de elaboracao, nao clocks derivados.
module canal_digital #(
    parameter integer HZ   = 50_000_000,
    parameter integer DUTY = 50
) (
    input  wire clk,
    input  wire avancar,
    output logic sinal
);
    localparam integer W = $clog2(HZ + 1);
    localparam integer P0 = HZ;          //      1 Hz
    localparam integer P1 = HZ / 10;     //     10 Hz
    localparam integer P2 = HZ / 100;    //    100 Hz
    localparam integer P3 = HZ / 1000;   //  1 000 Hz
    localparam integer P4 = HZ / 10000;  // 10 000 Hz

    logic [2:0] pedida, ativa;
    logic [W-1:0] fase, ultimo, alto;
    wire [2:0] seguinte = (pedida == 3'd4) ? 3'd0 : pedida + 3'd1;
    wire [2:0] nova = avancar ? seguinte : pedida;

    initial begin
        pedida = 3'd0;
        ativa = 3'd0;
        fase = '0;
        sinal = 1'b0;
    end

    // Dividir por 100 primeiro evita estouro com duty de ate 99%.
    // A 50 MHz, ate o menor periodo (5000 clocks) e multiplo de 100.
    always @* begin
        case (ativa)
            3'd1: begin ultimo = W'(P1-1); alto = W'((P1/100)*DUTY); end
            3'd2: begin ultimo = W'(P2-1); alto = W'((P2/100)*DUTY); end
            3'd3: begin ultimo = W'(P3-1); alto = W'((P3/100)*DUTY); end
            3'd4: begin ultimo = W'(P4-1); alto = W'((P4/100)*DUTY); end
            default: begin ultimo = W'(P0-1); alto = W'((P0/100)*DUTY); end
        endcase
    end

    // Comeca em nivel alto no primeiro clock. O periodo ja em andamento
    // termina normalmente. Varios toques no mesmo periodo acumulam passos.
    // Se o toque coincidir com a ultima contagem, ja vale no proximo ciclo.
    always @(posedge clk) begin
        pedida <= nova;
        sinal <= (fase < alto);
        if (fase == ultimo) begin
            fase <= '0;
            ativa <= nova;
        end else begin
            fase <= fase + 1'b1;
        end
    end
endmodule

// Saida dedicada ao disparo por largura de pulso. Usa apenas o clock E2.
// Fase em clocks, limite final exclusivo. Em 50 MHz, cada ciclo dura 20 ns.
// Padrao: alto [0,250000) e [372500,377500) em 500000 ciclos.
// A saida registrada evita que as transicoes do contador aparecam no pino.
module canal_trigger_j1 #(
    parameter integer HZ        = 50_000_000,
    parameter integer PULSO_NS  = 100_000,
    parameter integer COMPENSAR = 0
) (
    input  wire clk,
    output logic sinal
);
    localparam integer TICK_NS = 1_000_000_000 / HZ;
    localparam integer PERIODO = HZ / 100;
    localparam integer EXTRA   = PULSO_NS / TICK_NS;
    localparam integer ALTO    = PERIODO / 2 - (COMPENSAR ? EXTRA : 0);
    // Reparte o tempo baixo igualmente antes e depois do pulso extra.
    // Se o numero de clocks for impar, o ultimo intervalo ganha um clock.
    localparam integer INICIO  = ALTO + (PERIODO - ALTO - EXTRA) / 2;
    localparam integer FIM     = INICIO + EXTRA;
    localparam integer N       = $clog2(PERIODO);
    localparam [N-1:0] ULTIMO  = N'(PERIODO-1);
    localparam [N-1:0] PRINC   = N'(ALTO);
    localparam [N-1:0] DE      = N'(INICIO);
    localparam [N-1:0] ATE     = N'(FIM);
    logic [N-1:0] fase;

    // synthesis translate_off
    initial begin
        if ((1_000_000_000 % HZ) != 0 || (HZ % 200) != 0)
            $fatal(1, "J1: clock incompativel com a resolucao em ns");
        if (PULSO_NS < TICK_NS || PULSO_NS > 1_000_000 ||
            (PULSO_NS % TICK_NS) != 0)
            $fatal(1, "J1: pulso de 1 tick a 1 ms, multiplo do tick");
        if (COMPENSAR != 0 && COMPENSAR != 1)
            $fatal(1, "J1_DUTY_50 deve ser 0 ou 1");
    end
    // synthesis translate_on

    initial begin
        fase  = '0;
        sinal = 1'b0;
    end

    always @(posedge clk) begin
        sinal <= (fase < PRINC) || ((fase >= DE) && (fase < ATE));
        if (fase == ULTIMO)
            fase <= '0;
        else
            fase <= fase + 1'b1;
    end
endmodule

`default_nettype wire
