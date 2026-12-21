#include "pwm_rgb.h"
#include "config.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "pico/stdlib.h"
static const uint pinos[3]={PIN_LED_R,PIN_LED_G,PIN_LED_B};
void pwm_rgb_init(void){
    uint32_t mascara=0;
    /* GP12/13 compartilham slice; GP11 usa outro. Inicializa cada slice uma vez. */
    pwm_config cfg=pwm_get_default_config();
    pwm_config_set_wrap(&cfg,PWM_WRAP);
    /* Divisor PWM em passos de 1/16, arredondado ao mais proximo. */
    uint32_t div16=(uint32_t)(((uint64_t)clock_get_hz(clk_sys)*16u+
                    (uint64_t)(PWM_WRAP+1u)*PWM_FREQ_HZ/2u)/
                    ((uint64_t)(PWM_WRAP+1u)*PWM_FREQ_HZ));
    pwm_config_set_clkdiv(&cfg,(float)div16/16.0f);
    pwm_config_set_output_polarity(&cfg,PWM_INVERTER,PWM_INVERTER);
    for(unsigned i=0;i<3;i++){
        uint slice=pwm_gpio_to_slice_num(pinos[i]);
        if(!(mascara&(1u<<slice))){
            pwm_init(slice,&cfg,false);
            pwm_set_both_levels(slice,0,0);
            mascara|=1u<<slice;
        }
        gpio_set_function(pinos[i],GPIO_FUNC_PWM);
    }
    pwm_set_mask_enabled(mascara);
}
void pwm_rgb_aplicar(const controle_rgb_t *c){
    for(unsigned i=0;i<3;i++){
        unsigned p=controle_pwm(c,(led_t)i);
        /* TOP+1 garante 100% real; 0 garante 0%. */
        uint16_t nivel=(uint16_t)((p*(PWM_WRAP+1u)+50u)/100u);
        pwm_set_gpio_level(pinos[i],nivel);
    }
}
