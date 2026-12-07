#include "logic.h"
#include <string.h>

#define BUZZER_RECEPCION  0x08
#define LED_VALVULA       0x08

static void cambiar_estado(cg_t *c, cg_estado_t nuevo)
{
    c->estado = nuevo;
    c->ms_estado = 0;
}

static void iniciar_alarma(cg_t *c)
{
    c->clave_len = 0;
    c->intentos = 0;
    cambiar_estado(c, CG_ALARMA);
}

static void verificar_clave(cg_t *c, cg_salidas_t *out)
{
    c->clave[c->clave_len] = '\0';
    c->clave_len = 0;

    if (strcmp(c->clave, CONTRASENA) == 0) {
        out->evento = CG_EV_CLAVE_OK;
        cambiar_estado(c, CG_REABRIENDO);
    } else {
        out->evento = CG_EV_CLAVE_MALA;
        c->intentos++;
        if (c->intentos >= MAX_INTENTOS) {
            c->intentos = 0;
            cambiar_estado(c, CG_BLOQUEO_TECLADO);
        }
    }
}

void cg_init(cg_t *c)
{
    memset(c, 0, sizeof(*c));
    c->estado = CG_CALENTAMIENTO;
}

const char *cg_nombre_estado(cg_estado_t e)
{
    switch (e) {
    case CG_CALENTAMIENTO:   return "CALENTAMIENTO";
    case CG_NORMAL:          return "NORMAL";
    case CG_ALARMA:          return "ALARMA (valvula cerrada)";
    case CG_CLAVE:           return "INGRESANDO CLAVE";
    case CG_BLOQUEO_TECLADO: return "TECLADO BLOQUEADO";
    case CG_REABRIENDO:      return "REABRIENDO VALVULA";
    default:                 return "?";
    }
}

const char *cg_texto_evento(cg_evento_t e)
{
    switch (e) {
    case CG_EV_CLAVE_MALA: return "clave incorrecta";
    case CG_EV_CLAVE_OK:   return "clave correcta";
    default:               return "";
    }
}

void cg_tick(cg_t *c, const cg_entradas_t *in, cg_salidas_t *out)
{
    char tecla = 0;
    int i;
    int cerrada;

    out->evento = CG_EV_NINGUNO;

    /* un sensor cuenta como gas cuando lleva CONFIRMA_MS seguidos activo */
    c->gas = 0;
    for (i = 0; i < 3; i++) {
        if (in->sensores & (1 << i)) {
            if (c->ms_sensor[i] < CONFIRMA_MS) c->ms_sensor[i] += TICK_MS;
        } else {
            c->ms_sensor[i] = 0;
        }
        if (c->ms_sensor[i] >= CONFIRMA_MS) c->gas |= (1 << i);
    }

    /* una tecla se acepta una sola vez, cuando lleva TECLA_ESTABLE_MS pulsada */
    if (in->tecla != 0 && in->tecla == c->tecla_anterior) {
        if (c->ms_tecla < TECLA_ESTABLE_MS) {
            c->ms_tecla += TICK_MS;
            if (c->ms_tecla >= TECLA_ESTABLE_MS) tecla = in->tecla;
        }
    } else {
        c->ms_tecla = 0;
    }
    c->tecla_anterior = in->tecla;

    c->ms_estado += TICK_MS;
    c->ms_parpadeo = (c->ms_parpadeo + TICK_MS) % 1000;

    switch (c->estado) {

    case CG_CALENTAMIENTO:
        if (c->ms_estado >= WARMUP_MS) cambiar_estado(c, CG_NORMAL);
        break;

    case CG_NORMAL:
        if (c->gas) iniciar_alarma(c);
        break;

    case CG_ALARMA:
        /* el teclado solo funciona cuando ya no hay gas */
        if (c->gas == 0 && tecla == '*') {
            c->clave_len = 0;
            cambiar_estado(c, CG_CLAVE);
        }
        break;

    case CG_CLAVE:
        if (c->gas) {
            c->clave_len = 0;
            cambiar_estado(c, CG_ALARMA);
        } else if (tecla != 0) {
            c->ms_estado = 0;
            if (tecla >= '0' && tecla <= '9') {
                if (c->clave_len < LARGO_CLAVE) {
                    c->clave[c->clave_len] = tecla;
                    c->clave_len++;
                }
            } else if (tecla == '*') {
                c->clave_len = 0;
            } else if (tecla == '#') {
                verificar_clave(c, out);
            }
        } else if (c->ms_estado >= CLAVE_TIMEOUT_MS) {
            c->clave_len = 0;
            cambiar_estado(c, CG_ALARMA);
        }
        break;

    case CG_BLOQUEO_TECLADO:
        if (c->ms_estado >= BLOQUEO_MS) cambiar_estado(c, CG_ALARMA);
        break;

    case CG_REABRIENDO:
        if (c->gas) iniciar_alarma(c);
        else if (c->ms_estado >= ABRIR_MS) cambiar_estado(c, CG_NORMAL);
        break;
    }

    /* salidas */
    cerrada = (c->estado == CG_ALARMA || c->estado == CG_CLAVE ||
               c->estado == CG_BLOQUEO_TECLADO);

    out->estado = c->estado;
    out->servo_us = cerrada ? SERVO_US_CERRADA : SERVO_US_ABIERTA;
    out->buzzers = 0;
    out->leds = 0;

    if (cerrada) {
        /* suenan y parpadean los pisos que tienen gas ahora, mas recepcion */
        if (c->gas) {
            out->buzzers = c->gas | BUZZER_RECEPCION;
            if (c->ms_parpadeo % 500 >= 250) out->leds = c->gas;
        }
    } else if (c->estado == CG_CALENTAMIENTO) {
        if (c->ms_parpadeo >= 500) out->leds = LED_VALVULA;
    } else {
        out->leds = LED_VALVULA;
    }
}
