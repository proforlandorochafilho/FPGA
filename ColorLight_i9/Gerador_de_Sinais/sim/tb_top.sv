`timescale 1ns/1ps
module tb_top;
    // Clock reduzido preserva divisao inteira, duty e todos os atrasos.
    localparam integer C=120_000;
    localparam integer P=C/100;
    localparam integer N=2*C;
    reg clk=0;
    always #5 clk=~clk;
    integer tick;
    wire d50_1hz;
    wire d50_10hz;
    wire d50_100hz;
    wire d50_1khz;
    wire d50_10khz;
    wire d25_1hz;
    wire d25_10hz;
    wire d25_100hz;
    wire d25_1khz;
    wire d25_10khz;
    wire trigger_extra;
    wire fase_030;
    wire fase_045;
    wire fase_060;
    wire fase_090;
    wire fase_135;
    wire fase_180;
    wire fase_225;
    wire fase_270;
    wire fase_315;
    top #(.CLK_HZ(C)) dut (
        .clk(clk),
        .d50_1hz(d50_1hz),
        .d50_10hz(d50_10hz),
        .d50_100hz(d50_100hz),
        .d50_1khz(d50_1khz),
        .d50_10khz(d50_10khz),
        .d25_1hz(d25_1hz),
        .d25_10hz(d25_10hz),
        .d25_100hz(d25_100hz),
        .d25_1khz(d25_1khz),
        .d25_10khz(d25_10khz),
        .trigger_extra(trigger_extra),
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

    function automatic expected;
        input integer t, period, high, shift;
        begin expected=(((t+period-shift)%period)<high); end
    endfunction

    initial begin
        for(tick=0;tick<N;tick=tick+1) begin
            @(posedge clk); #1;
            if (d50_1hz !== expected(tick,C/1,(C/1)/2,((C/1)*0+180)/360)) $fatal(1,"d50_1hz tick=%0d",tick);
            if (d50_10hz !== expected(tick,C/10,(C/10)/2,((C/10)*0+180)/360)) $fatal(1,"d50_10hz tick=%0d",tick);
            if (d50_100hz !== expected(tick,C/100,(C/100)/2,((C/100)*0+180)/360)) $fatal(1,"d50_100hz tick=%0d",tick);
            if (d50_1khz !== expected(tick,C/1000,(C/1000)/2,((C/1000)*0+180)/360)) $fatal(1,"d50_1khz tick=%0d",tick);
            if (d50_10khz !== expected(tick,C/10000,(C/10000)/2,((C/10000)*0+180)/360)) $fatal(1,"d50_10khz tick=%0d",tick);
            if (d25_1hz !== expected(tick,C/1,(C/1)/4,((C/1)*0+180)/360)) $fatal(1,"d25_1hz tick=%0d",tick);
            if (d25_10hz !== expected(tick,C/10,(C/10)/4,((C/10)*0+180)/360)) $fatal(1,"d25_10hz tick=%0d",tick);
            if (d25_100hz !== expected(tick,C/100,(C/100)/4,((C/100)*0+180)/360)) $fatal(1,"d25_100hz tick=%0d",tick);
            if (d25_1khz !== expected(tick,C/1000,(C/1000)/4,((C/1000)*0+180)/360)) $fatal(1,"d25_1khz tick=%0d",tick);
            if (d25_10khz !== expected(tick,C/10000,(C/10000)/4,((C/10000)*0+180)/360)) $fatal(1,"d25_10khz tick=%0d",tick);
            if (trigger_extra !== ((tick%P<P/2) || ((tick%P>=P*745/1000) && (tick%P<P*745/1000+C/10000)))) $fatal(1,"trigger_extra tick=%0d",tick);
            if (fase_030 !== expected(tick,C/100,(C/100)/2,((C/100)*30+180)/360)) $fatal(1,"fase_030 tick=%0d",tick);
            if (fase_045 !== expected(tick,C/100,(C/100)/2,((C/100)*45+180)/360)) $fatal(1,"fase_045 tick=%0d",tick);
            if (fase_060 !== expected(tick,C/100,(C/100)/2,((C/100)*60+180)/360)) $fatal(1,"fase_060 tick=%0d",tick);
            if (fase_090 !== expected(tick,C/100,(C/100)/2,((C/100)*90+180)/360)) $fatal(1,"fase_090 tick=%0d",tick);
            if (fase_135 !== expected(tick,C/100,(C/100)/2,((C/100)*135+180)/360)) $fatal(1,"fase_135 tick=%0d",tick);
            if (fase_180 !== expected(tick,C/100,(C/100)/2,((C/100)*180+180)/360)) $fatal(1,"fase_180 tick=%0d",tick);
            if (fase_225 !== expected(tick,C/100,(C/100)/2,((C/100)*225+180)/360)) $fatal(1,"fase_225 tick=%0d",tick);
            if (fase_270 !== expected(tick,C/100,(C/100)/2,((C/100)*270+180)/360)) $fatal(1,"fase_270 tick=%0d",tick);
            if (fase_315 !== expected(tick,C/100,(C/100)/2,((C/100)*315+180)/360)) $fatal(1,"fase_315 tick=%0d",tick);
        end
        $display("PASS: 20 saidas, dois periodos de 1 Hz (clock de simulacao reduzido).");
        $finish;
    end
endmodule
