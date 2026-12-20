// Dez ondas quadradas simultaneas, cada uma em um pino independente.
// Um periodo comum e dez pares de instantes de subida/descida constantes.
// 50 MHz: 500000 clocks por periodo, 250000 clocks por nivel, 20 ns por tick.
`timescale 1ns/1ps
`default_nettype none
module fases_100hz #(
    parameter integer CLK_HZ = 50_000_000
) (
    input  wire clk,
    output wire [9:0] q
);
    localparam integer PERIODO = CLK_HZ / 100;
    localparam integer METADE  = PERIODO / 2;
    localparam integer W       = $clog2(PERIODO);
    localparam [W-1:0] ULTIMO  = W'(PERIODO-1);
    logic [W-1:0] pos;

    // synthesis translate_off
    initial begin
        if (CLK_HZ < 1_000_000 || CLK_HZ % 200 != 0)
            $fatal(1, "Use um clock >= 1 MHz multiplo de 200 Hz");
    end
    // synthesis translate_on

    // Mesma convencao de inicializacao do top original. Nao ha clock derivado.
    initial pos = '0;
    always @(posedge clk) begin
        if (pos == ULTIMO)
            pos <= '0;
        else
            pos <= pos + 1'b1;
    end

    function automatic integer graus(input integer indice);
        case (indice)
            0: graus =   0;
            1: graus =  30;
            2: graus =  45;
            3: graus =  60;
            4: graus =  90;
            5: graus = 135;
            6: graus = 180;
            7: graus = 225;
            8: graus = 270;
            9: graus = 315;
            default: graus = 0;
        endcase
    endfunction

    genvar k;
    generate
        for (k = 0; k < 10; k = k + 1) begin : canal
            // Operacoes constantes em elaboracao, arredondamento ao tick mais proximo.
            // O numerador de 64 bits evita overflow com clocks mais altos.
            localparam integer ATRASO = 32'((64'(PERIODO) * graus(k) + 180) / 360);
            localparam [W-1:0] SUBIDA  = W'(ATRASO);
            localparam [W-1:0] DESCIDA = W'((ATRASO + METADE) % PERIODO);
            logic nivel;
            // Espera a primeira subida programada, inclusive para 225, 270 e 315.
            // Isso evita criar um pulso alto truncado na configuracao da placa.
            initial nivel = 1'b0;
            always @(posedge clk) begin
                if (pos == SUBIDA)
                    nivel <= 1'b1;
                else if (pos == DESCIDA)
                    nivel <= 1'b0;
            end
            assign q[k] = nivel;
        end
    endgenerate
endmodule
`default_nettype wire
