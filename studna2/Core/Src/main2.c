/*
 * main2.c
 *
 *  Created on: Sep 24, 2021
 *      Author: povalac
 */

#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include "main.h"
#include "rf12.h"
#include "TM1637Display.h"

#define FLASH_PEKEY1        (0x89ABCDEFU)
#define FLASH_PEKEY2        (0x02030405U)
#define EEPROM_MAGIC        0xA55AA55D

#define MEAS_INTERVAL_S     60
#define MONITOR_INTERVAL_S  3600

#define LEVEL_STEP_CM       10
#define MIN_TIME_STEP_S     10
#define BTN_DEBOUNCE_MS     30
#define BTN_HOLD_TICKS      8    // ticks of 100 ms before fast-change kicks in
#define BTN_FAST_TICKS      1    // every N ticks while held
#define BTN_DISPLAY_TENTHS  30   // info display duration (0.1 s units = 3 s)

#define MENU_ITEMS          7    // Int, ton, tHi, tPu, hLo, hEm, Out

typedef struct {
    uint32_t magic;
    uint8_t intervalH;    // 0-168 hours
    uint16_t minTimeS;    // 0-300 seconds, step 10
    uint8_t maxTimeMin;   // 1-120 minutes
    uint8_t valvePulseS;  // 10-30 seconds
    uint16_t levelLoCm;   // 50-300 cm
    uint16_t emergCm;     // 10-200 cm (cycle blocked below this)
} config_t;

typedef enum { CS_BOOT, CS_IDLE, CS_FLUSH, CS_DRAW } ctrl_state_t;

static config_t config __attribute__((used, section(".eeprom")));

static uint16_t lastCycleMin = 0;
static bool valveOpen = false;
static unsigned int rfSeed = 11111;
static uint16_t displayLevel = 0;

static const config_t config_default = {
    .magic = EEPROM_MAGIC,
    .intervalH = 24,
    .minTimeS = 60,
    .maxTimeMin = 30,
    .valvePulseS = 15,
    .levelLoCm = 150,
    .emergCm = 50,
};

// Wait for the given number of tenths of a second (0.1 s units).
// If allowBreak is true, returns early on any button press.
static void lowpowerWait(uint32_t tenths, bool allowBreak)
{
    LL_LPTIM_Enable(LPTIM1);
    LL_LPTIM_ClearFlag_ARRM(LPTIM1);
    LL_LPTIM_SetAutoReload(LPTIM1, tenths * 1024 / 10 - 1);
    LL_LPTIM_StartCounter(LPTIM1, LL_LPTIM_OPERATING_MODE_ONESHOT);
    LL_PWR_SetRegulModeLP(LL_PWR_REGU_LPMODES_LOW_POWER);

    do {
        __WFE();
        if (allowBreak && (
                !LL_GPIO_IsInputPinSet(BTN_SET_GPIO_Port, BTN_SET_Pin) ||
                !LL_GPIO_IsInputPinSet(BTN_MINUS_GPIO_Port, BTN_MINUS_Pin) ||
                !LL_GPIO_IsInputPinSet(BTN_PLUS_GPIO_Port, BTN_PLUS_Pin) ||
                !LL_GPIO_IsInputPinSet(BTN_OPEN_GPIO_Port, BTN_OPEN_Pin)))
        {
            break;
        }
    } while (!LL_LPTIM_IsActiveFlag_ARRM(LPTIM1));

    LL_PWR_SetRegulModeLP(LL_PWR_REGU_LPMODES_MAIN);
    LL_LPTIM_Disable(LPTIM1);
    LL_IWDG_ReloadCounter(IWDG);
}

void fault_handler(void)
{
    for (uint16_t i = 0; i < 1000; i++) {
        LL_GPIO_SetOutputPin(LED_TX_GPIO_Port, LED_TX_Pin);
        LL_mDelay(50);
        LL_GPIO_ResetOutputPin(LED_TX_GPIO_Port, LED_TX_Pin);
        LL_mDelay(50);
    }
    NVIC_SystemReset();
}

static bool isBtnDown(GPIO_TypeDef *port, uint32_t pin)
{
    return !LL_GPIO_IsInputPinSet(port, pin);
}

// Debounce a button press and wait for release. Returns true if pressed.
static bool btnPressed(GPIO_TypeDef *port, uint32_t pin)
{
    if (!isBtnDown(port, pin)) return false;
    LL_mDelay(BTN_DEBOUNCE_MS);
    if (!isBtnDown(port, pin)) return false;
    while (isBtnDown(port, pin)) {
        LL_mDelay(10);
    }
    return true;
}

static bool isVinPresent(void)
{
    return LL_GPIO_IsInputPinSet(VIN_DET_GPIO_Port, VIN_DET_Pin);
}

static uint16_t doMeasurement(void)
{
    MX_ADC_Init();
    LL_ADC_StartCalibration(ADC1);
    while (LL_ADC_IsCalibrationOnGoing(ADC1)) {}

    LL_GPIO_SetOutputPin(REF_EN_GPIO_Port, REF_EN_Pin);
    LL_GPIO_SetOutputPin(DCDC_EN_GPIO_Port, DCDC_EN_Pin);
    LL_mDelay(1000);

    LL_ADC_Enable(ADC1);
    while (!LL_ADC_IsActiveFlag_ADRDY(ADC1)) {}
    LL_ADC_REG_StartConversion(ADC1);
    while (!LL_ADC_IsActiveFlag_EOC(ADC1)) {}
    /* uint16_t adcBatt = */ LL_ADC_REG_ReadConversionData12(ADC1);
    while (!LL_ADC_IsActiveFlag_EOC(ADC1)) {}
    uint16_t adcMeas = LL_ADC_REG_ReadConversionData12(ADC1);
    while (!LL_ADC_IsActiveFlag_EOC(ADC1)) {}
    uint16_t adcRef = LL_ADC_REG_ReadConversionData12(ADC1);

    LL_ADC_DeInit(ADC1);
    LL_GPIO_ResetOutputPin(REF_EN_GPIO_Port, REF_EN_Pin);
    LL_GPIO_ResetOutputPin(DCDC_EN_GPIO_Port, DCDC_EN_Pin);

    uint32_t current = (25000UL * adcMeas) / adcRef; // uA
    if (current < 4000)  current = 4000;
    if (current > 20000) current = 20000;
    return (uint16_t)(300 * (current - 4000) / 16000); // cm
}

// Measure level, update displayLevel, refresh display, reset *pMeasSecs.
static uint16_t doMeasUpdate(uint32_t *pMeasSecs)
{
    uint16_t level = doMeasurement();
    displayLevel = level;
    TM1637_showNumber(level);
    *pMeasSecs = 0;
    return level;
}

// Send RF and sleep pseudorandom 4-7 s. Returns nominal seconds waited.
static uint8_t rfSendWait(uint16_t cm, bool lowBat, uint16_t cycleMin)
{
    LL_GPIO_SetOutputPin(LED_TX_GPIO_Port, LED_TX_Pin);
    rf12_initialize();
    rf12_SendITPlusFrame(1, lowBat, (int16_t)cm, (uint8_t)cycleMin);
    rf12_waitBusy();
    rf12_shutdown();
    LL_GPIO_ResetOutputPin(LED_TX_GPIO_Port, LED_TX_Pin);
    uint8_t s = (uint8_t)((rand_r(&rfSeed) & 3) + 4);
    lowpowerWait((uint32_t)s * 10, true);
    return s;
}

static void valvePulse(bool open)
{
    GPIO_TypeDef *port = open ? RE_OUT1_GPIO_Port : RE_OUT2_GPIO_Port;
    uint32_t pin = open ? RE_OUT1_Pin : RE_OUT2_Pin;

    LL_GPIO_SetOutputPin(port, pin);
    for (int8_t s = config.valvePulseS; s >= 0; s--) {
        TM1637_showStr(open ? TM1637_STR_OP : TM1637_STR_CL, s);
        lowpowerWait(10, true);
    }
    LL_GPIO_ResetOutputPin(port, pin);

    valveOpen = open;
    if (open) LL_GPIO_SetOutputPin(LED_OPEN_GPIO_Port, LED_OPEN_Pin);
    else LL_GPIO_ResetOutputPin(LED_OPEN_GPIO_Port, LED_OPEN_Pin);
}

// Close valve, record cycle duration, restore level display, return to idle.
static void cycleEnd(uint32_t cycleElapsed, uint16_t ctrlLevel, ctrl_state_t *pState)
{
    lastCycleMin = (uint16_t)((cycleElapsed + 59) / 60);
    valvePulse(false);
    TM1637_showNumber(ctrlLevel);
    *pState = CS_IDLE;
}

static uint16_t stepParam(uint8_t idx, uint16_t val, int dir)
{
    switch (idx) {
        case 0: // intervalH
            if (dir > 0) {
                if (val < 24) return val + 1;
                else if (val < 48) return val + 6;
                else if (val < 168) return val + 24;
                else return 168;
            } else {
                if (val == 0) return 0;
                else if (val <= 24) return val - 1;
                else if (val <= 48) return val - 6;
                else return val - 24;
            }
        case 1: // minTimeS 0-300, step 10
            if (dir > 0) return (val < 300) ? val + MIN_TIME_STEP_S : 300;
            else return (val > 0) ? val - MIN_TIME_STEP_S : 0;
        case 2: // maxTimeMin 1-120
            if (dir > 0) return (val < 120) ? val + 1 : 120;
            else return (val > 1) ? val - 1 : 1;
        case 3: // valvePulseS 10-30
            if (dir > 0) return (val < 30) ? val + 1 : 30;
            else return (val > 10) ? val - 1 : 10;
        case 4: // levelLoCm 50-300, step 10
            if (dir > 0) return (val < 300) ? val + LEVEL_STEP_CM : 300;
            else return (val > 50) ? val - LEVEL_STEP_CM : 50;
        case 5: // emergCm 10-200, step 10
            if (dir > 0) return (val < 200) ? val + LEVEL_STEP_CM : 200;
            else return (val > 10) ? val - LEVEL_STEP_CM : 10;
        default:
        	return val;
    }
}

static uint16_t editValue(uint8_t idx, uint16_t startVal)
{
    uint16_t val = startVal;
    uint8_t blinkCnt = 0;
    bool visible = true;
    uint8_t holdPlus = 0, holdMinus = 0;

    TM1637_showNumber(val);

    for (;;) {
        LL_mDelay(100);
        LL_IWDG_ReloadCounter(IWDG);

        blinkCnt++;
        if (blinkCnt >= 5) {
            blinkCnt = 0;
            visible = !visible;
            if (visible) TM1637_showNumber(val);
            else TM1637_showStr(TM1637_STR_BLANK, 0);
        }

        if (isBtnDown(BTN_PLUS_GPIO_Port, BTN_PLUS_Pin)) {
            holdPlus++;
            if (holdPlus == 1 || (holdPlus > BTN_HOLD_TICKS && holdPlus % BTN_FAST_TICKS == 0)) {
                val = stepParam(idx, val, 1);
                TM1637_showNumber(val);
                visible = true;
                blinkCnt = 0;
            }
            holdMinus = 0;
        } else if (isBtnDown(BTN_MINUS_GPIO_Port, BTN_MINUS_Pin)) {
            holdMinus++;
            if (holdMinus == 1 || (holdMinus > BTN_HOLD_TICKS && holdMinus % BTN_FAST_TICKS == 0)) {
                val = stepParam(idx, val, -1);
                TM1637_showNumber(val);
                visible = true;
                blinkCnt = 0;
            }
            holdPlus = 0;
        } else {
            holdPlus = 0;
            holdMinus = 0;
        }

        if (btnPressed(BTN_OPEN_GPIO_Port, BTN_OPEN_Pin)) {
            TM1637_showNumber(val);
            return val;
        }

        if (btnPressed(BTN_SET_GPIO_Port, BTN_SET_Pin)) {
            TM1637_showNumber(startVal);
            return startVal;
        }
    }
}

static void runMenu(void)
{
    static const tm1637_str_t menuLabels[MENU_ITEMS] = {
        TM1637_STR_INT, TM1637_STR_TON, TM1637_STR_THI, TM1637_STR_TPU,
        TM1637_STR_HLO, TM1637_STR_HEM, TM1637_STR_OUT
    };

    uint16_t vals[MENU_ITEMS - 1] = {
        config.intervalH, config.minTimeS, config.maxTimeMin, config.valvePulseS,
        config.levelLoCm, config.emergCm
    };

    uint8_t sel = 0;
    uint8_t labelTick = 0;
    bool showLabel = true;

    TM1637_showStr(menuLabels[sel], 0);

    for (;;) {
        LL_mDelay(100);
        LL_IWDG_ReloadCounter(IWDG);

        if (showLabel) {
            labelTick++;
            if (labelTick >= 10) {
                showLabel = false;
                if (sel < MENU_ITEMS - 1) TM1637_showNumber(vals[sel]);
                else TM1637_showStr(valveOpen ? TM1637_STR_OP : TM1637_STR_CL, 0);
            }
        }

        if (btnPressed(BTN_PLUS_GPIO_Port, BTN_PLUS_Pin)) {
            sel++;
            if (sel >= MENU_ITEMS) sel = 0;
            TM1637_showStr(menuLabels[sel], 0);
            showLabel = true;
            labelTick = 0;
        }

        if (btnPressed(BTN_MINUS_GPIO_Port, BTN_MINUS_Pin)) {
            if (sel == 0) sel = MENU_ITEMS - 1; else sel--;
            TM1637_showStr(menuLabels[sel], 0);
            showLabel = true;
            labelTick = 0;
        }

        if (btnPressed(BTN_OPEN_GPIO_Port, BTN_OPEN_Pin)) {
            if (sel == MENU_ITEMS - 1) {
                valvePulse(!valveOpen);
                return;
            } else {
                vals[sel] = editValue(sel, vals[sel]);
                TM1637_showNumber(vals[sel]);
                showLabel = false;
            }
        }

        if (btnPressed(BTN_SET_GPIO_Port, BTN_SET_Pin)) {
            config.intervalH   = (uint8_t)vals[0];
            config.minTimeS    = vals[1];
            config.maxTimeMin  = (uint8_t)vals[2];
            config.valvePulseS = (uint8_t)vals[3];
            config.levelLoCm   = vals[4];
            config.emergCm     = vals[5];
            return;
        }
    }
}

static uint8_t btnInfoShow(uint16_t val, uint16_t level)
{
    TM1637_showNumber(val);
    lowpowerWait(BTN_DISPLAY_TENTHS, false);
    TM1637_showNumber(level);
    return BTN_DISPLAY_TENTHS / 10;
}

static uint8_t cycleBtnInfo(uint32_t cycleElapsed, uint16_t level)
{
    if (btnPressed(BTN_SET_GPIO_Port, BTN_SET_Pin)) {
        return btnInfoShow(config.levelLoCm, level);
    } else if (btnPressed(BTN_PLUS_GPIO_Port, BTN_PLUS_Pin)) {
        uint32_t maxSecs = (uint32_t)config.maxTimeMin * 60;
        uint16_t rem = (cycleElapsed < maxSecs) ? (uint16_t)((maxSecs - cycleElapsed) / 60) : 0;
        return btnInfoShow(rem, level);
    } else if (btnPressed(BTN_MINUS_GPIO_Port, BTN_MINUS_Pin)) {
        return btnInfoShow((uint16_t)(cycleElapsed / 60), level);
    }
    return 0;
}

// runControl — tick function, called after every rfSendWait from main.
// vinRising: VIN just transitioned 0=>1 — reset state machine.
static void runControl(uint8_t elapsed, bool vinRising)
{
    static ctrl_state_t ctrlState = CS_BOOT;
    static uint16_t ctrlLevel = 0;
    static uint32_t ctrlMeasSecs = 0;
    static uint32_t ctrlCycleSecs = 0;
    static uint32_t cycleElapsed = 0;

    if (vinRising) {
        ctrlState = CS_BOOT;
        cycleElapsed = 0;
    }

    switch (ctrlState) {

    // Boot: guarantee closed valve, initial measurement, then idle.
    case CS_BOOT:
        TM1637_on();
        valvePulse(false);
        ctrlLevel = doMeasUpdate(&ctrlMeasSecs);
        ctrlCycleSecs = 0;
        ctrlState = CS_IDLE;
        break;

    // Idle: periodic measurement, button handling, cycle trigger.
    case CS_IDLE: {
        uint32_t intervalSecs = (uint32_t)config.intervalH * 3600;

        if (btnPressed(BTN_SET_GPIO_Port, BTN_SET_Pin)) {
            runMenu();
            ctrlMeasSecs = MEAS_INTERVAL_S;
        } else if (btnPressed(BTN_PLUS_GPIO_Port, BTN_PLUS_Pin)) {
            uint16_t minsLeft = (config.intervalH == 0 || ctrlCycleSecs >= intervalSecs)
                ? 0 : (uint16_t)((intervalSecs - ctrlCycleSecs) / 60);
            elapsed += btnInfoShow(minsLeft, ctrlLevel);
        } else if (btnPressed(BTN_MINUS_GPIO_Port, BTN_MINUS_Pin)) {
            elapsed += btnInfoShow(lastCycleMin, ctrlLevel);
        }

        ctrlMeasSecs += elapsed;
        ctrlCycleSecs += elapsed;

        if (ctrlMeasSecs >= MEAS_INTERVAL_S) {
            ctrlLevel = doMeasUpdate(&ctrlMeasSecs);
        }

        if (config.intervalH > 0 && ctrlCycleSecs >= intervalSecs) {
            ctrlCycleSecs = 0;
            if (ctrlLevel >= config.emergCm) {
                cycleElapsed = 0;
                valvePulse(true);
                ctrlState = CS_FLUSH;
            } else {
                lastCycleMin = 0;
            }
        }
        break;
    }

    // Flush (min-time): valve open, measure every 60 s, stop if level drops below hEm.
    case CS_FLUSH:
        elapsed += cycleBtnInfo(cycleElapsed + elapsed, ctrlLevel);

        ctrlMeasSecs += elapsed;
        cycleElapsed += elapsed;

        if (ctrlMeasSecs >= MEAS_INTERVAL_S) {
            ctrlLevel = doMeasUpdate(&ctrlMeasSecs);
        }

        if (btnPressed(BTN_OPEN_GPIO_Port, BTN_OPEN_Pin)
            || cycleElapsed >= (uint32_t)config.maxTimeMin * 60
            || ctrlLevel < config.emergCm)
        {
            cycleEnd(cycleElapsed, ctrlLevel, &ctrlState);
        } else if (cycleElapsed >= (uint32_t)config.minTimeS) {
            ctrlState = CS_DRAW;
        }
        break;

    // Draw: valve open, stop when level drops below hLo or max-time reached.
    case CS_DRAW:
        elapsed += cycleBtnInfo(cycleElapsed + elapsed, ctrlLevel);

        ctrlMeasSecs += elapsed;
        cycleElapsed += elapsed;

        if (ctrlMeasSecs >= MEAS_INTERVAL_S) {
            ctrlLevel = doMeasUpdate(&ctrlMeasSecs);
        }

        if (btnPressed(BTN_OPEN_GPIO_Port, BTN_OPEN_Pin)
            || cycleElapsed >= (uint32_t)config.maxTimeMin * 60
            || ctrlLevel < config.levelLoCm)
        {
            cycleEnd(cycleElapsed, ctrlLevel, &ctrlState);
        }
        break;
    }
}

// runMonitor — tick function, called after every rfSendWait from main.
// vinFalling: VIN just transitioned 1=>0 — trigger immediate measurement.
static void runMonitor(uint8_t elapsed, bool vinFalling)
{
    static uint32_t monEta = MONITOR_INTERVAL_S + 1; // trigger immediate measurement on first pass

    if (vinFalling) {
        TM1637_off();
        monEta = MONITOR_INTERVAL_S + 1;
    }

    monEta += elapsed;
    if (monEta > MONITOR_INTERVAL_S || btnPressed(BTN_SET_GPIO_Port, BTN_SET_Pin)) {
        displayLevel = doMeasurement();
        monEta = 0;
        TM1637_on();
        TM1637_showNumber(displayLevel);
        lowpowerWait(30, false);
        TM1637_off();
    }
    btnPressed(BTN_MINUS_GPIO_Port, BTN_MINUS_Pin);
    btnPressed(BTN_PLUS_GPIO_Port, BTN_PLUS_Pin);
    btnPressed(BTN_OPEN_GPIO_Port, BTN_OPEN_Pin);
}

void main2(void)
{
    LL_RCC_SetClkAfterWakeFromStop(LL_RCC_STOP_WAKEUPCLOCK_HSI);
    LL_LPTIM_EnableIT_ARRM(LPTIM1);
    LL_EXTI_EnableEvent_0_31(LL_EXTI_LINE_29);
    LL_PWR_SetPowerMode(LL_PWR_MODE_STOP);
    LL_LPM_EnableDeepSleep();

    rf12_initialize();
    rf12_shutdown();

    // unlock EEPROM write and load defaults if the content is not valid
    while (FLASH->SR & FLASH_SR_BSY) {}
    if (FLASH->PECR & FLASH_PECR_PELOCK) {
        FLASH->PEKEYR = FLASH_PEKEY1;
        FLASH->PEKEYR = FLASH_PEKEY2;
    }
    if (config.magic != config_default.magic) {
        memcpy(&config, &config_default, sizeof(config_t));
    }

    bool lastVin = false;

    for (;;) {
        bool vin = isVinPresent();
        bool vinRising = vin && !lastVin;
        bool vinFalling = !vin && lastVin;
        lastVin = vin;

        uint8_t elapsed = rfSendWait(displayLevel, !vin, lastCycleMin);
        if (vin) runControl(elapsed, vinRising);
        else runMonitor(elapsed, vinFalling);
    }
}
