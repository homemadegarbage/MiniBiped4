#pragma once
// Servo-only extraction from the official MP4 board pin map.
// SPDX-License-Identifier: Apache-2.0
#include <driver/gpio.h>
#include <driver/spi_common.h>

#define SERVO_SPI_HOST            SPI2_HOST
#define SERVO_SPI_MOSI_PIN        GPIO_NUM_6
#define SERVO_SPI_MISO_PIN        GPIO_NUM_17
#define SERVO_SPI_CLK_PIN         GPIO_NUM_16

/* ── WHICH CONNECTOR EACH LEG IS ON ───────────────────────────────────────
 *
 * 1 = minipupperesp order.  FR=CN4(GPIO7)  FL=CN5(GPIO4)
 *                           RR=CN3(GPIO15) RL=CN6(GPIO5)
 *     Read out of minipupperesp/main/driver_board.c, the build these
 *     movements were taught on and one that demonstrably walks on a
 *     backflip-capable chassis.
 *
 * 2 = FR=CN3(GPIO15)  FL=CN4(GPIO7)  RR=CN5(GPIO4)  RL=CN6(GPIO5)
 *     Rotated by one connector against the above, with RL the only leg the
 *     two agree on.
 *
 * 3 = MAP 1 with the two sides exchanged: FR<->FL and RR<->RL.
 *
 * These cannot all be right, and which one is depends on the harness in
 * front of you, not on anything in this repository. Symptoms of the wrong
 * choice: the robot stands (every leg holds a similar pose, so it hides) but
 * walking is a scramble, and a single servo commanded from the calibration
 * page moves the wrong leg — or, if a connector is empty, no leg at all.
 *
 * A left/right mirror is the one error that hides best: every leg still
 * moves, the robot still stands, and a symmetric gait looks almost right.
 * It is only asymmetric motion, or a backflip, where it becomes the robot
 * fighting itself.
 *
 * TEST BEFORE TRUSTING THE GAIT: put the robot on blocks, nudge servo 1 from
 * the calibration page and watch which joint answers. Servo 1 is the FRONT
 * RIGHT abduction. Then check 2..12. Only then set this number.
 */
/* Board 2 (SERVO_BOARD 2 in driver_board.h, the default) swaps the front-right and
 * rear-right legs on top of this map: with map 1, FR is on CN3 and RR on CN4.
 * Board 1 (the black board) is map 1 exactly as written below. */
#define SERVO_CS_MAP 1

#if SERVO_CS_MAP == 1
#define SERVO_SPI_CS_FR_PIN       GPIO_NUM_7    /* CN4 */
#define SERVO_SPI_CS_FL_PIN       GPIO_NUM_4    /* CN5 */
#define SERVO_SPI_CS_RR_PIN       GPIO_NUM_15   /* CN3 */
#define SERVO_SPI_CS_RL_PIN       GPIO_NUM_5    /* CN6 */
#elif SERVO_CS_MAP == 2
#define SERVO_SPI_CS_FR_PIN       GPIO_NUM_15   /* CN3 */
#define SERVO_SPI_CS_FL_PIN       GPIO_NUM_7    /* CN4 */
#define SERVO_SPI_CS_RR_PIN       GPIO_NUM_4    /* CN5 */
#define SERVO_SPI_CS_RL_PIN       GPIO_NUM_5    /* CN6 */
#else   /* MAP 3 - left and right exchanged against MAP 1 */
#define SERVO_SPI_CS_FR_PIN       GPIO_NUM_4    /* CN5 */
#define SERVO_SPI_CS_FL_PIN       GPIO_NUM_7    /* CN4 */
#define SERVO_SPI_CS_RR_PIN       GPIO_NUM_5    /* CN6 */
#define SERVO_SPI_CS_RL_PIN       GPIO_NUM_15   /* CN3 */
#endif

/*
 * There is no servo power switch on this board. CN3..CN6 sit directly on
 * Vbat+ through OR-ing diodes, so the rail is live from the moment the
 * battery is connected and there is nothing to enable in software.
 *
 * This is a plain 0/1 macro rather than a GPIO_NUM_NC comparison because the
 * pin number ends up inside `1ULL << pin`: with pin == -1 that is a negative
 * shift, which is undefined behaviour and which GCC flags even when the
 * surrounding if can never be true. A #if keeps the expression from being
 * compiled at all.
 *
 * (On the Mini Pupper 2 board this was IO8 driven high, followed by a 1 s
 * settle. Nothing replaces that settle here — the rail is already up — but
 * robot::init() still waits before the first frame so the driver boards have
 * finished their own boot.)
 */
#define SERVO_HAS_POWER_EN        0
#define SERVO_POWER_EN_PIN        GPIO_NUM_NC   /* not present on this board */
