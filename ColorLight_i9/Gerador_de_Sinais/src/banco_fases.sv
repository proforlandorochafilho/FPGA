// Banco coerente de dez formas de onda de 100 Hz, duty cycle de 50%.
// O contador de fase e compartilhado com gerador_trigger.
module banco_fases #(
    parameter integer CLK_HZ = 25_000_000,
    parameter integer P100 = CLK_HZ / 100,
    parameter integer CW100 = $clog2(P100)
) (
    input wire clk,
    output wire [CW100-1:0] phase_count,
    output wire d50_100hz,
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
    reg [CW100-1:0] count_q = 0;
    always @(posedge clk) begin
        if (count_q == P100-1) count_q <= 0;
        else count_q <= count_q + 1'b1;
    end
    assign phase_count = count_q;

    phase_wave #(.PERIOD(P100), .DEG(0)) phase_ref (.clk(clk), .count(phase_count), .sig(d50_100hz));
    phase_wave #(.PERIOD(P100), .DEG(30)) inst_fase_030 (.clk(clk), .count(phase_count), .sig(fase_030));
    phase_wave #(.PERIOD(P100), .DEG(45)) inst_fase_045 (.clk(clk), .count(phase_count), .sig(fase_045));
    phase_wave #(.PERIOD(P100), .DEG(60)) inst_fase_060 (.clk(clk), .count(phase_count), .sig(fase_060));
    phase_wave #(.PERIOD(P100), .DEG(90)) inst_fase_090 (.clk(clk), .count(phase_count), .sig(fase_090));
    phase_wave #(.PERIOD(P100), .DEG(135)) inst_fase_135 (.clk(clk), .count(phase_count), .sig(fase_135));
    phase_wave #(.PERIOD(P100), .DEG(180)) inst_fase_180 (.clk(clk), .count(phase_count), .sig(fase_180));
    phase_wave #(.PERIOD(P100), .DEG(225)) inst_fase_225 (.clk(clk), .count(phase_count), .sig(fase_225));
    phase_wave #(.PERIOD(P100), .DEG(270)) inst_fase_270 (.clk(clk), .count(phase_count), .sig(fase_270));
    phase_wave #(.PERIOD(P100), .DEG(315)) inst_fase_315 (.clk(clk), .count(phase_count), .sig(fase_315));
endmodule
