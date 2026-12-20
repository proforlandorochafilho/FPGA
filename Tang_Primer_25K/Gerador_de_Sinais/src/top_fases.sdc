# Clock unico. 50 MHz = 20 ns.
create_clock -name clk_50m -period 20.000 -waveform {0 10} [get_ports {i_clk}]

# Cada entrada assincrona chega apenas ao primeiro FF do sincronizador.
# O caminho entre os dois FFs continua sujeito aos 20 ns.
set_false_path -from [get_ports {s1_carga_raw}]
set_false_path -from [get_ports {s2_carga_raw}]

# Saidas para observacao passiva. Sem clock de captura externo.
# Permanecem temporizados os registradores internos que geram as saidas.
set_false_path -to [get_ports {o_ch1}]
set_false_path -to [get_ports {o_ch2}]
set_false_path -to [get_ports {o_ch3}]

# LEDs da Dock. Apenas indicacao visual, sem relogio externo de captura.
set_false_path -to [get_ports {led_ready}]
set_false_path -to [get_ports {led_done}]

# Dez saidas para pontas passivas. Sem destino sincrono externo.
set_false_path -to [get_ports {o_f000}]
set_false_path -to [get_ports {o_f030}]
set_false_path -to [get_ports {o_f045}]
set_false_path -to [get_ports {o_f060}]
set_false_path -to [get_ports {o_f090}]
set_false_path -to [get_ports {o_f135}]
set_false_path -to [get_ports {o_f180}]
set_false_path -to [get_ports {o_f225}]
set_false_path -to [get_ports {o_f270}]
set_false_path -to [get_ports {o_f315}]
