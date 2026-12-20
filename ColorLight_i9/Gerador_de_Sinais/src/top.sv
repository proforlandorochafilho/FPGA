// Modulo de topo: integra os blocos funcionais e as portas do LPF.
// Nenhuma logica de geracao e implementada neste arquivo.
module top #(
    parameter integer CLK_HZ = 25_000_000
) (
    input wire clk,
    output wire d50_1hz,
    output wire d50_10hz,
    output wire d50_100hz,
    output wire d50_1khz,
    output wire d50_10khz,
    output wire d25_1hz,
    output wire d25_10hz,
    output wire d25_100hz,
    output wire d25_1khz,
    output wire d25_10khz,
    output wire trigger_extra,
    output wire fase_030,
    output wire fase_045,
    output wire fase_060,
    output wire fase_090,
    output wire fase_135,
    output wire fase_180,
    output wire fase_225,
    output wire fase_270,
    output wire fase_315
);
    localparam integer CW100 = $clog2(CLK_HZ / 100);
    wire [CW100-1:0] phase_count;

    banco_frequencias #(.CLK_HZ(CLK_HZ)) u_frequencias (
        .clk(clk),
        .d50_1hz(d50_1hz),
        .d50_10hz(d50_10hz),
        .d50_1khz(d50_1khz),
        .d50_10khz(d50_10khz),
        .d25_1hz(d25_1hz),
        .d25_10hz(d25_10hz),
        .d25_100hz(d25_100hz),
        .d25_1khz(d25_1khz),
        .d25_10khz(d25_10khz)
    );

    banco_fases #(.CLK_HZ(CLK_HZ)) u_fases (
        .clk(clk),
        .phase_count(phase_count),
        .d50_100hz(d50_100hz),
        .fase_030(fase_030),
        .fase_045(fase_045),
        .fase_060(fase_060),
        .fase_090(fase_090),
        .fase_135(fase_135),
        .fase_180(fase_180),
        .fase_225(fase_225),
        .fase_270(fase_270),
        .fase_315(fase_315)
    );

    gerador_trigger #(.CLK_HZ(CLK_HZ)) u_trigger (
        .clk(clk),
        .phase_count(phase_count),
        .trigger_extra(trigger_extra)
    );
endmodule
