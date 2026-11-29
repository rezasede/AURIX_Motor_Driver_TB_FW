/**
 * \file Control_Loops.h
 * \brief Drive state machine + software protection, executed once per PWM
 *        period from the eGTM ATOM period ISR on CPU0 (see mainSWLoop()).
 */
#ifndef CONTROL_LOOPS_H_
#define CONTROL_LOOPS_H_

#include "Bsp.h"

#include <stdint.h>
#include <stdbool.h>
#include "math.h"

#include "Configurations.h"

#include "encoder_calib.h"
#include "EGTM_ATOM_3_Phase_Inverter_PWM.h"
#include "encoder_egtm.h"
#include "FOC.h"
#include "Adc_MotorSense.h"
#include "GPIO_LED_Button.h"
#include "dap_tune.h"

/* Button hold times, in PWM periods (mainSWLoop calls) */
#define BTN_START_HOLD_CYCLES   (15000u)   /* ~375 ms @ 40 kHz: initial -> waitZ   */
#define BTN_STOP_HOLD_CYCLES    (1000u)    /* ~25 ms  @ 40 kHz: running -> initial */

typedef enum
{
    initial, waitZ, preparation, running, protection, error
} FOC_Status;

/* Shared with the monitor (CPU2) and OneEye -- written only by mainSWLoop() */
extern uint32_t theta;
extern float speed;
extern volatile uint16 CTRL_S;
extern FocAbc duty;

extern int32_t AUX1;                /* free debug channel, streamed as "AUX1" */

extern volatile Adc_PhaseCurrents g_currents;
extern volatile Adc_PhaseVoltages g_voltages;

extern DapTune_Params DAP_IF;

/** Seed the OneEye tuning interface with the FOC defaults and arm the state
 *  machine. Call once on CPU0 after Foc_init(). */
void Control_init (void);

/** One control period: protection, encoder service, state machine, FOC. */
void mainSWLoop (void);

#endif /* CONTROL_LOOPS_H_ */
