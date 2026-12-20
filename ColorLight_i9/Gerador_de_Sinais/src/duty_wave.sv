// Contador independente para cada uma das demais formas de onda.
module duty_wave #(
    parameter integer PERIOD=25000,
    parameter integer HIGH_CYCLES=PERIOD/2,
    parameter integer CW=$clog2(PERIOD)
) (input wire clk, output reg sig=1'b0);
    reg [CW-1:0] count=0;
    always @(posedge clk) begin
        sig <= (count < HIGH_CYCLES);
        if (count == PERIOD-1) count <= 0;
        else count <= count + 1'b1;
    end
endmodule
