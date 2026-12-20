// Onda de 100 Hz com pulso adicional de 100 us.
// A entrada de contagem e a referencia comum do banco de fases.
module gerador_trigger #(
    parameter integer CLK_HZ = 25_000_000,
    parameter integer P100 = CLK_HZ / 100,
    parameter integer CW100 = $clog2(P100)
) (
    input wire clk,
    input wire [CW100-1:0] phase_count,
    output wire trigger_extra
);
    localparam integer PULSE_START = (P100 * 745) / 1000;
    localparam integer PULSE_WIDTH = CLK_HZ / 10000;
    reg trigger_reg = 1'b0;
    always @(posedge clk) begin
        trigger_reg <= (phase_count < P100/2) ||
                       ((phase_count >= PULSE_START) &&
                        (phase_count < PULSE_START + PULSE_WIDTH));
    end
    assign trigger_extra = trigger_reg;
endmodule
