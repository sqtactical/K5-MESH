/* SPDX-License-Identifier: AGPL-3.0-only */
/* Enlaza el modo mensajeria completo (radio, teclado, EEPROM y pantallas) con el emulador.
 * EEPROM y registros del BK4819 los simula tests/app.test.mjs; el resto son dobles minimos. */
#include <string.h>

#include "app/mesh_app.h"
#include "audio.h"
#include "driver/bk4819.h"
#include "functions.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#include "ui/inputbox.h"
#include "ui/mesh.h"
#include "ui/ui.h"

#define U __attribute__((unused))
#define SVC(n) __asm volatile("svc " #n "\n bx lr")
#define NAKED __attribute__((naked, noinline))

NAKED void EEPROM_ReadBuffer(uint16_t a U, void *p U, uint8_t n U) { SVC(10); }
NAKED void EEPROM_WriteBuffer(uint16_t a U, const void *p U, const bool safe U) { SVC(11); }
NAKED uint16_t BK4819_ReadRegister(BK4819_REGISTER_t r U) { SVC(12); }
NAKED void BK4819_WriteRegister(BK4819_REGISTER_t r U, uint16_t v U) { SVC(13); }
NAKED void SYSTEM_DelayMs(uint32_t ms U) { SVC(14); }
NAKED void AUDIO_PlayBeep(BEEP_Type_t b U) { SVC(15); }

uint8_t gFrameBuffer[7][128], gStatusLine[128];
GUI_DisplayType_t gScreenToDisplay, gRequestDisplayScreen;
bool gFlagReconfigureVfos;
uint8_t gVfoConfigureMode;
bool gUpdateDisplay, gMonitor, gMuteMic, g_SquelchLost, gFmRadioMode;
int8_t gScanStateDir;
BEEP_Type_t gBeepToPlay;
volatile uint8_t gSerialConfigCountDown_500ms;
EEPROM_Config_t gEeprom;
VFO_Info_t *gTxVfo, *gRxVfo, *gCurrentVfo;
FUNCTION_Type_t gCurrentFunction;
bool gTxAllowed = true;
volatile uint32_t gGlobalSysTickCounter;
uint8_t gReloads;
char gInputBox[8];
uint8_t gInputBoxIndex;

#ifdef ENABLE_HAM
NAKED void SYSTICK_DelayUs(uint32_t us U) { SVC(18); }
#else
void SYSTICK_DelayUs(uint32_t us U) {}
#endif
void BACKLIGHT_TurnOn(void) {}
void CHFRSCANNER_Stop(void) {}
void FM_TurnOff(void) { gFmRadioMode = false; }
void COMMON_KeypadLockToggle(void) { gEeprom.KEY_LOCK = !gEeprom.KEY_LOCK; }
#ifndef ENABLE_HAM
void ST7565_BlitFullScreen(void) {}
#endif
uint16_t BK4819_GetRSSI(void) { return BK4819_ReadRegister((BK4819_REGISTER_t)0x66); }   // 0x66: solo en el simulador
void _putchar(char c U) {}
void BK4819_FskEnableRx(void) { BK4819_WriteRegister(BK4819_REG_59, (1u << 12) | BK4819_ReadRegister(BK4819_REG_59)); }
void BK4819_FskEnableTx(void) { BK4819_WriteRegister(BK4819_REG_59, (1u << 11) | BK4819_ReadRegister(BK4819_REG_59)); }
void FUNCTION_Select(FUNCTION_Type_t f) { gCurrentFunction = f; }
void GUI_SelectNextDisplay(GUI_DisplayType_t d) { gScreenToDisplay = d; }
void RADIO_SetVfoState(VfoState_t s U) {}
void RADIO_ConfigureSquelchAndOutputPower(VFO_Info_t *v U) {}
static uint32_t boot_freq;
void RADIO_ConfigureChannel(const unsigned int v U, const unsigned int c U) { gReloads++; RADIO_InitInfo(gTxVfo, 0, boot_freq); }
void RADIO_SelectVfos(void) { gTxVfo = gRxVfo = gCurrentVfo = &gEeprom.VfoInfo[gEeprom.TX_VFO]; }
void RADIO_InitInfo(VFO_Info_t *v, const uint8_t ch, const uint32_t f)
{
	memset(v, 0, sizeof(*v));
	v->CHANNEL_SAVE = ch;
	v->freq_config_RX.Frequency = v->freq_config_TX.Frequency = f;
	v->pRX = &v->freq_config_RX;
	v->pTX = &v->freq_config_TX;
}
void RADIO_PrepareTX(void) {
#ifdef ENABLE_HAM
	SYSTEM_DelayMs(35);    // lo que tarda en la radio, mas o menos
#endif
	if (gTxAllowed) gCurrentFunction = FUNCTION_TRANSMIT; }
void RADIO_SetupRegisters(bool fg U) { if (MESHAPP_IsActive()) MESHAPP_EnableRx(); }
void APP_EndTransmission(bool r U) { RADIO_SetupRegisters(false); }

#define T __attribute__((used)) void
#ifdef ENABLE_HAM
#include "app/ham.h"
#include "driver/keyboard.h"
#include "ui/helper.h"
bool gEnableSpeaker;
uint8_t gRequestSaveChannel;
NAKED KEY_Code_t KEYBOARD_Poll(void) { SVC(16); }
NAKED static void frame_done(void) { SVC(17); }
void BK4819_SetAF(BK4819_AF_Type_t a U) {}
void BK4819_EnterTxMute(void) { BK4819_WriteRegister(BK4819_REG_50, 0xBB20); }
void BK4819_ExitTxMute(void) { BK4819_WriteRegister(BK4819_REG_50, 0x3B20); }
void BK4819_EnableTXLink(void) {}
void BK4819_SetFilterBandwidth(const BK4819_FilterBandwidth_t b U, const bool d U) {}
void BK4819_PickRXFilterPathBasedOnFrequency(uint32_t f U) {}
NAKED void BK4819_ToggleGpioOut(BK4819_GPIO_PIN_t p U, bool s U) { SVC(19); }
NAKED void BK4819_SetupPowerAmplifier(uint8_t b U, uint32_t f U) { SVC(20); }
void BK4819_ExitSubAu(void) { BK4819_WriteRegister(BK4819_REG_51, 0); }
bool gPttIsPressed, gDTMF_InputMode;
volatile bool gTxTimeoutReached;
void BK4819_SetFrequency(uint32_t f) { BK4819_WriteRegister(BK4819_REG_38, f & 0xFFFF); BK4819_WriteRegister(BK4819_REG_39, f >> 16); }
void SETTINGS_SetVfoFrequency(uint32_t f) { gTxVfo->pRX->Frequency = f; }
void ST7565_BlitFullScreen(void) { frame_done(); }
T T_Scope(void) { HAM_Scope(); }
T T_CwSetup(uint32_t mode, uint32_t wpm, uint32_t mod) { gScreenToDisplay = DISPLAY_MAIN; gEeprom.CW_WPM = wpm; gTxVfo->Modulation = mod; gTxVfo->TXP_CalculatedSetting = 100; HAM_CwSet(mode); }
__attribute__((used)) uint32_t T_CwPoll(void) { return HAM_CwPoll(); }
__attribute__((used)) uint32_t T_CwToggle(void) { HAM_CwToggle(); return HAM_CwOn() | gEeprom.CW_MODE << 8; }
#endif
T T_Boot(uint32_t freq) { boot_freq = freq; RADIO_SelectVfos(); RADIO_InitInfo(gTxVfo, 0, freq); gEeprom.SQUELCH_LEVEL = 1; }
T T_Enter(void) { MESHAPP_Enter(); }
T T_Slice(void) { gGlobalSysTickCounter++; MESHAPP_TimeSlice10ms(); }
T T_Interrupt(uint32_t bits) { MESHAPP_HandleInterrupt(bits); }
T T_Key(uint32_t k, uint32_t p, uint32_t h) { MESHAPP_ProcessKeys(k, p, h); }
T T_Draw(void) { UI_DisplayMesh(); }
uint16_t gBatteryVoltageAverage = 792;
unsigned int BATTERY_VoltsToPercent(unsigned int v U) { return 67; }    // lo que da helper/battery.c a 7,92 V
T T_Welcome(void) { memset(gFrameBuffer, 0, sizeof(gFrameBuffer)); UI_DrawBoot(); }
void Entry(void) { T_Boot(0); T_Enter(); T_Slice(); T_Interrupt(0); T_Key(0, 0, 0); T_Draw(); T_Welcome();
#ifdef ENABLE_HAM
	T_Scope(); T_CwSetup(0, 0, 0); T_CwPoll(); T_CwToggle();
#endif
}
