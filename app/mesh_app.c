/* Modo mensajeria: une el nucleo de la malla (mesh/) con la radio, el teclado y la EEPROM.
 *
 * La configuracion del modem FSK del BK4819 procede del messenger de joaquimorg y kamilsss655.
 * SPDX-License-Identifier: AGPL-3.0-only */
#include <stddef.h>
#include <string.h>

#include "ARMCM0.h"
#include "app/app.h"
#include "app/chFrScanner.h"
#include "app/common.h"
#ifdef ENABLE_FMRADIO
	#include "app/fm.h"
#endif
#include "app/mesh_app.h"
#include "audio.h"
#include "driver/backlight.h"
#include "driver/bk4819.h"
#include "driver/eeprom.h"
#include "driver/system.h"
#include "driver/systick.h"
#include "external/printf/printf.h"
#include "functions.h"
#ifdef ENABLE_HAM
	#include "app/ham.h"
#else
	#include "mesh/aes256.h"
#endif
#include "mesh/fec.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#include "ui/lang.h"
#include "ui/mesh.h"
#include "ui/ui.h"

MeshUi       gMeshUi;
MeshSettings gMeshSettings;
MeshMessage  gMeshMessages[MESHAPP_MESSAGES];
uint8_t      gMeshMessageCount;

_Static_assert(sizeof(MeshSettings) == 32, "formato de EEPROM");
_Static_assert(sizeof(MeshChannel) == 48, "formato de EEPROM");

// La primera letra es la que sale con una pulsacion. 0xF1 es la enye (Latin-1)
const char *const gMeshKeys[10] = {
	" ", ".,?!-:/@", "abc", "def", "ghi", "jkl", "mno\xF1", "pqrs", "tuv", "wxyz"
};

static const char *const role_names[]  = { "CLIENT", "CLIENT_MUTE", "ROUTER" };
static const char *const hop_names[]   = { "1", "2", "3", "4", "5", "6", "7" };
static const char *const power_names[] = { "VFO", "EL 125mW", "UL 250mW", "VL 500mW", "L 1W", "M 2.5W", "H 5W" };
static const char *const modem_names[] = { "FSK 150", "FSK 300", "FSK 450", "FSK 700", "FFSK 1200", "FFSK 2400", "FSK 2400", "FSK 4800", "FSK 6300" };

#ifdef ENABLE_HAM
	#define NAME_LABEL L("Indicativo", "Callsign")
#else
	#define NAME_LABEL L("Nombre", "Name")
#endif
#define LIST(l, names, field, base) { l, names, ARRAY_SIZE(names), offsetof(MeshSettings, field), base }
const MeshMenuItem gMeshMenu[MESH_SET_COUNT] = {
	[MESH_SET_CHANNELS] = { L("Canales", "Channels"), NULL, 0, 0, 0 },
	[MESH_SET_FREQ]     = { L("Frecuencia", "Frequency"), NULL, 0, 0, 0 },
	[MESH_SET_POWER]    = LIST(L("Potencia", "Power"), power_names, power, 0),
	[MESH_SET_MODEM]    = LIST("Modem", modem_names, modem, MESH_MODEM_FSK150),
	[MESH_SET_FEC]      = { L("Correccion FEC", "FEC correction"), NULL, 0, MESH_FLAG_FEC, 0 },
	[MESH_SET_NAME]     = { NAME_LABEL, NULL, 0, 0, 0 },
	[MESH_SET_ROLE]     = LIST(L("Rol", "Role"), role_names, role, 0),
	[MESH_SET_HOPS]     = LIST(L("Saltos", "Hops"), hop_names, hops, 1),
	[MESH_SET_BEEP]     = { L("Aviso", "Alert"), NULL, 0, MESH_FLAG_BEEP, 0 },
	[MESH_SET_AUTO]     = { L("Autoarranque", "Autostart"), NULL, 0, MESH_FLAG_AUTOSTART, 0 }
};
_Static_assert(ARRAY_SIZE(role_names) == MESH_ROLE_COUNT && ARRAY_SIZE(hop_names) == MESH_HOPS_MAX
	&& ARRAY_SIZE(modem_names) == MESH_MODEM_COUNT, "listas de ajustes");

enum { AIR_MAX = MESH_FRAME_MAX + FEC_PARITY };

// REG_72 = baudios * 10,32444. REG_58 segun la nota de aplicacion del BK4819:
// <15:13> modo TX, <12:10> modo RX, <9:8> ganancia RX, <3:1> ancho RX, <0> activar
#define REG58(tx, rx, bw) (((tx) << 13) | ((rx) << 10) | (3u << 8) | ((bw) << 1) | 1u)
static const struct { uint16_t bps, reg72, reg58; } modems[MESH_MODEM_COUNT] = {
	{  150,  1549, REG58(0, 0, 0) },    // FSK directa
	{  300,  3097, REG58(0, 0, 0) },
	{  450,  4646, REG58(0, 0, 0) },
	{  700,  7227, REG58(0, 0, 0) },
	{ 1200, 12389, REG58(1, 7, 1) },    // FFSK 1200/1800
	{ 2400, 24778, REG58(3, 4, 4) },    // FFSK 1200/2400
	{ 2400, 24778, REG58(0, 0, 4) },    // FSK directa
	{ 4800, 49557, REG58(0, 0, 4) },    // por encima de lo que documenta el fabricante
	{ 6300, 65044, REG58(0, 0, 4) }     // el registro no da para mas de 6347
};

static uint8_t  rx_buf[AIR_MAX];
static uint8_t  rx_len;
static bool     rx_active;
static uint16_t rx_timer;
static int16_t  rx_rssi;
static bool     beep_pending;
extern volatile uint32_t gGlobalSysTickCounter;    // scheduler.c
#ifdef ENABLE_HAM
static bool     has_call;              // sin indicativo no se transmite nada
#endif

bool MESHAPP_IsActive(void)
{
	return gScreenToDisplay == DISPLAY_MESH;
}

bool MESHAPP_Urgent(void)
{
	return MESHAPP_IsActive() && rx_active && gMesh.bps >= 2400;
}

// ---------------------------------------------------------------- EEPROM

static void eeprom_write(uint16_t addr, const void *data, uint16_t len)
{
	for (uint16_t i = 0; i < len; i += 8)
		EEPROM_WriteBuffer(addr + i, (const uint8_t *)data + i, true);
}

static void save_settings(void)
{
	eeprom_write(MESH_EEPROM_ADDR, &gMeshSettings, sizeof(gMeshSettings));
}

static uint32_t noise32(void)
{	// bits bajos del medidor de ruido del receptor, mezclados con el temporizador
	uint32_t v = 0;
	for (unsigned int i = 0; i < 48; i++) {
		v = (v << 1) | (v >> 31);
		v ^= (BK4819_ReadRegister(BK4819_REG_65) & 0x7F) ^ (BK4819_ReadRegister(BK4819_REG_67) << 7) ^ SysTick->VAL;
		SYSTICK_DelayUs(977);
	}
	return v;
}

static void load_settings(void)
{
	MeshSettings *s = &gMeshSettings;

	EEPROM_ReadBuffer(MESH_EEPROM_ADDR, s, sizeof(*s));
	if (s->magic[0] != 'M' || s->magic[1] != 'S' || s->version != MESH_EEPROM_VERSION) {
		// primera vez: identidad al azar y un canal publico sin cifrar
		memset(s, 0, sizeof(*s));
		memset(gMesh.ch, 0, sizeof(gMesh.ch));
		s->magic[0] = 'M';
		s->magic[1] = 'S';
		s->version  = MESH_EEPROM_VERSION;
		s->flags    = MESH_FLAG_BEEP | MESH_FLAG_FEC;
		s->hops     = 3;
		s->modem    = MESH_MODEM_FFSK1200;
		strcpy(gMesh.ch[0].name, "Publico");
		gMesh.ch[0].flags = MESH_CH_ENABLED;
		eeprom_write(MESH_EEPROM_CHANNELS, gMesh.ch, sizeof(gMesh.ch));
	} else {
		for (unsigned int i = 0; i < MESH_CHANNELS; i++)
			EEPROM_ReadBuffer(MESH_EEPROM_CHANNELS + i * sizeof(MeshChannel), &gMesh.ch[i], sizeof(MeshChannel));
#ifdef ENABLE_HAM
		// los canales cifrados de la otra version aqui son huecos libres; en la EEPROM siguen
		// intactos mientras no se ocupen
		uint8_t enabled = 0;
		for (unsigned int i = 0; i < MESH_CHANNELS; i++) {
			if (gMesh.ch[i].flags & MESH_CH_ENCRYPTED)
				memset(&gMesh.ch[i], 0, sizeof(MeshChannel));
			enabled |= gMesh.ch[i].flags & MESH_CH_ENABLED;
		}
		if (!enabled) {
			strcpy(gMesh.ch[0].name, "Publico");
			gMesh.ch[0].flags = MESH_CH_ENABLED;
		}
#endif
	}

	const uint32_t noise = noise32();
	if (s->node_id == 0 || s->node_id == MESH_BROADCAST) {
		s->node_id    = (noise & 0x7FFFFFFF) | 0x100;
		s->boot_count = 0;
	}
	if (s->name[0] == 0 || (uint8_t)s->name[0] == 0xFF) {
		char name[12];
		sprintf(name, "K5-%04X", (unsigned int)(s->node_id & 0xFFFF));
		memcpy(s->name, name, MESH_NAME_LEN);
	}
#ifdef ENABLE_HAM
	{	// "EA1ABC-7" puede venir tambien de la otra version, con el SSID dentro del nombre
		char name[MESH_NAME_LEN + 1];
		const uint8_t ssid = s->ssid;
		memcpy(name, s->name, MESH_NAME_LEN);
		name[MESH_NAME_LEN] = 0;
		has_call = HAM_ParseCall(name, s->name, &s->ssid);
		if (has_call && s->ssid == 0 && ssid <= 15)
			s->ssid = ssid;
	}
#endif
	if (s->role >= MESH_ROLE_COUNT)            s->role  = MESH_CLIENT;
	if (s->hops < 1 || s->hops > MESH_HOPS_MAX) s->hops = 3;
	if (MESH_MODEM_ROW(s->modem) >= MESH_MODEM_COUNT) s->modem = MESH_MODEM_FFSK1200;
	if (s->power >= ARRAY_SIZE(power_names))   s->power = 0;
	s->boot_count++;
	save_settings();

	gMesh.first_packet_id = (s->boot_count << 14) | 1;
	gMesh.seed            = noise;
}

static void apply_settings(void)
{
	gMesh.node_id = gMeshSettings.node_id;
	memcpy(gMesh.name, gMeshSettings.name, MESH_NAME_LEN);
#ifdef ENABLE_HAM
	gMesh.ssid = gMeshSettings.ssid;
#endif
	gMesh.role = gMeshSettings.role;
	gMesh.hops = gMeshSettings.hops;
	gMesh.bps  = modems[MESH_MODEM_ROW(gMeshSettings.modem)].bps;
	gMesh.extra = (gMeshSettings.flags & MESH_FLAG_FEC) ? FEC_PARITY : 0;
}

bool MESHAPP_AutoStart(void)
{
	uint8_t head[8];
	EEPROM_ReadBuffer(MESH_EEPROM_ADDR, head, sizeof(head));
	return head[0] == 'M' && head[1] == 'S' && head[2] == MESH_EEPROM_VERSION && (head[3] & MESH_FLAG_AUTOSTART);
}

// ---------------------------------------------------------------- modem

static void configure_fsk(bool rx, uint8_t bytes)
{
	// Tone2 activado, ganancia 96
	BK4819_WriteRegister(BK4819_REG_70, (1u << 7) | (96u << 0));
	BK4819_WriteRegister(BK4819_REG_72, modems[MESH_MODEM_ROW(gMeshSettings.modem)].reg72);

	BK4819_WriteRegister(BK4819_REG_58, modems[MESH_MODEM_ROW(gMeshSettings.modem)].reg58);

	// sync distinto del messenger original (0x3072 0x576C), y otro para la malla HAM: el chip no
	// recibe lo que no lleve el suyo
#ifdef ENABLE_HAM
	BK4819_WriteRegister(BK4819_REG_5A, 0x4841);
	BK4819_WriteRegister(BK4819_REG_5B, 0x4D2B);
#else
	BK4819_WriteRegister(BK4819_REG_5A, 0x4D53);
	BK4819_WriteRegister(BK4819_REG_5B, 0x2B4B);
#endif
	BK4819_WriteRegister(BK4819_REG_5C, 0x5625);                    // sin CRC del chip

	// aviso cada 4 palabras; el FIFO de recepcion tiene 8 (el de transmision, 128)
	BK4819_WriteRegister(BK4819_REG_5E, (64u << 3) | (4u << 0));
	BK4819_WriteRegister(BK4819_REG_5D, (bytes - 1u) << 8);

	// preambulo de 16 bytes al transmitir, sync de 4 bytes
	// A 300 baudios o menos, el mezclador de bits del chip (<13>): sin el, un tramo largo de bits iguales
	// deja la portadora quieta tanto tiempo que el receptor pierde la referencia
	const uint16_t reg59 = ((gMesh.bps <= 300) << 13) | ((rx ? 0u : 15u) << 4) | (1u << 3);
	BK4819_WriteRegister(BK4819_REG_59, (3u << 14) | reg59);        // vaciar los FIFO
	BK4819_WriteRegister(BK4819_REG_59, reg59);
	BK4819_WriteRegister(BK4819_REG_02, 0);
}

void MESHAPP_EnableRx(void)
{
	rx_active = false;
	rx_len    = 0;
	configure_fsk(true, AIR_MAX);
	BK4819_FskEnableRx();
}

static void read_fifo(unsigned int words)
{
	while (words--) {
		const uint16_t w = BK4819_ReadRegister(BK4819_REG_5F);
		if (rx_len + 1 < AIR_MAX) {
			rx_buf[rx_len++] = w & 0xFF;
			rx_buf[rx_len++] = w >> 8;
		}
	}
}

// Mira si lo recibido hasta ahora ya es una trama completa. La FEC no hay que configurarla en
// el receptor: se prueba primero tal cual y, si no, corrigiendo. Asi se arregla tambien el byte
// de longitud, que sin corregir no diria donde acaba la trama
static bool try_frame(void)
{
	static uint8_t f[AIR_MAX];
	const uint8_t len = rx_len;

	memcpy(f, rx_buf, len);
	uint8_t n = 0;
	if (MESH_FrameOk(f, len))
		n = len;
	else if (len >= 24 + FEC_PARITY && FEC_Decode(f, len) && MESH_FrameOk(f, len - FEC_PARITY))
		n = len - FEC_PARITY;
	if (n == 0)
		return false;
	MESHAPP_EnableRx();                    // el receptor queda listo antes de procesarla
	MESH_Receive(f, n, rx_rssi);
	return true;
}

void MESHAPP_HandleInterrupt(uint16_t bits)
{
	if (bits & BK4819_REG_02_FSK_RX_SYNC) {
		rx_active = true;
		rx_len    = 0;
		rx_timer  = (AIR_MAX + 8u) * 800u / gMesh.bps + 20u;
		rx_rssi   = (int16_t)(BK4819_GetRSSI() / 2) - 160;
	}
	if (!rx_active) {	// restos de una trama descartada: vaciarlos para no descolocar la siguiente
		if (bits & BK4819_REG_02_FSK_FIFO_ALMOST_FULL)
			MESHAPP_EnableRx();
		return;
	}

	if (bits & (BK4819_REG_02_FSK_FIFO_ALMOST_FULL | BK4819_REG_02_FSK_RX_FINISHED)) {
		read_fifo(4);
		if (try_frame())
			return;
	}
	if (rx_len >= AIR_MAX || (bits & BK4819_REG_02_FSK_RX_FINISHED))
		MESHAPP_EnableRx();                // irrecuperable
}

// Portadora por nivel de senal: no depende del silenciador y ve tambien el preambulo, o una trama ya
// empezada. Lo que se puede leer en FSK sube bastante mas de 6 dB sobre el ruido. En medios dB
enum { CARRIER_RISE = 12, FLOOR_WAIT = 20, CARRIER_MAX = 6000 };
static uint32_t rssi_floor;            // ruido de fondo, x256; 0: sin medir
static uint8_t  floor_wait;            // ticks sin medir, mientras el receptor se asienta
static uint16_t carrier_ticks;         // ticks seguidos con portadora

static bool carrier(void)
{
	return BK4819_GetRSSI() > (rssi_floor >> 8) + CARRIER_RISE;
}

static void track_floor(void)
{
	if (floor_wait) {
		floor_wait--;
		return;
	}
	if (rx_active)
		return;
	const uint32_t rssi = BK4819_GetRSSI() << 8;
	if (rssi_floor && rssi > rssi_floor + (CARRIER_RISE << 8)) {
		if (++carrier_ticks < CARRIER_MAX)
			return;
		rssi_floor = 0;                // un minuto sin un hueco no es una trama: pasa a ser el ruido
	}
	carrier_ticks = 0;
	if (rssi_floor == 0)
		rssi_floor = rssi;
	else
		rssi_floor += ((int32_t)(rssi - rssi_floor)) / 64;
}

bool MESH_HAL_Busy(void)
{
	if (rx_active)
		return true;
	for (unsigned int i = 0; rssi_floor && carrier(); i++) {
		if (i == 2)                    // tres lecturas seguidas: no es un pico suelto
			return true;
		SYSTEM_DelayMs(2);
	}
	// Puede ser alguien hablando: se espera. Tras 5 minutos seguidos es interferencia
	return gEeprom.SQUELCH_LEVEL > 0 && g_SquelchLost && gMeshUi.busy < MESH_BUSY_MAX;
}

uint32_t MESH_HAL_Now(void)
{
	return gGlobalSysTickCounter;
}

void MESH_HAL_Send(const uint8_t *data, uint8_t len)
{
	uint8_t frame[AIR_MAX];
#ifdef ENABLE_HAM
	if (!has_call)
		return;
#endif
	memcpy(frame, data, len);
	if (gMeshSettings.flags & MESH_FLAG_FEC) {
		FEC_Encode(frame, len);
		len += FEC_PARITY;
	}

	RADIO_PrepareTX();
	if (gCurrentFunction != FUNCTION_TRANSMIT) {	// frecuencia no permitida, bateria baja...
		RADIO_SetVfoState(VFO_STATE_NORMAL);
		gMeshUi.tx_blocked = true;
		MESHAPP_EnableRx();
		gUpdateDisplay = true;
		return;
	}
	gMeshUi.tx_blocked = false;
	gMuteMic = true;
	SYSTEM_DelayMs(20);

	const uint16_t css  = BK4819_ReadRegister(BK4819_REG_51);
	const uint16_t dev  = BK4819_ReadRegister(BK4819_REG_40);
	const uint16_t filt = BK4819_ReadRegister(BK4819_REG_2B);
	const uint8_t  bw   = gCurrentVfo->CHANNEL_BANDWIDTH;

	BK4819_WriteRegister(BK4819_REG_51, 0);
	BK4819_WriteRegister(BK4819_REG_40, (dev & 0xF000) |
		(bw == BK4819_FILTER_BW_WIDE ? 1300 : bw == BK4819_FILTER_BW_NARROW ? 1200 : 850));
	BK4819_WriteRegister(BK4819_REG_2B, (1u << 2) | (1u << 0));   // sin filtro de 300 Hz ni preenfasis

	configure_fsk(false, len);
	SYSTEM_DelayMs(60);
	for (unsigned int i = 0; i < len; i += 2)
		BK4819_WriteRegister(BK4819_REG_5F, (frame[i + 1] << 8) | frame[i]);
	BK4819_FskEnableTx();

	// el doble de lo que deberia tardar, por si el chip no avisa del final
	for (unsigned int t = (len + 20u) * 16000u / gMesh.bps / 5u; t; t--) {
		SYSTEM_DelayMs(5);
		if (BK4819_ReadRegister(BK4819_REG_0C) & 1u) {
			BK4819_WriteRegister(BK4819_REG_02, 0);
			if (BK4819_ReadRegister(BK4819_REG_02) & BK4819_REG_02_FSK_TX_FINISHED)
				break;
		}
	}
	SYSTEM_DelayMs(20);

	BK4819_WriteRegister(BK4819_REG_59, 0);
	BK4819_WriteRegister(BK4819_REG_40, dev);
	BK4819_WriteRegister(BK4819_REG_2B, filt);
	BK4819_WriteRegister(BK4819_REG_51, css);

	APP_EndTransmission(false);            // acaba en RADIO_SetupRegisters, que reactiva la recepcion FSK
	FUNCTION_Select(FUNCTION_FOREGROUND);
	RADIO_SetVfoState(VFO_STATE_NORMAL);
	gMuteMic      = false;
	g_SquelchLost = false;
	gMeshUi.busy  = 0;
	floor_wait    = FLOOR_WAIT;
}

// ---------------------------------------------------------------- entrar y salir

// La malla usa una sola frecuencia, en simplex, FM y sin subtonos. Solo se cambia la copia en
// RAM del VFO: al salir se recarga de la EEPROM
static void tune(void)
{
	gEeprom.RX_VFO = gEeprom.TX_VFO;
	RADIO_SelectVfos();
	gEeprom.RX_VFO = gEeprom.TX_VFO;
	gRxVfo = gCurrentVfo = gTxVfo;

	const uint8_t  power = gMeshSettings.power ? gMeshSettings.power - 1 : gTxVfo->OUTPUT_POWER;
	const uint8_t  bw    = gTxVfo->CHANNEL_BANDWIDTH;
	const uint32_t freq  = gMeshSettings.frequency ? gMeshSettings.frequency : gTxVfo->pRX->Frequency;
	RADIO_InitInfo(gTxVfo, gTxVfo->CHANNEL_SAVE, freq);
	gTxVfo->OUTPUT_POWER      = power;
	gTxVfo->CHANNEL_BANDWIDTH = bw;
	RADIO_ConfigureSquelchAndOutputPower(gTxVfo);
	rssi_floor = 0;                        // otra frecuencia, otro ruido
	floor_wait = FLOOR_WAIT;
}

static void retune(void)
{
	RADIO_ConfigureChannel(gEeprom.TX_VFO, VFO_CONFIGURE_RELOAD);
	tune();
	gMeshUi.tx_blocked = false;
	g_SquelchLost      = false;
	RADIO_SetupRegisters(true);            // reactiva tambien la recepcion FSK
}

void MESHAPP_Enter(void)
{
	if (gScanStateDir != SCAN_OFF)
		CHFRSCANNER_Stop();
#ifdef ENABLE_FMRADIO
	if (gFmRadioMode)
		FM_TurnOff();
#endif
	gMonitor = false;
	// que ningun cambio pendiente de la pantalla principal pise el VFO de la malla
	gFlagReconfigureVfos  = false;
	gVfoConfigureMode     = VFO_CONFIGURE_NONE;
	gRequestDisplayScreen = DISPLAY_INVALID;

	load_settings();
	apply_settings();

	tune();

	memset(&gMeshUi, 0, sizeof(gMeshUi));
	gMeshUi.to  = MESH_BROADCAST;
	gMeshUi.key = 0xFF;
	while (gMeshUi.channel < MESH_CHANNELS - 1 && !(gMesh.ch[gMeshUi.channel].flags & MESH_CH_ENABLED))
		gMeshUi.channel++;
	beep_pending = false;

	GUI_SelectNextDisplay(DISPLAY_MESH);
	g_SquelchLost = false;
	RADIO_SetupRegisters(true);
	MESH_Start();
}

static void leave(void)
{
	rx_active = false;
	GUI_SelectNextDisplay(DISPLAY_MAIN);
	BK4819_WriteRegister(BK4819_REG_70, 0);
	BK4819_WriteRegister(BK4819_REG_58, 0);
	RADIO_ConfigureChannel(gEeprom.TX_VFO, VFO_CONFIGURE_RELOAD);
	RADIO_SelectVfos();
	RADIO_SetupRegisters(true);
}

// ---------------------------------------------------------------- avisos del nucleo

static MeshMessage *new_message(void)
{
	if (gMeshMessageCount == MESHAPP_MESSAGES)
		memmove(&gMeshMessages[0], &gMeshMessages[1], sizeof(gMeshMessages) - sizeof(gMeshMessages[0]));
	else
		gMeshMessageCount++;
	MeshMessage *m = &gMeshMessages[gMeshMessageCount - 1];
	memset(m, 0, sizeof(*m));
	return m;
}

void MESH_OnText(uint8_t channel, uint32_t from, bool direct, uint8_t hops, const char *text)
{
	MeshMessage *m = new_message();
	m->from    = from;
	m->channel = channel;
	m->direct  = direct;
	m->hops    = hops;
	strncpy(m->text, text, MESH_TEXT_MAX);

	// nunca se cambia de canal solo: lo siguiente que se escriba podria salir sin cifrar
	if (channel == gMeshUi.channel)
		gMeshUi.scroll = 0;
	else
		gMeshUi.unread |= 1u << channel;
	beep_pending = (gMeshSettings.flags & MESH_FLAG_BEEP) != 0;
	BACKLIGHT_TurnOn();
	gUpdateDisplay = true;
}

void MESH_OnStatus(uint32_t id, MeshStatus status)
{
	for (unsigned int i = 0; i < gMeshMessageCount; i++)
		if (gMeshMessages[i].from == 0 && gMeshMessages[i].id == id)
			gMeshMessages[i].status = status;
	gUpdateDisplay = true;
}

void MESH_OnNodesChanged(void)
{
	gUpdateDisplay = true;
}

void MESHAPP_NodeName(uint32_t id, char *out)
{
	const MeshNode *n = MESH_FindNode(id);
	if (id == MESH_BROADCAST)
		strcpy(out, L("TODOS", "ALL"));
	else if (n && n->name[0])
		strcpy(out, n->name);
	else
		sprintf(out, "!%04X", (unsigned int)(id & 0xFFFF));
}

// ---------------------------------------------------------------- cada 10 ms

void MESHAPP_TimeSlice10ms(void)
{
	if (rx_active && --rx_timer == 0)
		MESHAPP_EnableRx();                // sync falso o trama cortada
	track_floor();

	if (!g_SquelchLost || gEeprom.SQUELCH_LEVEL == 0) {
		if (gMeshUi.busy >= MESH_BUSY_WARN)
			gUpdateDisplay = true;
		gMeshUi.busy = 0;
	} else if (gMeshUi.busy < MESH_BUSY_MAX && ++gMeshUi.busy == MESH_BUSY_WARN)
		gUpdateDisplay = true;

	if (gMeshUi.key != 0xFF) {
		if (--gMeshUi.timer == 0) {
			gMeshUi.key    = 0xFF;
			gUpdateDisplay = true;
		} else if (gMeshUi.timer % 10 == 0)
			gUpdateDisplay = true;
	}

	if (gSerialConfigCountDown_500ms > 0)
		return;                            // programando por el cable

	if (beep_pending && !MESH_HAL_Busy()) {
		beep_pending = false;
		AUDIO_PlayBeep(BEEP_880HZ_200MS);
		floor_wait = FLOOR_WAIT;
		MESHAPP_EnableRx();                // el pitido usa los mismos registros de tono
	}

	MESH_Tick();
}

// ---------------------------------------------------------------- teclado

char MESHAPP_KeyChar(uint8_t key, uint8_t index)
{	// tras las letras, la ultima opcion de cada tecla es su numero
	const char *s = gMeshKeys[key];
	const uint8_t n = strlen(s);
	char c = (index < n) ? s[index] : (index == n) ? '0' + key : 0;
	if (gMeshUi.keyboard == MESH_KB_UPPER && ((c >= 'a' && c <= 'z') || (uint8_t)c == 0xF1))
		c -= 0x20;                         // vale tambien para la enye en Latin-1
	return c;
}

uint8_t MESHAPP_TextLimit(void)
{
	static const uint8_t limit[] = { MESH_TEXT_MAX,
#ifdef ENABLE_HAM
		MESH_NODE_NAME,
#else
		MESH_NAME_LEN,
#endif
		MESH_CH_NAME_LEN, 10, MESH_PHRASE_LEN };   // por MeshEdit
	return limit[gMeshUi.edit];
}

static void insert_char(char c)
{
	MeshUi *u = &gMeshUi;
	const uint8_t len = strlen(u->text);
	if (len >= MESHAPP_TextLimit())
		return;
	memmove(&u->text[u->pos + 1], &u->text[u->pos], len - u->pos + 1);
	u->text[u->pos++] = c;
}

static void type_key(uint8_t key)
{
	MeshUi *u = &gMeshUi;
	if (u->keyboard == MESH_KB_NUMBER || u->edit == MESH_ED_FREQ) {
		insert_char('0' + key);
		return;
	}
	if (u->key == key && u->pos > 0) {
		if (MESHAPP_KeyChar(key, ++u->letter) == 0)
			u->letter = 0;
		u->text[u->pos - 1] = MESHAPP_KeyChar(key, u->letter);
	} else {
		if (strlen(u->text) >= MESHAPP_TextLimit())
			return;
		u->letter = 0;
		insert_char(MESHAPP_KeyChar(key, 0));
	}
	u->key   = key;
	u->timer = MESH_KEY_TIMEOUT;
}

static void open_editor(uint32_t to)
{
	gMeshUi.to     = to;
	gMeshUi.screen = MESH_SCR_EDIT;
	gMeshUi.pos    = strlen(gMeshUi.text);
	gMeshUi.key    = 0xFF;
}

static void start_edit(MeshEdit what, const char *text, uint8_t len)
{
	memset(gMeshUi.text, 0, sizeof(gMeshUi.text));
	memcpy(gMeshUi.text, text, len);
	gMeshUi.edit = what;
	open_editor(MESH_BROADCAST);
}

#ifdef ENABLE_HAM
static void edit_call(void)
{
	char name[MESH_NODE_NAME + 1] = "";
	uint8_t n = has_call ? MESH_OwnName(name) : 0;
	start_edit(MESH_ED_NAME, name, n);
	gMeshUi.keyboard = MESH_KB_UPPER;
}
#endif

// Escribir un mensaje. En la version HAM, lo primero es el indicativo
static void write_to(uint32_t to)
{
#ifdef ENABLE_HAM
	if (!has_call) {
		edit_call();
		return;
	}
#endif
	// un borrador solo sigue en el canal donde se empezo
	MeshUi *u = &gMeshUi;
	if (gMesh.ch[u->draft].flags & MESH_CH_ENABLED) {
		if (u->text[0])
			u->channel = u->draft;
	} else
		u->text[0] = 0;
	u->draft = u->channel;
	open_editor(to);
}

#ifndef ENABLE_HAM
// Clave a partir de una frase: K = K xor AES-CTR(K), muchas veces, para que probar frases cueste.
// La web hace exactamente lo mismo (phraseKey)
static void phrase_key(uint8_t key[32], const char *text, uint8_t len)
{
	uint8_t k[32], iv[16];
	memset(key, 0, 32);
	memcpy(key, text, len);
	for (uint32_t n = 0; n < MESH_PHRASE_ROUNDS; n++) {
		memset(iv, 0, sizeof(iv));
		memcpy(iv, &n, 4);
		memcpy(k, key, 32);
		AES256_CTR(k, iv, key, 32);
	}
}

#endif

static void save_channel(void)
{
	const uint8_t i = gMeshUi.ch;
	eeprom_write(MESH_EEPROM_CHANNELS + i * sizeof(MeshChannel), &gMesh.ch[i], sizeof(MeshChannel));
}

// "433.5" -> 43350000 (unidades de 10 Hz). Vacio = 0
static bool parse_frequency(const char *s, uint32_t *out)
{
	uint32_t v = 0;
	int      decimals = -1;
	if (*s == 0) {
		*out = 0;
		return true;
	}
	for (; *s; s++) {
		if (*s == '.') {
			if (decimals >= 0)
				return false;
			decimals = 0;
			continue;
		}
		if (decimals >= 5 || v > 13000000)
			return false;
		v = v * 10 + (*s - '0');
		if (decimals >= 0)
			decimals++;
	}
	for (decimals = decimals < 0 ? 0 : decimals; decimals < 5; decimals++) {
		if (v > 13000000)
			return false;
		v *= 10;
	}
	*out = v;
	return (v >= 1800000 && v < 63000000) || (v >= 84000000 && v <= 130000000);
}

static void close_edit(void)
{
	gMeshUi.screen  = (gMeshUi.edit == MESH_ED_CH_NAME || gMeshUi.edit == MESH_ED_CH_KEY) ? MESH_SCR_CHANNEL : MESH_SCR_SETTINGS;
	gMeshUi.edit    = MESH_ED_TEXT;
	gMeshUi.text[0] = 0;
}

static void accept_edit(void)
{
	MeshUi      *u = &gMeshUi;
	MeshChannel *c = &gMesh.ch[u->ch];
	const uint8_t len = strlen(u->text);
	bool     ok = len > 0;
	uint32_t v  = 0;

	switch (u->edit) {
	case MESH_ED_NAME:
#ifdef ENABLE_HAM
		ok = HAM_ParseCall(u->text, gMeshSettings.name, &gMeshSettings.ssid);
		has_call |= ok;
		if (ok) {
#else
		if (ok) {
			memset(gMeshSettings.name, 0, MESH_NAME_LEN);
			memcpy(gMeshSettings.name, u->text, len);
#endif
			apply_settings();
			save_settings();
#ifdef ENABLE_HAM
			MESH_Announce();
#endif
		}
		break;
	case MESH_ED_CH_NAME:
		if (ok) {	// ponerle nombre lo activa
			memset(c->name, 0, sizeof(c->name));
			memcpy(c->name, u->text, len);
			c->flags |= MESH_CH_ENABLED;
			save_channel();
		}
		break;
	case MESH_ED_FREQ:
		ok = parse_frequency(u->text, &v);
		if (ok) {
			gMeshSettings.frequency = v;
			save_settings();
			retune();
		}
		break;
#ifndef ENABLE_HAM
	default:
		if (ok) {
			UI_DisplayMeshBusy();              // tarda un par de segundos
			phrase_key(c->key, u->text, len);
			c->flags |= MESH_CH_ENCRYPTED;
		} else {	// vacia: sin cifrar
			memset(c->key, 0, sizeof(c->key));
			c->flags &= ~MESH_CH_ENCRYPTED;
		}
		c->phrase = ok;
		save_channel();
		ok = true;
		break;
#endif
	}
	if (ok)
		close_edit();
	else
		gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
}

static void send_text(void)
{
	MeshUi *u = &gMeshUi;
	const uint32_t id = MESH_SendText(u->channel, u->to, u->text);
	if (id == 0) {	// vacio, o demasiados envios en cola
		gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
		return;
	}
	MeshMessage *m = new_message();
	m->id      = id;
	m->peer    = u->to;
	m->direct  = u->to != MESH_BROADCAST;
	m->channel = u->channel;
	m->status  = MESH_ST_SENDING;
	strcpy(m->text, u->text);
	u->text[0] = 0;
	u->to      = MESH_BROADCAST;
	u->scroll  = 0;
	u->screen  = MESH_SCR_CHAT;
}

static void keys_editor(KEY_Code_t key, bool held)
{
	MeshUi *u = &gMeshUi;

	if (key <= KEY_9) {
		if (held) {	// pulsacion larga: el numero, directamente
			u->key = 0xFF;
			insert_char('0' + key);
		} else
			type_key(key);
		return;
	}
	u->key = 0xFF;                         // cualquier otra tecla fija la letra

	switch (key) {
	case KEY_STAR:
		if (u->edit == MESH_ED_FREQ)
			insert_char('.');
		else if (held)
			u->help = true;
		else
			u->keyboard = (u->keyboard + 1) % MESH_KB_COUNT;
		break;
	case KEY_F:
		if (held) {
			u->text[0] = 0;
			u->pos     = 0;
		} else if (u->pos > 0) {
			u->pos--;
			memmove(&u->text[u->pos], &u->text[u->pos + 1], strlen(&u->text[u->pos]));
		}
		break;
	case KEY_UP:
		if (u->pos > 0)
			u->pos--;
		break;
	case KEY_DOWN:
		if (u->text[u->pos])
			u->pos++;
		break;
	case KEY_MENU:
		if (u->edit != MESH_ED_TEXT)
			accept_edit();
		else if (held) {
			u->cursor = 0;
			u->screen = MESH_SCR_NODES;
		} else
			send_text();
		break;
	case KEY_EXIT:
		if (u->edit != MESH_ED_TEXT)
			close_edit();
		else
			u->screen = MESH_SCR_CHAT;     // el borrador se conserva
		break;
	default:
		break;
	}
}

static void change_channel(int8_t dir)
{
	uint8_t c = gMeshUi.channel;
	do {
		c = (c + MESH_CHANNELS + dir) % MESH_CHANNELS;
	} while (c != gMeshUi.channel && !(gMesh.ch[c].flags & MESH_CH_ENABLED));
	gMeshUi.channel = c;
	gMeshUi.scroll  = 0;
}

static void keys_chat(KEY_Code_t key)
{
	MeshUi *u = &gMeshUi;
	switch (key) {
	case KEY_MENU:  write_to(u->to);    break;
	case KEY_UP:    change_channel(1);  break;
	case KEY_DOWN:  change_channel(-1); break;
	case KEY_SIDE1:
		if (u->scroll + 1 < gMeshMessageCount)
			u->scroll++;
		break;
	case KEY_SIDE2:
		if (u->scroll > 0)
			u->scroll--;
		break;
	case KEY_STAR:  u->cursor = 0; u->screen = MESH_SCR_NODES;    break;
	case KEY_F:     u->cursor = 0; u->screen = MESH_SCR_SETTINGS; break;
	case KEY_EXIT:  leave(); break;
	default:        break;
	}
}

static uint8_t node_count(void)
{
	uint8_t n = 0;
	while (n < MESH_NODES && gMeshNodes[n].id)
		n++;
	return n;
}

static void move_cursor(KEY_Code_t key, uint8_t rows)
{
	if (key == KEY_UP)
		gMeshUi.cursor = (gMeshUi.cursor + rows - 1) % rows;
	else if (key == KEY_DOWN)
		gMeshUi.cursor = (gMeshUi.cursor + 1) % rows;
}

static void keys_nodes(KEY_Code_t key)
{	// la fila 0 es TODOS
	move_cursor(key, node_count() + 1);
	if (key == KEY_MENU)
		write_to(gMeshUi.cursor ? gMeshNodes[gMeshUi.cursor - 1].id : MESH_BROADCAST);
	else if (key == KEY_EXIT)
		gMeshUi.screen = MESH_SCR_CHAT;
}

static void keys_settings(KEY_Code_t key)
{
	MeshSettings *s = &gMeshSettings;
	MeshUi       *u = &gMeshUi;
	const MeshMenuItem *item = &gMeshMenu[u->cursor];
	uint8_t      *value = (uint8_t *)s + item->arg;

	if (u->dropdown) {
		if (key == KEY_UP)
			u->option = (u->option + item->count - 1) % item->count;
		else if (key == KEY_DOWN)
			u->option = (u->option + 1) % item->count;
		else if (key == KEY_EXIT)
			u->dropdown = false;
		else if (key == KEY_MENU) {
			u->dropdown = false;
			*value = u->option + item->base;
			apply_settings();
			save_settings();
			retune();
		}
		return;
	}

	move_cursor(key, MESH_SET_COUNT);
	if (key == KEY_EXIT) {
		u->screen = MESH_SCR_CHAT;
		if (!(gMesh.ch[u->channel].flags & MESH_CH_ENABLED))
			change_channel(1);
	}
	if (key != KEY_MENU)
		return;

	if (item->options) {
		u->dropdown = true;
		u->option   = *value - item->base;
		return;
	}
	switch (u->cursor) {
	case MESH_SET_CHANNELS:
		u->screen = MESH_SCR_CHANNELS;
		u->cursor = u->channel;
		return;
	case MESH_SET_FREQ: {
		char f[12] = "";
		if (s->frequency)
			sprintf(f, "%u.%05u", (unsigned int)(s->frequency / 100000), (unsigned int)(s->frequency % 100000));
		start_edit(MESH_ED_FREQ, f, strlen(f));
		return;
	}
	case MESH_SET_NAME:
#ifdef ENABLE_HAM
		edit_call();
#else
		start_edit(MESH_ED_NAME, s->name, MESH_NAME_LEN);
#endif
		return;
	}
	s->flags ^= item->arg;
	apply_settings();
	save_settings();
	MESHAPP_EnableRx();
}

static void keys_channels(KEY_Code_t key)
{
	MeshUi *u = &gMeshUi;
	move_cursor(key, MESH_CHANNELS);
	if (key == KEY_MENU) {
		u->ch     = u->cursor;
		u->screen = MESH_SCR_CHANNEL;
		u->cursor = 0;
		if (gMesh.ch[u->ch].name[0] == 0)      // canal nuevo: lo primero, el nombre
			start_edit(MESH_ED_CH_NAME, "", 0);
	} else if (key == KEY_EXIT) {
		u->screen = MESH_SCR_SETTINGS;
		u->cursor = MESH_SET_CHANNELS;
	}
}

static void keys_channel(KEY_Code_t key)
{
	MeshUi      *u = &gMeshUi;
	MeshChannel *c = &gMesh.ch[u->ch];
	move_cursor(key, MESH_CHSET_COUNT);
	if (key == KEY_EXIT) {
		u->screen = MESH_SCR_CHANNELS;
		u->cursor = u->ch;
	}
	if (key != KEY_MENU)
		return;

	bool ok = true;
	if (u->cursor == MESH_CHSET_NAME)
		start_edit(MESH_ED_CH_NAME, c->name, MESH_CH_NAME_LEN);
#ifndef ENABLE_HAM
	else if (u->cursor == MESH_CHSET_KEY) {
		// una clave AES-256 no se podria recuperar tecleando: solo se cambia desde la web
		ok = c->phrase || !(c->flags & MESH_CH_ENCRYPTED);
		if (ok)
			start_edit(MESH_ED_CH_KEY, "", 0);
	}
#endif
	else {
		uint8_t others = 0;
		for (unsigned int i = 0; i < MESH_CHANNELS; i++)
			others += i != u->ch && (gMesh.ch[i].flags & MESH_CH_ENABLED);
		ok = c->name[0] && others;             // siempre queda al menos uno
		if (ok) {
			c->flags ^= MESH_CH_ENABLED;
			save_channel();
		}
	}
	if (!ok)
		gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
}

void MESHAPP_ProcessKeys(KEY_Code_t key, bool pressed, bool held)
{
	static bool long_done;

	if (key == KEY_PTT) {	// aqui no hay voz: evita transmitir sin querer
		if (pressed && !held)
			gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
		return;
	}
	if (pressed && !held) {
		long_done = false;
		return;                            // se actua al soltar, para distinguir la pulsacion larga
	}
	if (!pressed && held)
		return;
	if (held && key != KEY_UP && key != KEY_DOWN) {
		if (long_done)
			return;
		long_done = true;
	}

	gUpdateDisplay = true;
	if (gEeprom.KEY_LOCK) {	// ProcessKey solo deja pasar F larga y las teclas laterales
		if (key == KEY_F && held)
			COMMON_KeypadLockToggle();
		return;
	}
	if (gMeshUi.help) {
		gMeshUi.help = false;
		return;
	}

	switch (gMeshUi.screen) {
	case MESH_SCR_EDIT:
		keys_editor(key, held);
		break;
	case MESH_SCR_CHAT:
		if (key == KEY_F && held)
			COMMON_KeypadLockToggle();
		else if (!held)
			keys_chat(key);
		break;
	default:
		if (held && key != KEY_UP && key != KEY_DOWN)
			break;
		if (gMeshUi.screen == MESH_SCR_NODES)
			keys_nodes(key);
		else if (gMeshUi.screen == MESH_SCR_SETTINGS)
			keys_settings(key);
		else if (gMeshUi.screen == MESH_SCR_CHANNELS)
			keys_channels(key);
		else
			keys_channel(key);
		break;
	}
}
