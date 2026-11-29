/**
 * \file Control_Loops.c
 * \brief Drive state machine + software over-current guard.
 *
 * mainSWLoop() is called from the eGTM ATOM period ISR (CPU0, PWM_FREQUENCY):
 *
 *   1. snapshot ia/ib/vdc (coherent: the ADC ISR has a higher priority)
 *   2. software over-current guard   -> latched `protection` state
 *   3. encoder Z service              -> electrical angle anchoring
 *   4. state machine                  -> FOC step + PWM duty update
 *
 *   initial --(button hold 375 ms)--> waitZ --(Z seen)--> running
 *   waitZ   --(button hold 25 ms)---> initial                       (abort)
 *   running --(button hold 25 ms)---> initial                       (stop)
 *   any     --(|i| > FOC_I_MAX_A)---> protection (latched until reset)
 *
 * A button press that triggered a transition must be released before it can
 * trigger the next one, so one long press can never chain stop -> start.
 */

#include "Control_Loops.h"
#include "IfxCpu.h"

bool angleValid;
float speed;
volatile uint16 CTRL_S = initial;
uint32_t theta;
FocAbc duty;

DapTune_Params DAP_IF;

int32_t AUX1;

static uint32 s_btnHoldCycles = 0u;
static bool s_btnNeedRelease = false;

/*------------------------------------------------------------------------*/
/* Helpers                                                                */
/*------------------------------------------------------------------------*/

/* Outputs to the same state as the normal stop: all high-sides off. */
static void pwmOff (void)
{
    updateEgtmAtom3phInvDuty(0.0f, 0.0f, 0.0f);
}

/* Returns true once when the (active-low) board button has been held for
 * more than holdCycles consecutive calls. Releasing re-arms it. */
static bool buttonHeldFor (uint32 holdCycles)
{
    if (IfxPort_getPinState(BUTTONOB.port, BUTTONOB.pinIndex) != 0)  /* released */
    {
        s_btnHoldCycles = 0u;
        s_btnNeedRelease = false;
        return false;
    }

    if (s_btnNeedRelease)
    {
        return false;
    }

    if (++s_btnHoldCycles > holdCycles)
    {
        s_btnHoldCycles = 0u;
        s_btnNeedRelease = true;
        return true;
    }
    return false;
}

static void enterProtection (void)
{
    Foc_disable();
    pwmOff();
    CTRL_S = protection;
}

static bool isOverCurrent (float ia, float ib, float ic)
{
    return (ia > FOC_I_MAX_A) || (ia < -FOC_I_MAX_A) || (ib > FOC_I_MAX_A) || (ib < -FOC_I_MAX_A)
            || (ic > FOC_I_MAX_A) || (ic < -FOC_I_MAX_A);
}

/*------------------------------------------------------------------------*/
/* Public API                                                             */
/*------------------------------------------------------------------------*/

void Control_init (void)
{
    /* OneEye shows/edits these; seeding them with the real defaults means an
     * "apply" that only changes a set-point keeps the gains that are running. */
    DAP_IF.kpD = FOC_KP_DEFAULT;
    DAP_IF.kiD = FOC_KI_DEFAULT;
    DAP_IF.kpQ = FOC_KP_DEFAULT;
    DAP_IF.kiQ = FOC_KI_DEFAULT;
    DAP_IF.idRef_A = 0.0f;
    DAP_IF.iqRef_A = 0.0f;
    DAP_IF.enable = 0u;
    DapTune_init(&DAP_IF);

    CTRL_S = initial;
}

void mainSWLoop (void)
{
    /* 1. coherent snapshot of one ADC sample set -----------------------------*/
    boolean irqEn = IfxCpu_disableInterrupts();
    float ia = g_currents.ia;
    float ib = g_currents.ib;
    float vdc = g_voltages.vdc;
    IfxCpu_restoreInterrupts(irqEn);

    /* 2. software over-current guard (the hardware trip is the real one) ----*/
    if (isOverCurrent(ia, ib, -(ia + ib)))
    {
        enterProtection();
        return;
    }

    /* 3. encoder: re-anchor the electrical angle on every Z pulse -----------*/
    EncoderCalib_service();

    /* 4. state machine -------------------------------------------------------*/
    switch (CTRL_S)
    {
        case initial :
            if (buttonHeldFor(BTN_START_HOLD_CYCLES))
            {
                CTRL_S = waitZ;
            }
            break;

        case waitZ :
            if (buttonHeldFor(BTN_STOP_HOLD_CYCLES))
            {
                CTRL_S = initial; /* abort: rotor never passed Z */
                break;
            }
            if (EncoderZanchorStatus())
            {
                Foc_setCurrentSetpoints(0.0f, 0.0f);
                theta = EncoderCalib_getElecAngle(&angleValid);
                EncoderCalib_resetSpeedFilter(); /* no stale-history speed spike */
                Foc_enable();
                CTRL_S = running;
            }
            break;

        case running :
            if (buttonHeldFor(BTN_STOP_HOLD_CYCLES))
            {
                Foc_disable();
                pwmOff();
                CTRL_S = initial;
                break;
            }

            if (DapTune_read(&DAP_IF)) /* new, validated set from OneEye */
            {
                Foc_setCurrentSetpoints(DAP_IF.idRef_A, DAP_IF.iqRef_A);
                Foc_setGains(DAP_IF.kpD, DAP_IF.kiD, DAP_IF.kpQ, DAP_IF.kiQ); /* bumpless */
            }

            /* encoder: position -> electrical angle + speed */
            theta = EncoderCalib_getElecAngle(&angleValid);
            speed = EncoderCalib_getElecSpeedFiltered(PWM_PERIOD_F);

            /* the whole FOC pipeline */
            Foc_isrStep(ia, ib, vdc, theta, speed, &duty);

            /* duties [%] into the PWM compare registers */
            updateEgtmAtom3phInvDuty(duty.a * 100.0f, duty.b * 100.0f, duty.c * 100.0f);

            g_dapTune.monitor.idMeas_A = g_foc.iDq.d;
            g_dapTune.monitor.iqMeas_A = g_foc.iDq.q;
            g_dapTune.monitor.elecAngleRaw = theta;
            break;

        case protection :
        case error :
            /* latched: keep the controller off and the outputs safe */
            Foc_disable();
            pwmOff();
            break;

        case preparation :
        default :
            break;
    }
}
