// Regressao das 25 combinacoes de S1 e S2 com a opcao -DEXTENSO.
// Teste das portas externas. Nao incluir no projeto de sintese.
// 1 MHz acelera o teste mantendo inteiros periodo e duty em todas as faixas.
// Para usar o clock nominal de hardware, compile com -DREAL_50M.
`timescale 1ns/1ps
`default_nettype none
module tb_regressao;
`ifdef REAL_50M
    localparam integer HZ = 50_000_000;
`else
    localparam integer HZ = 1_000_000;
`endif
    localparam integer MS = HZ/1000;
    localparam integer HALF_NS = 500_000_000/HZ;
    logic clk = 0;
    logic [1:0] botoes = 0;
    wire [1:0] saidas;
    wire ch3;
    integer pos_j1;
    // Aceleracao: 1 MHz conserva o pulso padrao de 100 us.
    // Este teste usa os valores padrao de J1 e os compara com os instantes previstos.
    wire [1:0] leds; // bit 0 = READY, bit 1 = DONE
    wire [9:0] f;
    wire [4:0] original;
    top #(
`ifdef TEST_DUTY
        .DUTY_CH2(`TEST_DUTY),
`endif
        .CLK_HZ(HZ)
    ) referencia (
        .i_clk(clk), .s1_carga_raw(botoes[0]), .s2_carga_raw(botoes[1]),
        .o_ch1(original[0]), .o_ch2(original[1]), .o_ch3(original[2]),
        .led_ready(original[3]), .led_done(original[4])
    );
    top_fases #(
`ifdef TEST_DUTY
        .DUTY_CH2(`TEST_DUTY),
`endif
        .PULSO_J1_NS(100_000), .J1_DUTY_50(0), .CLK_HZ(HZ)
    ) dut (
        .i_clk(clk), .s1_carga_raw(botoes[0]), .s2_carga_raw(botoes[1]),
        .o_ch1(saidas[0]), .o_ch2(saidas[1]), .o_ch3(ch3),
        .led_ready(leds[0]), .led_done(leds[1]),
        .o_f000(f[0]), .o_f030(f[1]), .o_f045(f[2]), .o_f060(f[3]), .o_f090(f[4]),
        .o_f135(f[5]), .o_f180(f[6]), .o_f225(f[7]), .o_f270(f[8]), .o_f315(f[9])
    );
    integer DUTY2;
    always #(HALF_NS) clk = ~clk;

    // Modelo de referencia em hertz. Usa apenas as teclas aplicadas e o
    // instante esperado de confirmacao, sem consultar contadores internos.
    integer requisitada[0:1], frequencia[0:1], tempo[0:1];
    integer periodo[0:1], largura[0:1], concluidos[0:1];
    integer indice, linha, coluna, a, b;
    integer total;
    logic [24:0] visitados;
    function automatic integer faixa(input integer hz);
        case (hz)
             1: faixa=0;    10: faixa=1;   100: faixa=2;
          1000: faixa=3; 10000: faixa=4; default: faixa=-1;
        endcase
    endfunction

    // Modelo de fase externo, valido para o ensaio em 1 ou 50 MHz.
    integer ang[0:9], atraso[0:9];
    initial begin : montar_tabela
        integer j;
        ang[0]=0; ang[1]=30; ang[2]=45; ang[3]=60; ang[4]=90;
        ang[5]=135; ang[6]=180; ang[7]=225; ang[8]=270; ang[9]=315;
        for(j=0;j<10;j=j+1)
            atraso[j]=(10*MS*ang[j]+180)/360;
    end
    // eventos marca somente as pressoes validas deste segmento.
    // bit 0 = S1, bit 1 = S2. A soltura nunca deve gerar comando.
    task automatic trecho(input integer n, input logic [1:0] teclas,
                          input logic [1:0] eventos);
        integer i, k;
        begin
            botoes = teclas;
            for (i=1; i<=n; i=i+1) begin
                @(negedge clk);
                total = total + 1;
                if ({leds,ch3,saidas} !== original)
                    $fatal(1,"Divergencia do projeto original no ciclo %0d",total);
                pos_j1 = 32'((total-1) % (10*MS));
                for(k=0;k<10;k=k+1) begin
                    if (f[k] !== ( (total-1 >= atraso[k]) &&
                        (((pos_j1+10*MS-atraso[k])%(10*MS)) < 5*MS) ))
                        $fatal(1,"Mudanca de fase q[%0d], ciclo %0d",k,total);
                end
                if (ch3 !== ((pos_j1 < 5*MS) ||
                    ((pos_j1 >= 745*(MS/100)) && (pos_j1 < 755*(MS/100)))))
                    $fatal(1,"Ciclo %0d: divergencia na saida J1",total);
                if (leds !== saidas)
                    $fatal(1,"Ciclo %0d: READY=%b CH1=%b DONE=%b CH2=%b",
                           total,leds[0],saidas[0],leds[1],saidas[1]);
                for (k=0;k<2;k=k+1) begin
                    if (saidas[k] !== (tempo[k] < largura[k]))
                        $fatal(1, "Ciclo %0d CH%0d f=%0d fase=%0d saida=%b",
                               total,k+1,frequencia[k],tempo[k],saidas[k]);
                    if (i==20*MS+3 && eventos[k])
                        requisitada[k] = requisitada[k]==10000 ? 1 : requisitada[k]*10;
                    tempo[k] = tempo[k]+1;
                    if (tempo[k]==periodo[k]) begin
                        tempo[k]=0;
                        frequencia[k]=requisitada[k];
                        periodo[k]=HZ/frequencia[k];
                        largura[k]=(periodo[k]/100)*((k==0) ? 50 : DUTY2);
                        concluidos[k]=concluidos[k]+1;
                    end
                end
            end
        end
    endtask

    task automatic par(input integer f1, input integer f2);
        begin
            if (frequencia[0]!=f1 || frequencia[1]!=f2) $fatal(1,"Erro no roteiro");
            visitados[faixa(f1)*5+faixa(f2)]=1'b1;
            $display("Ciclo %0d | CH1 %0d Hz | CH2 %0d Hz",total,f1,f2);
        end
    endtask

    task automatic toque(input logic [1:0] t, input integer espera_ms);
        begin
            trecho(30*MS,t,t);
            trecho(espera_ms*MS,0,0);
        end
    endtask

    initial begin
        DUTY2 = dut.DUTY_CH2; total=0; visitados='0;
        $display("Clock %0d Hz, duty CH1=50%%, duty CH2=%0d%%",HZ,DUTY2);
        for (indice=0;indice<2;indice=indice+1) begin
            tempo[indice]=0; concluidos[indice]=0;
            frequencia[indice]=1; requisitada[indice]=1;
            periodo[indice]=HZ;
            largura[indice]=(HZ/100)*((indice==0)?50:DUTY2);
        end
        trecho(5*MS,0,0);
        trecho(19*MS,3,0);  // ruido em ambos, abaixo do limite
        trecho(6*MS,0,0);
        par(1,1);
        trecho(1120*MS,1,1); // S1 mantido por mais de um segundo
        trecho(7*MS,0,0);    // solta pouco tempo e volta a pressionar
        trecho(33*MS,1,0);   // nao deve repetir
        trecho(30*MS,0,0);
        par(10,1);
        toque(2,930); par(10,10);
        toque(3,150); par(100,100);
        toque(3,60);  par(1000,1000);
        toque(3,60);  par(10000,10000);
        toque(3,60);  par(1,1);
        trecho(1030*MS,0,0);
`ifdef EXTENSO
        // Percorre o produto cartesiano das cinco selecoes.
        a=1;
        for (linha=0;linha<5;linha=linha+1) begin
            b=1;
            for (coluna=0;coluna<5;coluna=coluna+1) begin
                par(a,b);
                toque(2,(b==1)?1100:125);
                b=(b==10000)?1:b*10;
            end
            toque(1,(a==1)?1100:125);
            a=(a==10000)?1:a*10;
        end
        if (!(&visitados)) $fatal(1,"Cobertura incompleta");
        $display("Cobertura de frequencias 25/25");
`endif
        // Dois toques ainda durante um periodo lento, somente em S1.
        // O segundo comando usa a selecao pendente como base.
        trecho(HZ-tempo[0],0,0);
        toque(1,30); toque(1,30);
        trecho(1010*MS,0,0);
        par(100,1);
        $display("J1 conferido em todos os ciclos, incluindo os comandos S1 e S2");
        $display("LEDs conferidos a cada clock: READY=CH1 e DONE=CH2");
        $display("Dez fases invariantes e cinco saidas anteriores identicas a cada clock");
        $display("PASS | %0d clocks | periodos completos CH1=%0d CH2=%0d",
                 total,concluidos[0],concluidos[1]);
        $finish;
    end
endmodule
`default_nettype wire
