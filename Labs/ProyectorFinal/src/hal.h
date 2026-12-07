#ifndef HAL_H
#define HAL_H

#include <stdint.h>

void    hal_init(void);
uint8_t hal_leer_sensores(void);
char    hal_leer_tecla(void);
void    hal_escribir_buzzers(uint8_t mascara);
void    hal_escribir_leds(uint8_t mascara);
void    hal_servo_pulso_us(uint16_t us);
void    hal_esperar_tick(void);
void    hal_log(const char *texto);

#endif
