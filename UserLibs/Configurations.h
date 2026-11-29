/**
 * \file Configurations.h
 * \brief Project-wide drive configuration (PWM timing, motor, calibration switch).
 */
#ifndef CONFIGURATIONS_H_
#define CONFIGURATIONS_H_

/* PWM ------------------------------------------------------------------------*/
#define PWM_FREQUENCY         (40.0e3)                    /* [Hz] switching frequency   */
#define PWM_Period            (1.0 / PWM_FREQUENCY)       /* [s]  double, compile-time  */
#define PWM_PERIOD_F          ((float)(PWM_Period))       /* [s]  float, for ISR math   */
#define PWM_DeadTime_Rise     75e-9f                      /* [s]                        */
#define PWM_DeadTime_Fall     75e-9f                      /* [s]                        */

/* Encoder calibration --------------------------------------------------------
 * 1 = run the DC-alignment routine at boot (bench only, see encoder_calib.c),
 * 0 = use the stored calibration `default_cal`.                              */
#define ENC_CAL               0

/* Motor ----------------------------------------------------------------------*/
#define MotorPolePairs        7

#endif /* CONFIGURATIONS_H_ */
