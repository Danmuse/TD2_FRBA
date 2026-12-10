/*
 * sim_w25q128.c
 *
 * HAL_QSPI_* falsas y simulador de la W25Q128JV (ver sim_w25q128.h).
 *
 * Las HAL_QSPI_* siguen la logica de stm32f4xx_hal_qspi.c (STM32Cube FW_F4 V1.28.3, driver HAL 1.8.5):
 *  - __HAL_LOCK al entrar; si State no es READY devuelven HAL_BUSY;
 *  - si el periferico esta ocupado esperan el flag BUSY hasta el timeout y
 *    entonces dejan State = ERROR, ErrorCode |= TIMEOUT y devuelven
 *    HAL_ERROR (QSPI_WaitFlagStateUntilTimeout);
 *  - Receive y Transmit dejan State = READY al salir, aunque haya timeout;
 *  - Abort solo hace algo si State tiene el bit 0x2.
 * El QUADSPI queda ocupado despues de un HAL_QSPI_Command con fase de
 * datos (hasta el Receive o Transmit) y despues de un auto-polling que no
 * termino: igual que el de verdad.
 */

#include "sim_w25q128.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "stm32f4xx_hal.h"

/* Tiempos tipicos del datasheet de la W25Q128JV, en us */
#define T_PP_US     400u
#define T_SE_US     45000u
#define T_BE1_US    120000u
#define T_BE2_US    150000u
#define T_CE_US     40000000u
#define T_RST_US    30u
#define T_RES1_US   3u
#define F_QSPI_MHZ  45u      /* 180 MHz / (3 + 1) */
#define T_HAL_US    2u       /* lo que tarda la HAL en cada llamada */

sim_stats_t sim_stats;

static uint8_t s_mem[SIM_TAM];
static uint64_t s_us;

/* La Flash */
static struct {
  uint32_t jedec;
  bool     ausente;
  bool     wel;
  bool     power_down;
  bool     reset_habilitado;
  bool     colgada;           /* falla: BUSY no baja hasta un reset */
  uint64_t busy_hasta;
  uint64_t bloqueo_hasta;     /* tRST / tRES1 */
  uint8_t  sr2, sr3;
} f;

/* Fallas inyectadas */
static struct {
  uint32_t  busy_n;
  bool      bits;
  uint32_t  bits_dir;
  uint8_t   bits_mascara;
  uint32_t  dual_ini, dual_fin;
  uint8_t   dual_xor;
  bool      hal;
  sim_hal_t hal_llamada;
  uint32_t  hal_n;
  bool      lectura;
  uint8_t   lectura_op;
  uint32_t  lectura_dir;
  jmp_buf  *corte_salto;
  sim_op_t  corte_tipo;
  uint32_t  corte_n;
} falla;

static uint32_t s_ops_mod;        /* programas + borrados (falla de BUSY) */
static uint32_t s_ops[3];         /* por sim_op_t (cortes) */
static uint32_t s_llamadas[4];    /* por sim_hal_t */

/* El QUADSPI */
static struct {
  bool habilitado;
  bool ocupado;
  bool pendiente;                 /* comando con datos esperando Receive/Transmit */
  bool valido;
  QSPI_CommandTypeDef cmd;
} per;

/* ------------------------------------------------------------------ */

static void error(const char *fmt, ...)
{
  if (sim_stats.errores == 0u) {
    va_list ap;
    va_start(ap, fmt);
    (void)vsnprintf(sim_stats.primer_error, sizeof sim_stats.primer_error, fmt, ap);
    va_end(ap);
  }
  sim_stats.errores++;
}

uint8_t *sim_memoria(void) { return s_mem; }
uint64_t sim_us(void) { return s_us; }
void sim_avanzar_us(uint64_t us) { s_us += us; }

uint32_t HAL_GetTick(void)
{
  return (uint32_t)(s_us / 1000u);
}

void HAL_Delay(uint32_t Delay)
{
  s_us += ((uint64_t)Delay + 1u) * 1000u;   /* la HAL real espera Delay + 1 ms */
}

static void flash_defecto(void)
{
  f.wel = false;
  f.power_down = false;
  f.reset_habilitado = false;
  f.colgada = false;
  f.busy_hasta = 0u;
  f.bloqueo_hasta = 0u;
}

void sim_reiniciar(void)
{
  memset(s_mem, 0xFF, sizeof s_mem);
  memset(&f, 0, sizeof f);
  memset(&falla, 0, sizeof falla);
  memset(&per, 0, sizeof per);
  memset(&sim_stats, 0, sizeof sim_stats);
  memset(s_ops, 0, sizeof s_ops);
  memset(s_llamadas, 0, sizeof s_llamadas);
  s_ops_mod = 0u;
  s_us = 0u;
  f.jedec = 0xEF4018u;
  f.sr2 = 0x02u;   /* QE = 1, como sale de fabrica la -IQ */
  f.sr3 = 0x60u;   /* DRV = 11 */
  flash_defecto();
}

void sim_reencender(void)
{
  flash_defecto();
  memset(&per, 0, sizeof per);
  s_us += 1000u;
}

void sim_jedec(uint32_t id) { f.jedec = id; }
void sim_ausente(bool ausente) { f.ausente = ausente; }
void sim_falla_busy_colgado(uint32_t n_op) { falla.busy_n = n_op; }

void sim_falla_bits_en_uno(uint32_t dir, uint8_t mascara)
{
  falla.bits = true;
  falla.bits_dir = dir;
  falla.bits_mascara = mascara;
}

void sim_falla_dual(uint32_t ini, uint32_t fin, uint8_t xor_mascara)
{
  falla.dual_ini = ini;
  falla.dual_fin = fin;
  falla.dual_xor = xor_mascara;
}

void sim_falla_hal(sim_hal_t llamada, uint32_t n)
{
  falla.hal = true;
  falla.hal_llamada = llamada;
  falla.hal_n = s_llamadas[llamada] + n;
}

void sim_falla_lectura(uint8_t op, uint32_t dir)
{
  falla.lectura = true;
  falla.lectura_op = op;
  falla.lectura_dir = dir;
}

void sim_corte(sim_op_t tipo, uint32_t n, jmp_buf *salto)
{
  falla.corte_tipo = tipo;
  falla.corte_n = s_ops[tipo] + n;
  falla.corte_salto = salto;
}

bool sim_qspi_ocupado(void) { return per.ocupado; }

void sim_qspi_abort_registro(void)
{
  per.ocupado = false;
  per.pendiente = false;
}

void sim_qspi_reset_rcc(void)
{
  memset(&per, 0, sizeof per);
}

/* ------------------------------------------------------------------ */
/* La Flash                                                            */
/* ------------------------------------------------------------------ */

static bool ocupada(void)
{
  return f.colgada || s_us < f.busy_hasta;
}

static uint8_t sr1(void)
{
  const bool b = ocupada();
  return (uint8_t)((b ? 0x01u : 0x00u) | ((f.wel || b) ? 0x02u : 0x00u));
}

static void marcar(uint32_t ini, uint32_t n)
{
  const uint32_t fin = ini + n - 1u;
  if (!sim_stats.hubo_mod) {
    sim_stats.hubo_mod = true;
    sim_stats.dir_mod_min = ini;
    sim_stats.dir_mod_max = fin;
    sim_stats.ms_primera_mod = HAL_GetTick();
    return;
  }
  if (ini < sim_stats.dir_mod_min) {
    sim_stats.dir_mod_min = ini;
  }
  if (fin > sim_stats.dir_mod_max) {
    sim_stats.dir_mod_max = fin;
  }
}

static bool toca_cortar(sim_op_t tipo)
{
  s_ops[tipo]++;
  return falla.corte_salto != NULL && falla.corte_tipo == tipo && s_ops[tipo] == falla.corte_n;
}

static void cortar(void)
{
  jmp_buf *salto = falla.corte_salto;
  falla.corte_salto = NULL;
  longjmp(*salto, 1);
}

/* La operacion n de programa/borrado se cuelga (falla de BUSY) */
static bool toca_colgarse(void)
{
  s_ops_mod++;
  if (falla.busy_n != 0u && s_ops_mod == falla.busy_n) {
    f.colgada = true;
    return true;
  }
  return false;
}

static void borrar(uint8_t op, uint32_t dir)
{
  uint32_t tam;
  uint64_t t;
  switch (op) {
    case 0x20u: tam = 0x1000u;  t = T_SE_US;  break;
    case 0x52u: tam = 0x8000u;  t = T_BE1_US; break;
    case 0xD8u: tam = 0x10000u; t = T_BE2_US; break;
    default:    tam = SIM_TAM;  t = T_CE_US;  break;
  }
  if (!f.wel) {
    error("borrado %02Xh en 0x%06lX sin WEL", (unsigned)op, (unsigned long)dir);
    return;
  }
  f.wel = false;
  if (toca_colgarse()) {
    return;
  }
  switch (op) {
    case 0x20u: sim_stats.borrados_4k++;   break;
    case 0x52u: sim_stats.borrados_32k++;  break;
    case 0xD8u: sim_stats.borrados_64k++;  break;
    default:    sim_stats.borrados_chip++; break;
  }
  const uint32_t ini = dir & ~(tam - 1u);
  marcar(ini, tam);
  if (toca_cortar(SIM_OP_BORRADO)) {
    memset(&s_mem[ini], 0xFF, tam / 2u);
    cortar();
  }
  memset(&s_mem[ini], 0xFF, tam);
  f.busy_hasta = s_us + t;
}

static void programar(uint32_t dir, const uint8_t *tx, uint32_t n)
{
  if (!f.wel) {
    error("programa en 0x%06lX sin WEL", (unsigned long)dir);
    return;
  }
  f.wel = false;
  if (toca_colgarse()) {
    return;
  }
  sim_stats.programas++;
  if (n > 256u) {
    error("programa de %lu bytes en 0x%06lX", (unsigned long)n, (unsigned long)dir);
    n = 256u;
  }
  if ((dir & 0xFFu) + n > 256u) {
    error("programa de %lu bytes en 0x%06lX: cruza la pagina y vuelve al principio",
          (unsigned long)n, (unsigned long)dir);
  }
  const uint32_t pagina = dir & ~0xFFu;
  const bool corte = toca_cortar(SIM_OP_PROGRAMA);
  const uint32_t hasta = corte ? n / 2u : n;
  for (uint32_t i = 0u; i < hasta; i++) {
    const uint32_t a = pagina | ((dir + i) & 0xFFu);
    uint8_t v = tx[i];
    if ((s_mem[a] & tx[i]) != tx[i]) {
      error("programa en 0x%06lX sin borrar (habia 0x%02X, va 0x%02X)", (unsigned long)a,
            (unsigned)s_mem[a], (unsigned)tx[i]);
    }
    if (falla.bits && a == falla.bits_dir) {
      v |= falla.bits_mascara;
    }
    s_mem[a] &= v;
    marcar(a, 1u);
  }
  if (corte) {
    cortar();
  }
  f.busy_hasta = s_us + T_PP_US;
}

static void leer(uint8_t op, uint32_t dir, uint8_t *rx, uint32_t n)
{
  if (op == 0x03u) {
    sim_stats.lecturas_03++;
  } else if (op == 0x0Bu) {
    sim_stats.lecturas_0b++;
  } else {
    sim_stats.lecturas_3b++;
  }
  if (toca_cortar(SIM_OP_LECTURA)) {
    cortar();
  }
  for (uint32_t i = 0u; i < n; i++) {
    const uint32_t a = (dir + i) % SIM_TAM;   /* el contador vuelve a 0 al final */
    uint8_t v = s_mem[a];
    if (op == 0x3Bu && a >= falla.dual_ini && a < falla.dual_fin) {
      v ^= falla.dual_xor;
    }
    rx[i] = v;
  }
}

/* Forma de cada comando: con direccion, modo de datos y ciclos dummy */
typedef struct {
  uint8_t  op;
  bool     dir;
  uint32_t datos;
  uint32_t dummy;
} forma_t;

static const forma_t FORMAS[] = {
  {0x9Fu, false, QSPI_DATA_1_LINE, 0u},  {0x05u, false, QSPI_DATA_1_LINE, 0u},
  {0x35u, false, QSPI_DATA_1_LINE, 0u},  {0x15u, false, QSPI_DATA_1_LINE, 0u},
  {0x06u, false, QSPI_DATA_NONE, 0u},    {0x04u, false, QSPI_DATA_NONE, 0u},
  {0x66u, false, QSPI_DATA_NONE, 0u},    {0x99u, false, QSPI_DATA_NONE, 0u},
  {0xB9u, false, QSPI_DATA_NONE, 0u},    {0xABu, false, QSPI_DATA_NONE, 0u},
  {0xC7u, false, QSPI_DATA_NONE, 0u},    {0x60u, false, QSPI_DATA_NONE, 0u},
  {0x20u, true,  QSPI_DATA_NONE, 0u},    {0x52u, true,  QSPI_DATA_NONE, 0u},
  {0xD8u, true,  QSPI_DATA_NONE, 0u},    {0x02u, true,  QSPI_DATA_1_LINE, 0u},
  {0x03u, true,  QSPI_DATA_1_LINE, 0u},  {0x0Bu, true,  QSPI_DATA_1_LINE, 8u},
  {0x3Bu, true,  QSPI_DATA_2_LINES, 8u},
};

static bool validar(const QSPI_CommandTypeDef *c)
{
  const forma_t *fm = NULL;
  for (size_t i = 0u; i < sizeof FORMAS / sizeof FORMAS[0]; i++) {
    if (FORMAS[i].op == c->Instruction) {
      fm = &FORMAS[i];
    }
  }
  if (fm == NULL) {
    error("instruccion desconocida 0x%02lX", (unsigned long)c->Instruction);
    return false;
  }
  const bool ok = c->InstructionMode == QSPI_INSTRUCTION_1_LINE &&
                  c->AddressMode == (fm->dir ? QSPI_ADDRESS_1_LINE : QSPI_ADDRESS_NONE) &&
                  (!fm->dir || c->AddressSize == QSPI_ADDRESS_24_BITS) &&
                  (!fm->dir || c->Address < SIM_TAM) &&
                  c->AlternateByteMode == QSPI_ALTERNATE_BYTES_NONE &&
                  c->DataMode == fm->datos && c->DummyCycles == fm->dummy &&
                  (fm->datos == QSPI_DATA_NONE || c->NbData >= 1u) &&
                  c->DdrMode == QSPI_DDR_MODE_DISABLE && c->SIOOMode == QSPI_SIOO_INST_EVERY_CMD;
  if (!ok) {
    error("comando %02Xh mal armado (modos, direccion, dummy o datos)", (unsigned)fm->op);
  }
  return ok;
}

/* Una transaccion completa en el bus: la Flash la ve recien aca */
static void transaccion(const QSPI_CommandTypeDef *c, uint8_t *rx, const uint8_t *tx, uint32_t n)
{
  const uint8_t op = (uint8_t)c->Instruction;
  const uint64_t t0 = s_us;
  const uint32_t lineas = (c->DataMode == QSPI_DATA_2_LINES) ? 2u : 1u;
  const uint32_t ciclos = 8u + ((c->AddressMode != QSPI_ADDRESS_NONE) ? 24u : 0u) + c->DummyCycles +
                          (n * 8u) / lineas;
  s_us += T_HAL_US + (ciclos + F_QSPI_MHZ - 1u) / F_QSPI_MHZ;
  sim_stats.comandos++;

  if (rx != NULL) {
    memset(rx, 0xFF, n);   /* lo que se lee si nadie maneja la linea */
  }
  if (f.ausente) {
    return;
  }
  const bool habilitado = f.reset_habilitado;
  f.reset_habilitado = false;

  if (t0 < f.bloqueo_hasta) {
    error("comando %02Xh durante tRST o tRES1", (unsigned)op);
    return;
  }
  if (f.power_down && op != 0xABu) {
    error("comando %02Xh con la Flash en power-down", (unsigned)op);
    return;
  }
  if (ocupada() && op != 0x05u && op != 0x35u && op != 0x15u && op != 0x66u && op != 0x99u) {
    if (f.colgada) {
      sim_stats.ignorados_colgada++;
    } else {
      error("comando %02Xh con BUSY = 1", (unsigned)op);
    }
    return;
  }

  switch (op) {
    case 0x9Fu:
      for (uint32_t i = 0u; i < n && i < 3u; i++) {
        rx[i] = (uint8_t)(f.jedec >> (16u - 8u * i));
      }
      break;
    case 0x05u: memset(rx, sr1(), n);  break;
    case 0x35u: memset(rx, f.sr2, n);  break;
    case 0x15u: memset(rx, f.sr3, n);  break;
    case 0x06u: f.wel = true;          break;
    case 0x04u: f.wel = false;         break;
    case 0x66u: f.reset_habilitado = true; break;
    case 0x99u:
      if (!habilitado) {
        error("99h sin 66h justo antes");
        break;
      }
      f.wel = false;
      f.colgada = false;
      f.busy_hasta = 0u;
      f.bloqueo_hasta = s_us + T_RST_US;
      sim_stats.resets++;
      break;
    case 0xB9u: f.power_down = true; break;
    case 0xABu:
      if (f.power_down) {
        f.power_down = false;
        f.bloqueo_hasta = s_us + T_RES1_US;
      }
      break;
    case 0x02u: programar(c->Address, tx, n); break;
    case 0x03u:
    case 0x0Bu:
    case 0x3Bu: leer(op, c->Address, rx, n); break;
    default:    borrar(op, c->Address);      break;   /* 20h, 52h, D8h, C7h, 60h */
  }
}

/* ------------------------------------------------------------------ */
/* HAL_QSPI_*                                                          */
/* ------------------------------------------------------------------ */

static bool toca_falla_hal(sim_hal_t llamada)
{
  s_llamadas[llamada]++;
  if (falla.hal && falla.hal_llamada == llamada && s_llamadas[llamada] == falla.hal_n) {
    falla.hal = false;
    return true;
  }
  return false;
}

/* QSPI_WaitFlagStateUntilTimeout que no llega: pasa el tiempo y queda ERROR */
static HAL_StatusTypeDef vencer(QSPI_HandleTypeDef *h, uint32_t tick0, uint32_t timeout)
{
  const uint64_t limite = ((uint64_t)tick0 + timeout + 1u) * 1000u;
  if (s_us < limite) {
    s_us = limite;
  }
  h->State = HAL_QSPI_STATE_ERROR;
  h->ErrorCode |= HAL_QSPI_ERROR_TIMEOUT;
  return HAL_ERROR;
}

/* Espera del flag BUSY del QUADSPI */
static HAL_StatusTypeDef esperar_libre(QSPI_HandleTypeDef *h, uint32_t tick0, uint32_t timeout)
{
  return per.ocupado ? vencer(h, tick0, timeout) : HAL_OK;
}

HAL_StatusTypeDef HAL_QSPI_Init(QSPI_HandleTypeDef *h)
{
  const uint32_t tick0 = HAL_GetTick();
  if (h == NULL) {
    return HAL_ERROR;
  }
  if (h->State == HAL_QSPI_STATE_RESET) {
    h->Lock = HAL_UNLOCKED;
    h->Timeout = HAL_QSPI_TIMEOUT_DEFAULT_VALUE;   /* y MspInit */
  }
  const HAL_StatusTypeDef st = esperar_libre(h, tick0, h->Timeout);
  if (st == HAL_OK) {
    per.habilitado = true;
    h->ErrorCode = HAL_QSPI_ERROR_NONE;
    h->State = HAL_QSPI_STATE_READY;
  }
  return st;
}

HAL_StatusTypeDef HAL_QSPI_DeInit(QSPI_HandleTypeDef *h)
{
  if (h == NULL) {
    return HAL_ERROR;
  }
  per.habilitado = false;
  h->ErrorCode = HAL_QSPI_ERROR_NONE;
  h->State = HAL_QSPI_STATE_RESET;
  h->Lock = HAL_UNLOCKED;
  return HAL_OK;
}

HAL_StatusTypeDef HAL_QSPI_Command(QSPI_HandleTypeDef *h, QSPI_CommandTypeDef *cmd, uint32_t Timeout)
{
  const uint32_t tick0 = HAL_GetTick();
  HAL_StatusTypeDef st;
  if (h->Lock == HAL_LOCKED) {
    return HAL_BUSY;
  }
  h->Lock = HAL_LOCKED;
  if (h->State == HAL_QSPI_STATE_READY) {
    h->ErrorCode = HAL_QSPI_ERROR_NONE;
    h->State = HAL_QSPI_STATE_BUSY;
    st = esperar_libre(h, tick0, Timeout);
    if (st == HAL_OK) {
      if (!per.habilitado) {
        error("HAL_QSPI_Command con el QUADSPI sin inicializar");
      }
      if (toca_falla_hal(SIM_HAL_COMMAND)) {
        per.ocupado = true;   /* no llego TC: el periferico queda trabado */
        st = vencer(h, tick0, Timeout);
      } else {
        per.valido = validar(cmd);
        if (cmd->DataMode == QSPI_DATA_NONE) {
          if (per.valido) {
            transaccion(cmd, NULL, NULL, 0u);
          }
        } else {
          per.cmd = *cmd;
          per.pendiente = true;
          per.ocupado = true;
        }
        h->State = HAL_QSPI_STATE_READY;
      }
    }
  } else {
    st = HAL_BUSY;
  }
  h->Lock = HAL_UNLOCKED;
  return st;
}

static bool es_lectura(uint32_t op)
{
  return op == 0x9Fu || op == 0x05u || op == 0x35u || op == 0x15u || op == 0x03u || op == 0x0Bu ||
         op == 0x3Bu;
}

static HAL_StatusTypeDef transferir(QSPI_HandleTypeDef *h, uint8_t *p, uint32_t Timeout, bool rx)
{
  const uint32_t tick0 = HAL_GetTick();
  HAL_StatusTypeDef st = HAL_OK;
  if (h->Lock == HAL_LOCKED) {
    return HAL_BUSY;
  }
  h->Lock = HAL_LOCKED;
  if (h->State == HAL_QSPI_STATE_READY) {
    h->ErrorCode = HAL_QSPI_ERROR_NONE;
    if (p != NULL) {
      h->State = rx ? HAL_QSPI_STATE_BUSY_INDIRECT_RX : HAL_QSPI_STATE_BUSY_INDIRECT_TX;
      if (!per.pendiente) {
        error("%s sin un HAL_QSPI_Command con datos antes", rx ? "Receive" : "Transmit");
        st = vencer(h, tick0, Timeout);
      } else if (toca_falla_hal(rx ? SIM_HAL_RECEIVE : SIM_HAL_TRANSMIT)) {
        st = vencer(h, tick0, Timeout);   /* el periferico queda ocupado */
      } else if (rx && falla.lectura && per.cmd.Instruction == falla.lectura_op &&
                 per.cmd.Address == falla.lectura_dir) {
        falla.lectura = false;
        st = vencer(h, tick0, Timeout);
      } else {
        per.pendiente = false;
        per.ocupado = false;
        if (es_lectura(per.cmd.Instruction) != rx) {
          error("comando %02lXh con %s", (unsigned long)per.cmd.Instruction, rx ? "Receive" : "Transmit");
        } else if (per.valido) {
          transaccion(&per.cmd, rx ? p : NULL, rx ? NULL : p, per.cmd.NbData);
        }
      }
      h->State = HAL_QSPI_STATE_READY;   /* la HAL real lo deja en READY aunque falle */
    } else {
      h->ErrorCode |= HAL_QSPI_ERROR_INVALID_PARAM;
      st = HAL_ERROR;
    }
  } else {
    st = HAL_BUSY;
  }
  h->Lock = HAL_UNLOCKED;
  return st;
}

HAL_StatusTypeDef HAL_QSPI_Receive(QSPI_HandleTypeDef *h, uint8_t *pData, uint32_t Timeout)
{
  return transferir(h, pData, Timeout, true);
}

HAL_StatusTypeDef HAL_QSPI_Transmit(QSPI_HandleTypeDef *h, uint8_t *pData, uint32_t Timeout)
{
  return transferir(h, pData, Timeout, false);
}

HAL_StatusTypeDef HAL_QSPI_AutoPolling(QSPI_HandleTypeDef *h, QSPI_CommandTypeDef *cmd,
                                       QSPI_AutoPollingTypeDef *cfg, uint32_t Timeout)
{
  const uint32_t tick0 = HAL_GetTick();
  HAL_StatusTypeDef st;
  if (h->Lock == HAL_LOCKED) {
    return HAL_BUSY;
  }
  h->Lock = HAL_LOCKED;
  if (h->State == HAL_QSPI_STATE_READY) {
    h->ErrorCode = HAL_QSPI_ERROR_NONE;
    h->State = HAL_QSPI_STATE_BUSY_AUTO_POLLING;
    st = esperar_libre(h, tick0, Timeout);
    if (st == HAL_OK) {
      cmd->NbData = cfg->StatusBytesSize;
      if (!validar(cmd) || cmd->Instruction != 0x05u || cfg->StatusBytesSize != 1u ||
          cfg->Mask != 0x01u || cfg->Match != 0x00u || cfg->MatchMode != QSPI_MATCH_MODE_AND) {
        error("auto-polling que no espera BUSY = 0 en SR1");
      }
      per.ocupado = true;
      if (toca_falla_hal(SIM_HAL_AUTOPOLLING)) {
        st = vencer(h, tick0, Timeout);
      } else {
        const uint64_t limite = ((uint64_t)tick0 + Timeout + 1u) * 1000u;
        for (;;) {
          uint8_t s = 0u;
          transaccion(cmd, &s, NULL, 1u);
          if ((s & cfg->Mask) == cfg->Match) {
            per.ocupado = false;
            h->State = HAL_QSPI_STATE_READY;
            st = HAL_OK;
            break;
          }
          if (s_us >= limite) {
            st = vencer(h, tick0, Timeout);   /* queda en auto-polling */
            break;
          }
          s_us = (!f.colgada && f.busy_hasta > s_us && f.busy_hasta < limite) ? f.busy_hasta : limite;
        }
      }
    }
  } else {
    st = HAL_BUSY;
  }
  h->Lock = HAL_UNLOCKED;
  return st;
}

HAL_StatusTypeDef HAL_QSPI_Abort(QSPI_HandleTypeDef *h)
{
  if (((uint32_t)h->State & 0x2u) != 0u) {
    h->Lock = HAL_UNLOCKED;
    per.ocupado = false;
    per.pendiente = false;
    h->State = HAL_QSPI_STATE_READY;
  }
  return HAL_OK;
}

HAL_QSPI_StateTypeDef HAL_QSPI_GetState(const QSPI_HandleTypeDef *h)
{
  return h->State;
}

uint32_t HAL_QSPI_GetError(const QSPI_HandleTypeDef *h)
{
  return h->ErrorCode;
}
