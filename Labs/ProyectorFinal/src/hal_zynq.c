#include "hal.h"
#include "logic.h"
#include "xil_io.h"
#include "xil_printf.h"

/* direcciones base de los AXI GPIO (Address Editor de Vivado) */
#define GPIO_IN_BASE   0x41200000U
#define GPIO_OUT_BASE  0x41210000U

/* 1 si el MQ-2 baja su salida DO cuando detecta gas */
#define SENSOR_ACTIVO_BAJO  1

/* buzzer pasivo: se le manda una onda cuadrada */
#define TONO_US   500u    /* periodo del tono (500 us = 2 kHz) */
#define VOLUMEN   10u     /* de 1 a 50: mas bajo = mas suave */

/* registros de cada AXI GPIO */
#define REG_DATA1  0x0U
#define REG_TRI1   0x4U
#define REG_DATA2  0x8U
#define REG_TRI2   0xCU

/* bits del canal 2 de gpio_out */
#define MASK_BUZZER   0x0FU
#define BIT_SERVO     0x10U
#define SHIFT_LEDS    5U
#define MASK_LEDS     (0xFU << SHIFT_LEDS)

/* timer global del procesador, corre a 333 MHz */
#define GT_BASE          0xF8F00200U
#define GT_CONTADOR      0x00U
#define GT_CONTROL       0x08U
#define CUENTAS_POR_US   333u

#define CUENTAS_SUENA  (TONO_US * CUENTAS_POR_US * VOLUMEN / 100u)
#define CUENTAS_CALLA  (TONO_US * CUENTAS_POR_US - CUENTAS_SUENA)
#define CUENTAS_TICK   (TICK_MS * 1000u * CUENTAS_POR_US)

static uint32_t reg_salidas = 0;      /* copia del canal 2 de gpio_out */
static uint8_t  buzzers_activos = 0;
static uint8_t  suena = 0;
static uint32_t ultimo_cambio = 0;

static uint32_t ahora(void)
{
    return Xil_In32(GT_BASE + GT_CONTADOR);
}

static void escribir_salidas(void)
{
    Xil_Out32(GPIO_OUT_BASE + REG_DATA2, reg_salidas);
}

/* los buzzers suenan con el pin en bajo, por eso en reposo van en alto */
static void poner_buzzers(void)
{
    uint32_t pines = MASK_BUZZER;

    if (buzzers_activos != 0 && suena) {
        pines = ~buzzers_activos & MASK_BUZZER;
    }
    reg_salidas = (reg_salidas & ~MASK_BUZZER) | pines;
    escribir_salidas();
}

/* alterna la onda del buzzer cuando ya paso su tiempo */
static void mantener_tono(void)
{
    uint32_t espera;

    if (buzzers_activos == 0) return;

    espera = suena ? CUENTAS_SUENA : CUENTAS_CALLA;
    if (ahora() - ultimo_cambio < espera) return;

    suena = !suena;
    ultimo_cambio = ahora();
    poner_buzzers();
}

static void esperar_us(uint32_t us)
{
    uint32_t inicio = ahora();
    uint32_t cuentas = us * CUENTAS_POR_US;

    while (ahora() - inicio < cuentas) {
        mantener_tono();
    }
}

void hal_init(void)
{
    Xil_Out32(GT_BASE + GT_CONTROL, Xil_In32(GT_BASE + GT_CONTROL) | 1u);

    Xil_Out32(GPIO_IN_BASE + REG_TRI1, 0x7);    /* 1 = entrada */
    Xil_Out32(GPIO_IN_BASE + REG_TRI2, 0xF);
    Xil_Out32(GPIO_OUT_BASE + REG_TRI1, 0x0);   /* 0 = salida */
    Xil_Out32(GPIO_OUT_BASE + REG_TRI2, 0x0);

    Xil_Out32(GPIO_OUT_BASE + REG_DATA1, 0xF);  /* filas del teclado en alto */
    reg_salidas = MASK_BUZZER;                  /* buzzers en silencio */
    escribir_salidas();
}

uint8_t hal_leer_sensores(void)
{
    uint32_t sensores = Xil_In32(GPIO_IN_BASE + REG_DATA1) & 0x7;

    if (SENSOR_ACTIVO_BAJO) {
        sensores = ~sensores & 0x7;
    }
    return (uint8_t)sensores;
}

char hal_leer_tecla(void)
{
    static const char teclas[4][4] = {
        {'1', '2', '3', 'A'},
        {'4', '5', '6', 'B'},
        {'7', '8', '9', 'C'},
        {'*', '0', '#', 'D'}
    };
    char tecla = 0;
    int fila, col;

    for (fila = 0; fila < 4 && tecla == 0; fila++) {
        /* se baja una fila y se mira que columna cae a bajo */
        Xil_Out32(GPIO_OUT_BASE + REG_DATA1, 0xF & ~(1 << fila));
        esperar_us(50);
        uint32_t columnas = Xil_In32(GPIO_IN_BASE + REG_DATA2) & 0xF;

        for (col = 0; col < 4 && tecla == 0; col++) {
            if ((columnas & (1 << col)) == 0) {
                tecla = teclas[fila][col];
            }
        }
    }

    Xil_Out32(GPIO_OUT_BASE + REG_DATA1, 0xF);
    return tecla;
}

void hal_escribir_buzzers(uint8_t mascara)
{
    mascara &= 0xF;
    if (mascara == buzzers_activos) return;

    buzzers_activos = mascara;
    suena = 1;
    ultimo_cambio = ahora();
    poner_buzzers();
}

void hal_escribir_leds(uint8_t mascara)
{
    reg_salidas = (reg_salidas & ~MASK_LEDS) | ((uint32_t)(mascara & 0xF) << SHIFT_LEDS);
    escribir_salidas();
}

void hal_servo_pulso_us(uint16_t us)
{
    if (us < 500)  us = 500;
    if (us > 2500) us = 2500;

    reg_salidas |= BIT_SERVO;
    escribir_salidas();
    esperar_us(us);
    reg_salidas &= ~BIT_SERVO;
    escribir_salidas();
}

/* espera hasta que pasen TICK_MS desde la ultima vez */
void hal_esperar_tick(void)
{
    static uint32_t inicio = 0;

    while (ahora() - inicio < CUENTAS_TICK) {
        mantener_tono();
    }
    inicio = ahora();
}

void hal_log(const char *texto)
{
    xil_printf("%s\r\n", texto);
}
