#include "hal.h"
#include "logic.h"

int main(void)
{
    cg_t          cg;
    cg_entradas_t entradas;
    cg_salidas_t  salidas;
    cg_estado_t   ultimo_estado = CG_CALENTAMIENTO;
    int           mover_servo = 1;

    hal_init();
    cg_init(&cg);
    hal_log("CUIDA-GAS iniciado");

    while (1) {
        entradas.sensores = hal_leer_sensores();
        entradas.tecla = hal_leer_tecla();

        cg_tick(&cg, &entradas, &salidas);

        hal_escribir_buzzers(salidas.buzzers);
        hal_escribir_leds(salidas.leds);

        /* el servo necesita un pulso cada 20 ms, o sea cada 2 vueltas */
        if (mover_servo) hal_servo_pulso_us(salidas.servo_us);
        mover_servo = !mover_servo;

        if (salidas.estado != ultimo_estado) {
            hal_log(cg_nombre_estado(salidas.estado));
            ultimo_estado = salidas.estado;
        }
        if (salidas.evento != CG_EV_NINGUNO) {
            hal_log(cg_texto_evento(salidas.evento));
        }

        hal_esperar_tick();
    }

    return 0;
}
