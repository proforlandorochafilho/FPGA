# Na pasta Gerador_de_Sinais, execute gw_sh compilar_fases.tcl
# Tang Primer 25K, revisao B. O script apenas compila o projeto.
set raiz [file dirname [file normalize [info script]]]
set pasta [file join $raiz build gowin]
file mkdir $pasta
cd $pasta
set_device -device_version B GW5A-LV25MG121NC1/I0
add_file -type sv  [file join $raiz src canais_e_trigger.sv]
add_file -type sv  [file join $raiz src fases_100hz.sv]
add_file -type sv  [file join $raiz src top_fases.sv]
add_file -type cst [file join $raiz src top_fases.cst]
add_file -type sdc [file join $raiz src top_fases.sdc]
set_option -top_module top_fases
set_option -verilog_std sysv2017
set_option -output_base_name top_fases
set_option -use_ready_as_gpio 1
set_option -use_done_as_gpio 1
run all
