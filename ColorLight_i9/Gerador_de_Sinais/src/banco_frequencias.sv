// Nove sinais digitais com contadores independentes.
// A decima forma (100 Hz / 50%) e a referencia do banco de fases.
module banco_frequencias #(
    parameter integer CLK_HZ = 25_000_000
) (
    input wire clk,
    output wire d50_1hz,
    output wire d50_10hz,
    output wire d50_1khz,
    output wire d50_10khz,
    output wire d25_1hz,
    output wire d25_10hz,
    output wire d25_100hz,
    output wire d25_1khz,
    output wire d25_10khz
);
    duty_wave #(.PERIOD(CLK_HZ/1), .HIGH_CYCLES((CLK_HZ/1)/2)) inst_d50_1hz (.clk(clk), .sig(d50_1hz));
    duty_wave #(.PERIOD(CLK_HZ/10), .HIGH_CYCLES((CLK_HZ/10)/2)) inst_d50_10hz (.clk(clk), .sig(d50_10hz));
    duty_wave #(.PERIOD(CLK_HZ/1000), .HIGH_CYCLES((CLK_HZ/1000)/2)) inst_d50_1khz (.clk(clk), .sig(d50_1khz));
    duty_wave #(.PERIOD(CLK_HZ/10000), .HIGH_CYCLES((CLK_HZ/10000)/2)) inst_d50_10khz (.clk(clk), .sig(d50_10khz));
    duty_wave #(.PERIOD(CLK_HZ/1), .HIGH_CYCLES((CLK_HZ/1)/4)) inst_d25_1hz (.clk(clk), .sig(d25_1hz));
    duty_wave #(.PERIOD(CLK_HZ/10), .HIGH_CYCLES((CLK_HZ/10)/4)) inst_d25_10hz (.clk(clk), .sig(d25_10hz));
    duty_wave #(.PERIOD(CLK_HZ/100), .HIGH_CYCLES((CLK_HZ/100)/4)) inst_d25_100hz (.clk(clk), .sig(d25_100hz));
    duty_wave #(.PERIOD(CLK_HZ/1000), .HIGH_CYCLES((CLK_HZ/1000)/4)) inst_d25_1khz (.clk(clk), .sig(d25_1khz));
    duty_wave #(.PERIOD(CLK_HZ/10000), .HIGH_CYCLES((CLK_HZ/10000)/4)) inst_d25_10khz (.clk(clk), .sig(d25_10khz));
endmodule
