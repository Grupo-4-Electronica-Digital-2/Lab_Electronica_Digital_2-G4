#ifndef LOGIC_H
#define LOGIC_H

#include <stdint.h>

#define TICK_MS            10u      /* cada vuelta del programa dura 10 ms */

#define CONTRASENA         "1234"
#define LARGO_CLAVE        4        /* cantidad de digitos de la contrasena */
#define MAX_INTENTOS       3

#define WARMUP_MS          20000u   /* calentamiento del MQ-2 */
#define CONFIRMA_MS        300u     /* tiempo con gas antes de dar alarma */
#define CLAVE_TIMEOUT_MS   10000u
#define BLOQUEO_MS         10000u
#define ABRIR_MS           1500u
#define TECLA_ESTABLE_MS   30u

#define SERVO_US_ABIERTA   1000u
#define SERVO_US_CERRADA   2000u

typedef enum {
    CG_CALENTAMIENTO,
    CG_NORMAL,
    CG_ALARMA,
    CG_CLAVE,
    CG_BLOQUEO_TECLADO,
    CG_REABRIENDO
} cg_estado_t;

typedef enum {
    CG_EV_NINGUNO,
    CG_EV_CLAVE_MALA,
    CG_EV_CLAVE_OK
} cg_evento_t;

/* bit 0 = piso 1, bit 1 = piso 2, bit 2 = piso 3 */
typedef struct {
    uint8_t sensores;
    char    tecla;
} cg_entradas_t;

/* en buzzers y leds el bit 3 es recepcion / valvula abierta */
typedef struct {
    cg_estado_t estado;
    cg_evento_t evento;
    uint8_t     buzzers;
    uint8_t     leds;
    uint16_t    servo_us;
} cg_salidas_t;

typedef struct {
    cg_estado_t estado;
    uint32_t    ms_estado;
    uint32_t    ms_parpadeo;
    uint16_t    ms_sensor[3];
    uint8_t     gas;
    char        clave[LARGO_CLAVE + 1];
    uint8_t     clave_len;
    uint8_t     intentos;
    char        tecla_anterior;
    uint16_t    ms_tecla;
} cg_t;

void        cg_init(cg_t *c);
void        cg_tick(cg_t *c, const cg_entradas_t *in, cg_salidas_t *out);
const char *cg_nombre_estado(cg_estado_t e);
const char *cg_texto_evento(cg_evento_t e);

#endif
