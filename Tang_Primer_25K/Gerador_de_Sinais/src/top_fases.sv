// Tang Primer 25K Dock. Selecionar top_fases como modulo principal.
// O bloco dos canais com botoes e do pulso de trigger esta em canais_e_trigger.sv.
// Para ajustar os parametros da placa, use as definicoes de top_fases abaixo.
`timescale 1ns/1ps
`default_nettype none
module top_fases #(
    parameter integer DUTY_CH2   = 25,
    parameter integer CLK_HZ     = 50_000_000,
    parameter integer PULSO_J1_NS = 100_000,
    parameter integer J1_DUTY_50 = 0
) (
    input  wire i_clk,
    input  wire s1_carga_raw,
    input  wire s2_carga_raw,
    output wire o_ch1, o_ch2, o_ch3,
    output wire led_ready, led_done,
    // Os sufixos indicam atrasos em graus em relacao a o_f000.
    output wire o_f000, o_f030, o_f045, o_f060, o_f090,
    output wire o_f135, o_f180, o_f225, o_f270, o_f315
);
    // S1 e S2 controlam apenas K1 e J11. O pulso em J1 tem frequencia fixa.
    top #(
        .DUTY_CH2(DUTY_CH2), .CLK_HZ(CLK_HZ),
        .PULSO_J1_NS(PULSO_J1_NS), .J1_DUTY_50(J1_DUTY_50)
    ) original (
        .i_clk(i_clk), .s1_carga_raw(s1_carga_raw), .s2_carga_raw(s2_carga_raw),
        .o_ch1(o_ch1), .o_ch2(o_ch2), .o_ch3(o_ch3),
        .led_ready(led_ready), .led_done(led_done)
    );

    // O unico sinal compartilhado pelos dois blocos e o clock da placa.
    fases_100hz #(.CLK_HZ(CLK_HZ)) fases (
        .clk(i_clk),
        .q({o_f315, o_f270, o_f225, o_f180, o_f135,
            o_f090, o_f060, o_f045, o_f030, o_f000})
    );
endmodule
`default_nettype wire
