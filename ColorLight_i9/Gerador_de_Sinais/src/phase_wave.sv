// Fase positiva neste projeto significa atraso; arredondamento ao tick mais proximo.
module phase_wave #(
    parameter integer PERIOD=250000,
    parameter integer DEG=0,
    parameter integer CW=$clog2(PERIOD)
) (input wire clk, input wire [CW-1:0] count, output reg sig=1'b0);
    localparam integer START=(PERIOD*DEG+180)/360;
    localparam integer STOP=START+PERIOD/2;
    // Registro de saida evita pulsos transitorios de comparadores combinacionais.
    generate if (STOP <= PERIOD) begin : g_no_wrap
        always @(posedge clk) sig <= (count >= START) && (count < STOP);
    end else begin : g_wrap
        always @(posedge clk) sig <= (count >= START) || (count < STOP-PERIOD);
    end endgenerate
endmodule
