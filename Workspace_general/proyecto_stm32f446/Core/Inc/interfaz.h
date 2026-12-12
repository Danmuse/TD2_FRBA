/*
 * interfaz.h - API publica de la interfaz del InducQGen v3.0
 *
 * Es el UNICO header que necesita un modulo para conectarse a la
 * interfaz. Solo depende de <stdbool.h> y <stdint.h>: no expone la HAL,
 * el display ni el framework.
 *
 * MODELO
 *  - La interfaz es un objeto activo (framework de la materia) que corre
 *    en el bucle principal: lee el encoder, decide que mostrar y dibuja.
 *  - DATOS (modulo -> interfaz): los setters (interfaz_med_*,
 *    interfaz_temperatura, interfaz_bateria, interfaz_gen_estado,
 *    interfaz_ajuste_poner) copian el dato en una seccion critica (PRIMASK
 *    guardado y restaurado) y
 *    avisan a la interfaz con un evento. No dibujan ni bloquean: la
 *    pantalla se actualiza despues, desde el bucle principal. Si llegan
 *    varios datos del mismo tipo antes de que la interfaz los procese, se
 *    muestra el ultimo (hay a lo sumo un evento pendiente por tipo, asi
 *    que la cola de la interfaz no se llena por los datos).
 *  - OPERACIONES (interfaz -> modulo): el modulo registra sus funciones
 *    (interfaz_registrar_*) y la interfaz las llama cuando el usuario lo
 *    pide: iniciar una medicion; aplicar, encender o apagar el generador;
 *    aplicar un ajuste. Cada una devuelve true si se pudo hacer. Si devuelve false (o no hay
 *    modulo registrado), la pantalla muestra el estado real (lo que quedo)
 *    y la interfaz lo registra por USART2 ("UI: ...").
 *  - GETTERS: copian la configuracion vigente en una seccion critica.
 *  - VALORES INVALIDOS: NaN, infinitos y valores fuera del rango
 *    documentado se muestran con guiones; nunca cuelgan la interfaz ni
 *    disparan un assert.
 *  - Antes de que la interfaz arranque (app_iniciar), y con la pantalla de
 *    diagnostico (UI_PANTALLA_DIAGNOSTICO), los setters devuelven false y
 *    no hacen nada.
 *
 * CONTEXTO desde el que se llama cada funcion ("Desde:" en cada una):
 *  - cualquiera: una ISR, el despacho de otro objeto activo o el bucle
 *    principal.
 *  - principal: el bucle principal (incluye la inicializacion y el
 *    despacho de cualquier objeto activo); nunca una ISR.
 *  Las operaciones registradas se llaman desde el bucle principal, en el
 *  despacho de la interfaz: tienen que volver enseguida (menos de 5 ms) y
 *  pueden llamar a cualquier funcion de este header.
 *
 * COMO SE CONECTA UN MODULO (guia y ejemplos en CONTEXTO.md)
 *  1. app.c llama a su funcion de inicio, y despacha su objeto activo
 *     desde el bucle principal (app_tick) si tiene uno.
 *  2. En su inicio registra sus operaciones (interfaz_registrar_*).
 *  3. Publica sus resultados con los setters, desde donde le convenga.
 *  El simulador de la medicion (sim_medicion.c) es la plantilla: es un
 *  objeto activo propio que solo usa este header.
 */

#ifndef _INTERFAZ_H_
#define _INTERFAZ_H_

#include <stdbool.h>
#include <stdint.h>

/* ================================================================== */
/* ENTRADAS                                                            */
/* ================================================================== */

typedef enum {
  INTERFAZ_GIRO_HORARIO = 0,      /* siguiente / sumar                 */
  INTERFAZ_GIRO_ANTIHORARIO,      /* anterior / restar                 */
  INTERFAZ_PULSAR                 /* actuar                            */
} interfaz_entrada_t;

/*
 * Inyecta una entrada como si viniera del encoder: para la terminal, un
 * futuro touch o los tests. En el splash, las ilustraciones y mientras se
 * mide, la interfaz la ignora (igual que al encoder).
 * Devuelve false si se descarto (valor invalido, cola llena o interfaz sin
 * arrancar).
 * Desde: cualquiera.
 */
bool interfaz_entrada(interfaz_entrada_t e);

/* ================================================================== */
/* MEDICION (INDUCTANCE METER y QUALITY METER)                         */
/* ================================================================== */

typedef enum {
  INTERFAZ_MED_INDUCTANCIA = 0,   /* INDUCTANCE METER                   */
  INTERFAZ_MED_CALIDAD            /* QUALITY METER                      */
} interfaz_med_modo_t;

typedef enum {
  INTERFAZ_MED_FUERA_DE_RANGO = 0,   /* "OUT OF RANGE"                 */
  INTERFAZ_MED_SIN_INDUCTOR          /* "NO INDUCTOR"                  */
} interfaz_med_error_t;

/*
 * Resultado de una medicion. Cada campo se muestra con 4 cifras y el
 * prefijo que corresponda ("47.00 uH", "232.2 kHz"), solo si es finito y
 * esta en su rango (lo que entra en 4 cifras con los prefijos de ese
 * campo); si no, ese campo va con guiones (los demas se muestran igual).
 * Un modulo que no calcula un campo pone NAN.
 * Que muestra cada pantalla:
 *   INDUCTANCE METER: L (grande), f0, C, Rs.
 *   QUALITY METER:    Q (grande), Rs, f0, X_L, L.
 */
typedef struct {
  float l_h;        /* inductancia [H]:          1 nH .. 9999 H         */
  float f0_hz;      /* resonancia [Hz]:          1 Hz .. 9999 MHz       */
  float c_f;        /* capacitor usado [F]:      1 pF .. 9999 uF        */
  float rs_ohm;     /* resistencia serie [ohm]:  1 mohm .. 9999 ohm     */
  float q;          /* factor de calidad:        mayor que 0, hasta 9999
                       (menor que 1, con tres decimales: "0.850")      */
  float xl_ohm;     /* reactancia en f0 [ohm]:   1 mohm .. 9999 kohm    */
} interfaz_med_resultado_t;

/* Sin resultado dentro de este tiempo, la interfaz da la medicion por
 * perdida: llama a detener, muestra "NO RESPONSE" y vuelve a PRESS TO
 * MEASURE. PROVISORIO: hay que ajustarlo al barrido real. */
#define INTERFAZ_MED_TIMEOUT_MS   30000u

typedef struct {
  /*
   * Arranca una medicion. La interfaz la llama al pulsar PRESS TO
   * MEASURE. Tiene que volver enseguida: el barrido corre en el objeto
   * activo del modulo, que informa con interfaz_med_progreso y termina con
   * interfaz_med_resultado o interfaz_med_error (se pueden llamar ya desde
   * adentro de iniciar). Devuelve true si arranco; con false la franja
   * sigue en PRESS TO MEASURE y los campos quedan como estaban.
   */
  bool (*iniciar)(interfaz_med_modo_t modo);
  /*
   * Corta la medicion en curso. La interfaz la llama solo si vence
   * INTERFAZ_MED_TIMEOUT_MS. Despues, el modulo no tiene que publicar
   * nada de esa medicion (se descartaria igual). Puede ser NULL.
   */
  void (*detener)(void);
} interfaz_med_ops_t;

/*
 * Registra las operaciones de la medicion. El puntero tiene que seguir
 * valido (usar un static const). NULL desregistra. Un solo modulo a la
 * vez: el ultimo registro reemplaza al anterior.
 * Desde: principal.
 */
void interfaz_registrar_medicion(const interfaz_med_ops_t *ops);

/*
 * Progreso del barrido en curso, de 0 a 100 % (mas de 100 se toma como
 * 100). Devuelve false si no hay una medicion en curso (se descarta).
 * Desde: cualquiera.
 */
bool interfaz_med_progreso(uint8_t porciento);

/*
 * Termina la medicion en curso con un resultado: la pantalla pasa a
 * "MEASURED" con los valores. Devuelve false si no hay una medicion en
 * curso o r es NULL (se descarta).
 * Desde: cualquiera.
 */
bool interfaz_med_resultado(const interfaz_med_resultado_t *r);

/*
 * Termina la medicion en curso con un error: la pantalla muestra su texto
 * y todos los campos con guiones. Devuelve false si no hay una medicion
 * en curso o el error no existe.
 * Desde: cualquiera.
 */
bool interfaz_med_error(interfaz_med_error_t e);

/* ================================================================== */
/* ENCABEZADO: TEMPERATURA Y BATERIA                                   */
/* ================================================================== */

/* Una lectura de temperatura vale para mostrarse durante este tiempo */
#define INTERFAZ_TEMP_VIGENCIA_MS 5000u

/* Por encima de esta temperatura el numero se ve en rojo. Es el mismo
 * limite (Tupper) que main.c le pasa a tempINIT: si se cambia uno, hay que
 * cambiar el otro. */
#define INTERFAZ_TEMP_ALARMA_C    60

/*
 * Temperatura de la placa, en grados Celsius. Se acepta de -40 a 125
 * (el rango del MCP9808); NaN, infinitos o fuera de ese rango se
 * descartan (devuelve false) y no cuentan como lectura.
 * El encabezado alterna en el lugar de la bateria: 3 s la bateria y 1 s
 * la temperatura, en dos lineas 7x10 ("Temp" y debajo "23.5", con un
 * decimal y sin la unidad), solo si la ultima lectura aceptada tiene menos
 * de INTERFAZ_TEMP_VIGENCIA_MS; si no, queda la bateria.
 * Se ve con un decimal de -9.9 a 99.9 ("23.5") y, fuera de eso, entero
 * ("105", "-40"). Por encima de INTERFAZ_TEMP_ALARMA_C el numero va en
 * rojo.
 * Desde: cualquiera (en la placa: main.c, despues de tempREAD).
 */
bool interfaz_temperatura(float celsius);

/*
 * Estado de la bateria: nivel de 0 a 4 barras y si el adaptador esta
 * conectado (cargando: se muestra el rayo). La interfaz filtra el nivel
 * para que no titile (ui_bateria). nivel > 4: se descarta (false).
 * Desde: cualquiera (hoy: srv_bateria, cada 250 ms).
 */
bool interfaz_bateria(uint8_t nivel, bool cargando);

/* ================================================================== */
/* GENERADOR DE SENALES                                                */
/* ================================================================== */

typedef enum {
  INTERFAZ_GEN_SENO = 0,          /* "SINE"                             */
  INTERFAZ_GEN_CUADRADA,          /* "SQUARE"                           */
  INTERFAZ_GEN_TRIANGULAR,        /* "TRIANGLE"                         */
  INTERFAZ_GEN_FORMAS
} interfaz_gen_forma_t;

/* Rangos (PROVISORIOS hasta tener el hardware real; ui_config.h los toma
 * de aca) */
#define INTERFAZ_GEN_FREC_MIN_HZ     1u
#define INTERFAZ_GEN_FREC_MAX_HZ     1000000u
#define INTERFAZ_GEN_AMPL_MIN_MVPP   100u
#define INTERFAZ_GEN_AMPL_MAX_MVPP   10000u
#define INTERFAZ_GEN_OFFSET_MIN_MV   (-5000)
#define INTERFAZ_GEN_OFFSET_MAX_MV   5000

/*
 * Configuracion de la salida. El MULTIPLIER (paso de edicion de
 * FREQUENCY, x10^0 .. x10^5) es solo de la interfaz: no va aca.
 */
typedef struct {
  interfaz_gen_forma_t forma;
  uint32_t frecuencia_hz;         /* 1 .. 1 000 000 Hz                  */
  uint16_t amplitud_mvpp;         /* 100 .. 10 000 mVpp, de a 100       */
  int16_t  offset_mv;             /* -5000 .. 5000 mV, de a 100         */
} interfaz_gen_config_t;

typedef struct {
  /*
   * Deja cargada la configuracion con la salida apagada. La interfaz la
   * llama al confirmar un valor (PRESS TO CONFIRM). Con false, la
   * pantalla vuelve a la ultima configuracion aplicada.
   */
  bool (*aplicar)(const interfaz_gen_config_t *cfg);
  /*
   * Enciende la salida con esa configuracion (PRESS TO TURN ON). Con
   * false, sigue apagado: la franja vuelve a PRESS TO TURN ON.
   */
  bool (*encender)(const interfaz_gen_config_t *cfg);
  /*
   * Apaga la salida (PRESS TO TURN OFF). Con false, sigue encendido: la
   * franja sigue en PRESS TO TURN OFF y el foco, trabado.
   */
  bool (*apagar)(void);
} interfaz_gen_ops_t;

/*
 * Registra las operaciones del generador. El puntero tiene que seguir
 * valido (static const). NULL desregistra.
 * Desde: principal.
 */
void interfaz_registrar_generador(const interfaz_gen_ops_t *ops);

/*
 * El modulo informa que la salida cambio por su cuenta (por ejemplo, una
 * proteccion la apago). La pantalla pasa a ese estado (si se estaba
 * editando un valor, la edicion se descarta).
 * Desde: cualquiera.
 */
void interfaz_gen_estado(bool encendido);

/* Configuracion vigente: la ultima aplicada con exito (al arrancar, la
 * inicial: SINE, 1000 Hz, 1000 mVpp, 0 mV).
 * Desde: cualquiera. */
void interfaz_gen_config(interfaz_gen_config_t *cfg);

/* true si la salida esta encendida (segun la ultima operacion o el
 * ultimo interfaz_gen_estado). Desde: cualquiera. */
bool interfaz_gen_encendido(void);

/* ================================================================== */
/* AJUSTES (USER SETTINGS)                                             */
/* ================================================================== */
/*
 * Ajustes del usuario (pedido de Danmuse). Cada uno es un entero con su
 * rango y su paso, en una tabla (interfaz.c; la da
 * interfaz_ajuste_definicion): la pantalla USER SETTINGS muestra una fila
 * por ajuste. Se aplican en vivo (cada paso de la edicion llama a la
 * funcion registrada) y no se guardan: al arrancar valen los iniciales.
 *
 * HOY NINGUNO ACTUA: la placa no tiene hardware para regular el brillo
 * (PA8, LED_TFT_AUX, queda siempre encendido) ni buzzer. El stub
 * (stub_ajustes.c) registra los dos y solo los anota por USART2. Cuando
 * haya hardware, el modulo que lo maneje registra su funcion en lugar
 * del stub.
 *
 * USER SETTINGS se saca del menu sin tocar codigo: UI_MENU_AJUSTES en 0
 * (config_local.h o -DUI_MENU_AJUSTES=0; ver ui_config.h). Los ajustes
 * siguen existiendo, con sus valores iniciales.
 */
typedef enum {
  INTERFAZ_AJUSTE_BRILLO = 0,     /* "BRIGHTNESS": 0..100 %, de a 10;
                                     arranca en 100                     */
  INTERFAZ_AJUSTE_BUZZER,         /* "BUZZER": 0 = OFF, 1 = ON (el
                                     pitido al pulsar el encoder);
                                     arranca en ON                      */
  INTERFAZ_AJUSTES                /* cantidad                           */
} interfaz_ajuste_t;

/* Una fila de la tabla de ajustes */
typedef struct {
  const char *nombre;             /* el de la pantalla: "BRIGHTNESS"
                                     (hasta 11 caracteres)              */
  const char *unidad;             /* "%" ("" si no tiene)               */
  int32_t minimo;
  int32_t maximo;
  int32_t paso;                   /* los valores validos son minimo +
                                     k * paso, hasta maximo             */
  int32_t inicial;
  const char *const *textos;      /* NULL: el numero con la unidad
                                     ("70 %"); si no, un texto por valor
                                     valido ({ "OFF", "ON" })           */
} interfaz_ajuste_def_t;

/* Aplica un ajuste: devuelve true si pudo */
typedef bool (*interfaz_ajuste_aplicar_t)(int32_t valor);

/*
 * Registra la funcion que aplica un ajuste. La interfaz la llama:
 *  - enseguida, con el valor vigente, para que el modulo arranque igual
 *    que la pantalla;
 *  - en cada paso de la edicion (se aplica en vivo);
 *  - con cada interfaz_ajuste_poner aceptado.
 * Si devuelve false (o no hay funcion registrada), el valor queda como
 * estaba (la pantalla muestra el vigente) y la interfaz lo registra por
 * USART2. NULL desregistra. Devuelve false si el id no existe.
 * Desde: principal.
 */
bool interfaz_registrar_ajuste(interfaz_ajuste_t id, interfaz_ajuste_aplicar_t aplicar);

/*
 * Cambia un ajuste desde un modulo (por ejemplo, uno que lo lea de la
 * W25Q128 al arrancar). La interfaz lo aplica despues, desde el bucle
 * principal, con la funcion registrada, y si se aplico lo muestra. Si
 * llegan varios antes de que la interfaz los procese, vale el ultimo de
 * cada ajuste. Devuelve false si la interfaz no arranco, el id no existe
 * o el valor no es valido (fuera de rango o del paso).
 * Desde: cualquiera.
 */
bool interfaz_ajuste_poner(interfaz_ajuste_t id, int32_t valor);

/* Valor vigente: el ultimo que se aplico con exito (al arrancar, el
 * inicial). 0 si el id no existe. Desde: cualquiera. */
int32_t interfaz_ajuste_valor(interfaz_ajuste_t id);

/* Fila de la tabla (NULL si el id no existe). Desde: cualquiera. */
const interfaz_ajuste_def_t *interfaz_ajuste_definicion(interfaz_ajuste_t id);

#endif /* _INTERFAZ_H_ */
