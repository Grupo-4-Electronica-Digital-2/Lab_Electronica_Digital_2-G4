# Proyecto Final – Electrónica Digital II
## Cuida-Gas Residencial: Sistema Centralizado de Detección y Corte Automático de Gas Natural

---

## Integrantes

- Andres Felipe Castro Lopez – 1014298415
- Juan Pablo Castañeda Moncada – 1000851451
- Angel Manuel Cortavarria Salas – 1044213907

**Grupo de trabajo:** G4  
**Semestre:** 2026-2  

---

## Índice
- [Descripción general y video demostrativo](#descripción-general-y-video-demostrativo)
- [Diseño implementado](#diseño-implementado)
- [Simulaciones y casos de prueba](#simulaciones-y-casos-de-prueba)
- [Implementación Hardware y Software (Vivado / Vitis)](#implementación-hardware-y-software-vivado--vitis)
- [Análisis de resultados y limitaciones](#análisis-de-resultados-y-limitaciones)
- [Conclusiones](#conclusiones)
- [Referencias](#referencias)
- [Evidencias](#evidencias)

---

## Descripción general y video demostrativo

**Cuida-Gas Residencial** es un prototipo de sistema digital embebido desarrollado sobre la tarjeta **Digilent Zybo Z7 (SoC Zynq-7000)** para la detección temprana de fugas de gas metano ($\text{CH}_4$) y el control preventivo del suministro en edificaciones residenciales multifamiliares[cite: 5, 6, 7].

Dado que el metano posee una densidad aproximada de $0.6\text{ kg/m}^3$, tiende a ascender rápidamente por ductos y buitrones hacia los pisos superiores[cite: 5]. A diferencia de las alarmas comerciales aisladas que únicamente emiten avisos locales sin cerrar el paso del combustible, **Cuida-Gas Residencial** ejecuta de forma autónoma y centralizada tres acciones críticas ante una fuga confirmada[cite: 5, 7]:
1. **Bloqueo general:** Cierre mecánico inmediato de la válvula principal de gas mediante un servomotor MG996R[cite: 7, 16].
2. **Alarma en cascada:** Activación progresiva de alarmas sonoras (buzzers) en el piso afectado, en recepción y hacia los pisos superiores cada $5\text{ s}$ simulando el ascenso del gas[cite: 7, 8, 16].
3. **Aviso y rearme seguro en administración:** Señalización visual por piso en portería y desbloqueo de la válvula únicamente tras verificar ausencia de gas e ingresar una clave de 4 dígitos en un teclado matricial $4\times 4$[cite: 7, 8, 16].

### Video demostrativo
> En el siguiente enlace se presenta la demostración completa de todas las funcionalidades del prototipo, la detección por piso, la alarma en cascada y el protocolo de rearme por contraseña:
>
> 

https://github.com/user-attachments/assets/8b0da371-3e57-4689-8892-e3faa0e97088





---

## Diseño implementado

### Tipo de sistema y arquitectura
- **Arquitectura general:** Co-diseño Hardware/Software sobre **SoC Zynq-7000**, integrando el procesador **ARM Cortex-A9 (Processing System)** con periféricos de entrada/salida mapeados en memoria sobre la **lógica programable (PL)** mediante buses **AXI4-Lite**[cite: 9, 10, 20].
- **Modelo de control:** **Máquina de Estados Finitos (FSM)** implementada en lenguaje C sobre Vitis (`standalone`), acompañada de periféricos concurrentes de adquisición, multiplexación de teclado y generación de señales PWM/tono[cite: 7, 8, 9].

### Estados definidos en la Máquina de Estados Finitos (FSM)

El flujo de control del sistema consta de **6 estados operativos** que garantizan tanto la estabilidad térmica de los sensores MQ-2 como la seguridad ante intentos no autorizados de reapertura[cite: 8, 9, 25]:

| Estado | Condición de entrada | Acciones en salidas (Válvula, Buzzers, LEDs) | Transición de salida |
| :--- | :--- | :--- | :--- |
| **`CALENTAMIENTO`** | Encendido / Reinicio del sistema (`INICIO`). | Válvula **Abierta**, `Buzzers = 0`, `LED3` parpadea, lecturas de sensores ignoradas mientras se estabilizan los MQ-2. | Al cumplirse **$20\text{ s}$**, pasa a `NORMAL`. |
| **`NORMAL`** | Fin de calentamiento o rearme exitoso. | Válvula **Abierta**, `Buzzers = 0`, `LED3` encendido fijo; vigilancia continua de los 3 sensores MQ-2. | Si un sensor detecta gas durante **$300\text{ ms}$** sostenidos, pasa a `ALARMA`. |
| **`ALARMA`** | Detección de gas confirmada ($\ge 300\text{ ms}$). | Válvula **Cerrada** (PWM servo), parpadea el LED de la zona afectada, suenan el buzzer del piso y el de recepción. Cada **$5\text{ s}$** se suma el buzzer del piso superior (cascada). | Al presionar la tecla **`*`**, pasa a `INGRESANDO CLAVE`. |
| **`INGRESANDO CLAVE`** | Pulsación de tecla `*` durante `ALARMA`. | Válvula permanece **Cerrada** y alarmas activas. Captura dígitos `0–9` (máx. 4); tecla `*` borra lo digitado. | Si pasan **$10\text{ s}$** sin teclear, vuelve a `ALARMA`. Al pulsar **`#`**, valida clave. |
| **`TECLADO BLOQUEADO`** | Ingreso de **3 claves incorrectas** consecutivas. | Válvula **Cerrada**, alarmas activas, pulsaciones del teclado ignoradas como protección anti-manipulación. | Al cumplirse **$10\text{ s}$** de penalización, retorna a `ALARMA`. |
| **`REABRIENDO`** | Clave correcta **Y** lectura limpia (`Gas = 0`). | Válvula **Abierta**, `Buzzers = 0`, LEDs de zona apagados. | Si reaparece gas antes de $1.5\text{ s}$, vuelve a `ALARMA`; tras **$1.5\text{ s}$** estables, pasa a `NORMAL`. |

### Diagrama de flujo de la máquina de estados

<img width="917" height="832" alt="image" src="https://github.com/user-attachments/assets/21a8ed5c-42cb-43ea-819f-bcc0ba3d5252" />


### Diagrama de bloques de hardware (Vivado IP Integrator)

Para conectar los sensores y actuadores físicos con el procesador ARM Cortex-A9 se configuró el siguiente sistema en Vivado[cite: 9, 10]:
1. **`processing_system7_0` (ZYNQ7 Processing System):** Ejecuta la lógica de control en C y suministra el reloj principal `FCLK_CLK0` ($50\text{ MHz}$) y el reset `FCLK_RESET0_N`[cite: 9, 10].
2. **`rst_ps7_0_50M` (Processor System Reset):** Sincroniza las señales de reinicio activo en bajo (`interconnect_aresetn` y `peripheral_aresetn`)[cite: 10].
3. **`axi_smc` (AXI SmartConnect):** Interconecta el puerto maestro `M_AXI_GP0` del procesador con los tres módulos esclavos AXI GPIO (`M00_AXI`, `M01_AXI`, `M02_AXI`)[cite: 10, 20].
4. **`axi_gpio_0` / `gpio_in` (Entradas – Dual Channel):**
   - **Canal 1 (`3 bits` – `sensores`):** Entradas digitales provenientes de los 3 sensores de gas MQ-2 (Piso 1, Piso 2 y Piso 3)[cite: 9, 20].
   - **Canal 2 (`4 bits` – `columnas`):** Lectura de las 4 columnas del teclado matricial $4\times 4$[cite: 9, 20].
5. **`axi_gpio_1` / `gpio_out` (Salidas – Dual Channel):**
   - **Canal 1 (`4 bits` – `filas`):** Pulsos de barrido multiplexado para las 4 filas del teclado matricial[cite: 9, 20].
   - **Canal 2 (`9 bits` – `salidas`):** Control de los 4 buzzers pasivos (3 pisos + recepción), los LEDs indicadores del panel de administración y la señal PWM del servomotor MG996R[cite: 9, 10, 20].
6. **`axi_gpio_2` (`4 bits` – `leds_4bits`):** Conectado a los LEDs integrados de la Zybo Z7 para monitoreo y depuración visual del estado del sistema[cite: 10].

<img width="814" height="469" alt="image" src="https://github.com/user-attachments/assets/1d9fb9ec-e004-4949-8fb7-22f3cd2e070a" />


---

## Simulaciones y casos de prueba

La validación del sistema se realizó en dos fases: **simulación previa de la máquina de estados en PC** para depurar las transiciones temporales y el escaneo del teclado, seguida de **pruebas funcionales integradas sobre la maqueta física de 3 pisos**[cite: 7, 9].

### Descripción de la verificación y señales observadas
- **Validación en Vivado:** Comprobación del mapa de direcciones (*Address Editor*) sin solapamientos y síntesis con el archivo de restricciones físicas `cuidagas.xdc` hacia los conectores Pmod de la Zybo Z7[cite: 10].
- **Señales y registros observados:**
  - `sensores[2:0]`: Estado lógico de los detectores MQ-2 por piso[cite: 9, 20].
  - `filas[3:0]` y `columnas[3:0]`: Multiplexación del teclado matricial $4\times 4$[cite: 9, 20].
  - `salidas[8:0]`: Activación individual y en cascada de buzzers, LEDs de zona y ancho de pulso PWM del servo[cite: 9, 10].
  - `leds_4bits[3:0]`: Estado operativo en placa (`CALENTAMIENTO`, `NORMAL`, `ALARMA`)[cite: 9, 10].

### Casos de prueba ejecutados

| Caso | Escenario evaluado | Estímulo aplicado | Resultado esperado | Resultado obtenido | Estado |
| :--- | :--- | :--- | :--- | :--- | :---: |
| **CP-01** | Arranque y estabilización térmica | Encendido de la tarjeta Zybo Z7 | Válvula abierta, `LED3` parpadeando durante $20\text{ s}$ e ignora lecturas transitorias de sensores. | Transición automática a `NORMAL` tras $20\text{ s}$. | ✅ |
| **CP-02** | Filtro anti-falsas alarmas | Pulso breve de gas $< 300\text{ ms}$ en Piso 1 | El sistema permanece en `NORMAL` sin cerrar la válvula. | No se dispara alarma por perturbaciones cortas. | ✅ |
| **CP-03** | Detección confirmada y alarma en cascada | Aplicación sostenida de gas ($\ge 300\text{ ms}$) en Piso 1 | Cierre inmediato de válvula, LED Piso 1 parpadea, suenan buzzer Piso 1 + recepción, y cada $5\text{ s}$ escalan Piso 2 y Piso 3. | Cierre mecánico efectivo y escalamiento sonoro cada $5\text{ s}$. | ✅ |
| **CP-04** | Bloqueo por seguridad de contraseña | Ingreso de 3 claves erróneas (`*` + 4 dígitos + `#`) | Bloqueo del teclado durante $10\text{ s}$ manteniendo válvula cerrada y alarmas activas. | Teclado bloqueado exactamente $10\text{ s}$ tras el 3.er fallo. | ✅ |
| **CP-05** | Intento de rearme con presencia de gas | Clave correcta mientras el sensor aún detecta gas (`Gas != 0`) | El sistema rechaza la reapertura y retorna a `ALARMA`. | Válvula permanece cerrada hasta disipar el gas. | ✅ |
| **CP-06** | Rearme seguro y retorno a vigilancia | Disipación de gas (`Gas = 0`) + clave correcta | Apertura de válvula, apagado de buzzers y retorno a `NORMAL` tras $1.5\text{ s}$ estables. | Restablecimiento completo del suministro. | ✅ |

---

## Implementación Hardware y Software (Vivado / Vitis)

### Organización del repositorio y componentes
- **`src/` / `vitis/`:** Código fuente en C de la aplicación ejecutada en el núcleo ARM Cortex-A9 (FSM, lectura con antirrebote de $300\text{ ms}$, barrido matricial $4\times 4$, control PWM para el servo MG996R y generación de tonos para buzzers pasivos)[cite: 8].
- **`hw/`:** Archivo descriptor de hardware exportado desde Vivado (`.xsa`) y archivo de restricciones de pines Pmod (`cuidagas.xdc`)[cite: 10].
- **`docs/`:** Diagrama de flujo de la FSM, captura del *Block Design* en Vivado y fotografías del prototipo físico[cite: 9, 10, 29].

### Lista de materiales (BOM) del prototipo

| Componente | Cantidad | Función en el sistema | Costo total (COP) |
| :--- | :---: | :--- | :---: |
| Sensor de gas MQ-2 | 3 | Detección de gas metano en Piso 1, Piso 2 y Piso 3 | \$36.000 |
| Servomotor MG996R | 1 | Cierre y apertura mecánica de la válvula principal | \$35.000 |
| Módulo Buzzer Pasivo | 4 | Alarma sonora independiente en los 3 pisos + recepción | \$20.000 |
| Teclado Matricial $4\times 4$ | 1 | Ingreso de contraseña de 4 dígitos para rearme en portería | \$6.400 |
| Diodos LED + Resistencias | 6 | Indicadores visuales de zona (Pisos 1–3) y estado del sistema | \$1.200 |
| Convertidor de nivel lógico | 1 | Acondicionamiento y protección de voltaje hacia pines Pmod ($3.3\text{ V}$) | \$5.300 |
| Cables Jumper y materiales maqueta | — | Interconexión eléctrica y estructura en madera de 3 pisos | \$40.000 |
| **Total componentes** | — | **Inversión en hardware periférico** | **\$143.900** |

### Manejo de reloj, reset y periféricos
- **Reloj y Reset:** Todo el dominio lógico opera a **$50\text{ MHz}$** (`FCLK_CLK0`) con reinicio síncrono (`rst_ps7_0_50M`)[cite: 10].
- **Acondicionamiento eléctrico:** Dado que los sensores MQ-2 y el servomotor operan a $5\text{ V}$ mientras que los bancos Pmod de la Zybo Z7 trabajan a niveles lógicos de $3.3\text{ V}$, se incorporó un **convertidor de nivel lógico** para proteger las entradas digitales de la FPGA[cite: 21].
- **Comportamiento esperado:** Tras los $20\text{ s}$ iniciales de calentamiento, el sistema opera de forma autónoma sin intervención humana, garantizando respuesta determinista ante fugas y control exclusivo de reapertura desde administración[cite: 7, 8].

---

## Análisis de resultados y limitaciones

### Análisis de resultados
- **Tiempo de respuesta y filtrado:** La ventana de confirmación de **$300\text{ ms}$** eliminó disparos falsos por corrientes de aire o encendido momentáneo de estufas, manteniendo una latencia de cierre de válvula inferior a medio segundo tras la detección sostenida[cite: 8, 23].
- **Viabilidad económica y normativa:** Con un costo de periféricos de **\$143.900 COP**, el prototipo ofrece una alternativa accesible para copropiedades residenciales de estratos medios, alineada con las recomendaciones de cierre inmediato de válvula y vigilancia continua de la **NTC 2505**, **Resolución 90902 de 2014** y **Ley 1523 de 2012**[cite: 6, 21].

### Limitaciones técnicas encontradas
- **Detección por umbral digital (DO):** En esta versión se empleó la salida digital con comparador integrado de los módulos MQ-2; incorporar lectura analógica mediante el módulo **XADC** del Zynq-7000 permitiría medir concentraciones exactas en partes por millón (ppm) y generar alertas tempranas antes del umbral crítico.
- **Respaldo energético:** El sistema depende actualmente de alimentación externa continua; integrar una batería de respaldo (UPS DC) garantizaría el cierre de la válvula incluso ante cortes eléctricos simultáneos a una emergencia.
- **Notificación remota:** El aviso centralizado se limita al panel físico en portería; como trabajo futuro puede habilitarse la interfaz Ethernet o UART/Wi-Fi del Processing System para enviar alertas móviles a los residentes.

---

## Conclusiones

- **Principales aprendizajes:** Se consolidó la metodología de diseño de sistemas embebidos híbridos sobre **SoC Zynq-7000**, articulando periféricos AXI GPIO en Vivado con una máquina de estados determinista en Vitis para resolver una problemática real de seguridad residencial[cite: 6, 9, 10].
- **Dificultades encontradas:** La adaptación de niveles lógicos entre los sensores MQ-2 ($5\text{ V}$) y los puertos Pmod de la Zybo Z7 ($3.3\text{ V}$), así como el ajuste de tiempos no bloqueantes en C para atender simultáneamente el barrido del teclado $4\times 4$, la escalada de alarmas cada $5\text{ s}$ y la señal PWM del servomotor[cite: 8, 21].
- **Importancia de la simulación y verificación:** Validar previamente la máquina de estados por simulación y verificar la asignación de pines en `cuidagas.xdc` evitó daños eléctricos en la tarjeta y aseguró transiciones limpias entre los estados de alarma, bloqueo de teclado y reapertura segura[cite: 9, 10].

---

## Referencias

- AMD. (s. f.). *Zynq-7000 SoC Technical Reference Manual (UG585)*. Advanced Micro Devices, Inc.
- Congreso de Colombia. (2012). *Ley 1523 de 2012: Política Nacional de Gestión del Riesgo de Desastres*.
- Digilent. (s. f.). *Zybo Z7 Reference Manual*. Digilent Inc.
- Folorunso, C. O., et al. (2019). *Development of a Microcontroller-Based Gas Leakage Detection and Alert System*.
- ICONTEC. (s. f.). *Norma Técnica Colombiana NTC 2505: Instalaciones para suministro de gas combustible destinadas a usos residenciales y comerciales*.
- Ministerio de Minas y Energía. (2014). *Resolución 90902 de 2014: Reglamento Técnico de Instalaciones Internas de Gas Combustible*.
- Rueda, J. (2004). *Sistemas embebidos para detección de gases combustibles en entornos domésticos*.

---

## Evidencias

1. **Maqueta física integrada: Panel de Administración (teclado $4\times 4$ e indicadores por piso), válvula con servomotor MG996R y edificio de 3 pisos:**
  <img width="1600" height="1200" alt="image" src="https://github.com/user-attachments/assets/e998cfe9-ec74-4cca-8b5d-9e5cf9ebe1ad" />


2. **Hardware embebido en el módulo de administración: Tarjeta Digilent Zybo Z7 (Zynq-7000) y etapa de acondicionamiento:**
 <img width="1600" height="1200" alt="image" src="https://github.com/user-attachments/assets/91b5e412-6783-4520-a0d2-cf5f4fb9175e" />


3. **Distribución vertical de sensores de gas MQ-2 en los 3 niveles de la edificación a escala:**
<img width="1200" height="1600" alt="image" src="https://github.com/user-attachments/assets/23dbef84-ad64-4e32-8100-6180fe926fa5" />


4. **Diseño de hardware sintetizado en Vivado IP Integrator (`processing_system7_0`, `axi_smc` y tres bloques `axi_gpio`):**
<img width="814" height="469" alt="image" src="https://github.com/user-attachments/assets/bce7dce2-3df1-4472-9f74-3d00f32cc656" />

