// Teste independente dos pinos. Clock de 50 MHz, 20 ns por ciclo.
// O teste compara as saidas com os dez atrasos previstos, sem ler contadores internos.
`timescale 1ns/1ps
`default_nettype none
module tb_fases;
    logic clk = 0;
    always #10 clk = ~clk;
    logic s1 = 0, s2 = 0;
    wire [9:0] f;
    wire c1,c2,c3,ready,done;
    wire r1,r2,r3,rr,rd;
    top_fases dut (
        .i_clk(clk), .s1_carga_raw(s1), .s2_carga_raw(s2),
        .o_ch1(c1), .o_ch2(c2), .o_ch3(c3), .led_ready(ready), .led_done(done),
        .o_f000(f[0]), .o_f030(f[1]), .o_f045(f[2]), .o_f060(f[3]), .o_f090(f[4]),
        .o_f135(f[5]), .o_f180(f[6]), .o_f225(f[7]), .o_f270(f[8]), .o_f315(f[9])
    );
    top referencia (
        .i_clk(clk), .s1_carga_raw(s1), .s2_carga_raw(s2),
        .o_ch1(r1), .o_ch2(r2), .o_ch3(r3), .led_ready(rr), .led_done(rd)
    );
    localparam integer P = 500000;
    integer atraso[0:9], subidas[0:9], altas[0:9];
    integer t, k, pos;
    logic [9:0] prev;
    logic esperado;
    initial begin
        atraso[0]=0;      atraso[1]=41667;  atraso[2]=62500;  atraso[3]=83333;
        atraso[4]=125000; atraso[5]=187500; atraso[6]=250000; atraso[7]=312500;
        atraso[8]=375000; atraso[9]=437500;
        prev='0;
        for (k=0; k<10; k=k+1) begin
            subidas[k]=0;
            altas[k]=0;
        end
`ifdef GRAVAR_VCD
        $dumpfile("build/fases.vcd");
        $dumpvars(0, f,c1,c2,c3,ready,done,s1,s2);
`endif
        #1;
        if(f !== 10'b0) $fatal(1,"Saida ativa antes do primeiro clock");
        for (t=0; t<5*P; t=t+1) begin
            @(negedge clk);
            if ({c1,c2,c3,ready,done} !== {r1,r2,r3,rr,rd})
                $fatal(1,"Divergencia do top original em %0d",t);
            pos=t%P;
            if(c3 !== (pos<250000 || (pos>=372500 && pos<377500)))
                $fatal(1,"Pulso original de J1 incorreto em %0d",t);
            for (k=0; k<10; k=k+1) begin
                esperado=(t>=atraso[k]) && (((t-atraso[k])%P)<250000);
                if (f[k] !== esperado)
                    $fatal(1,"Erro f[%0d] no tick %0d",k,t);
                if (!prev[k] && f[k]) begin
                    if (t!=atraso[k]+P*subidas[k])
                        $fatal(1,"Borda fora do instante previsto");
                    subidas[k]=subidas[k]+1;
                end
                if (t>=P && f[k]) altas[k]=altas[k]+1;
            end
            prev=f;
            // Entradas distintas durante a medicao, inclusive comandos longos.
            s1 = (t>=2000 && t<1202000);
            s2 = (t>=600000 && t<2000000);
        end
        for (k=0;k<10;k=k+1) begin
            if(subidas[k]!=5 || altas[k]!=1000000) $fatal(1,"Contagem incorreta");
            $display("f[%0d] | atraso %0d clocks | %0d ns | %0d subidas | 50%%",
                     k,atraso[k],20*atraso[k],subidas[k]);
        end
        $display("PASS | 50 MHz | 2500000 clocks | 10 fases a 100 Hz | canais, LEDs e pulso de J1");
        $finish;
    end
endmodule
`default_nettype wire
